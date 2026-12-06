// SPDX-License-Identifier: GPL-2.0
/*
 * Driver I2C proprio para o sensor Sensirion SHT30
 * TPSE II - BeagleBone Black / AM335x
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/i2c.h>
#include <linux/of.h>
#include <linux/slab.h>
#include <linux/mutex.h>
#include <linux/delay.h>
#include <linux/math64.h>
#include <linux/sysfs.h>
#include <linux/errno.h>

#define SHT30_CMD_MEASURE_HI_REP  0x24
#define SHT30_CMD_MEASURE_LSB     0x00
#define SHT30_DATA_SIZE           6

struct sht30_data {
    struct i2c_client *client;
    struct mutex lock;
};

/* CRC-8 do SHT30: polinomio 0x31, inicializacao 0xFF */
static u8 sht30_crc8(const u8 *data, size_t len)
{
    u8 crc = 0xFF;
    size_t i;
    int bit;

    for (i = 0; i < len; i++) {
        crc ^= data[i];

        for (bit = 0; bit < 8; bit++) {
            if (crc & 0x80)
                crc = (crc << 1) ^ 0x31;
            else
                crc <<= 1;
        }
    }

    return crc;
}

/* Solicita uma medicao e recebe os seis bytes do sensor */
static int sht30_read_raw(struct sht30_data *data,
                          u16 *temperature_raw,
                          u16 *humidity_raw)
{
    u8 command[2] = {
        SHT30_CMD_MEASURE_HI_REP,
        SHT30_CMD_MEASURE_LSB
    };
    u8 buffer[SHT30_DATA_SIZE];
    int ret;

    mutex_lock(&data->lock);

    ret = i2c_master_send(data->client, command, sizeof(command));
    if (ret != sizeof(command)) {
        if (ret >= 0)
            ret = -EIO;
        goto out;
    }

    /* Tempo para conversao em alta repetibilidade */
    msleep(20);

    ret = i2c_master_recv(data->client, buffer, sizeof(buffer));
    if (ret != sizeof(buffer)) {
        if (ret >= 0)
            ret = -EIO;
        goto out;
    }

    /* Verifica CRC dos dados de temperatura e umidade */
    if (sht30_crc8(&buffer[0], 2) != buffer[2] ||
        sht30_crc8(&buffer[3], 2) != buffer[5]) {
        dev_err(&data->client->dev, "CRC invalido na resposta do SHT30\n");
        ret = -EBADMSG;
        goto out;
    }

    *temperature_raw = ((u16)buffer[0] << 8) | buffer[1];
    *humidity_raw = ((u16)buffer[3] << 8) | buffer[4];

    ret = 0;

out:
    mutex_unlock(&data->lock);
    return ret;
}

/* Atributo sysfs: temperatura em graus Celsius */
static ssize_t temperature_show(struct device *dev,
                                struct device_attribute *attr,
                                char *buf)
{
    struct i2c_client *client = to_i2c_client(dev);
    struct sht30_data *data = i2c_get_clientdata(client);
    u16 temperature_raw, humidity_raw;
    s32 temperature_centi;
    int ret;

    ret = sht30_read_raw(data, &temperature_raw, &humidity_raw);
    if (ret < 0) {
        dev_err(dev, "Falha ao ler temperatura: %d\n", ret);
        return ret;
    }

    /* T = -45 + 175 * raw / 65535 */
    temperature_centi = -4500 +
        (s32)div_u64((u64)17500 * temperature_raw, 65535);

    if (temperature_centi < 0) {
        s32 absolute = -temperature_centi;

        return scnprintf(buf, PAGE_SIZE, "-%d.%02d\n",
                         absolute / 100, absolute % 100);
    }

    return scnprintf(buf, PAGE_SIZE, "%d.%02d\n",
                     temperature_centi / 100,
                     temperature_centi % 100);
}
static DEVICE_ATTR_RO(temperature);

/* Atributo sysfs: umidade relativa em porcentagem */
static ssize_t humidity_show(struct device *dev,
                             struct device_attribute *attr,
                             char *buf)
{
    struct i2c_client *client = to_i2c_client(dev);
    struct sht30_data *data = i2c_get_clientdata(client);
    u16 temperature_raw, humidity_raw;
    u32 humidity_centi;
    int ret;

    ret = sht30_read_raw(data, &temperature_raw, &humidity_raw);
    if (ret < 0) {
        dev_err(dev, "Falha ao ler umidade: %d\n", ret);
        return ret;
    }

    /* RH = 100 * raw / 65535 */
    humidity_centi =
        (u32)div_u64((u64)10000 * humidity_raw, 65535);

    return scnprintf(buf, PAGE_SIZE, "%u.%02u\n",
                     humidity_centi / 100,
                     humidity_centi % 100);
}
static DEVICE_ATTR_RO(humidity);

static struct attribute *sht30_attributes[] = {
    &dev_attr_temperature.attr,
    &dev_attr_humidity.attr,
    NULL
};

static const struct attribute_group sht30_attribute_group = {
    .attrs = sht30_attributes
};

/* Chamado quando o kernel associa o dispositivo ao driver */
static int sht30_probe(struct i2c_client *client,
                       const struct i2c_device_id *id)
{
    struct sht30_data *data;
    u16 temperature_raw, humidity_raw;
    int ret;

    dev_info(&client->dev, "Iniciando probe do SHT30\n");

    if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C)) {
        dev_err(&client->dev, "Adaptador nao suporta I2C completo\n");
        return -EOPNOTSUPP;
    }

    data = devm_kzalloc(&client->dev, sizeof(*data), GFP_KERNEL);
    if (!data)
        return -ENOMEM;

    data->client = client;
    mutex_init(&data->lock);
    i2c_set_clientdata(client, data);

    /* Testa a comunicacao antes de disponibilizar o sysfs */
    ret = sht30_read_raw(data, &temperature_raw, &humidity_raw);
    if (ret < 0) {
        dev_err(&client->dev,
                "Falha na comunicacao inicial com SHT30: %d\n", ret);
        return ret;
    }

    ret = sysfs_create_group(&client->dev.kobj,
                             &sht30_attribute_group);
    if (ret) {
        dev_err(&client->dev, "Falha ao criar atributos sysfs\n");
        return ret;
    }

    dev_info(&client->dev,
             "SHT30 reconhecido; atributos temperature e humidity criados\n");

    return 0;
}

/* Chamado quando o dispositivo e desassociado do driver */
static int sht30_remove(struct i2c_client *client)
{
    sysfs_remove_group(&client->dev.kobj, &sht30_attribute_group);

    dev_info(&client->dev, "Driver SHT30 removido\n");

    return 0;
}

static const struct of_device_id sht30_of_match[] = {
    { .compatible = "sensirion,sht30" },
    { }
};
MODULE_DEVICE_TABLE(of, sht30_of_match);

static const struct i2c_device_id sht30_id[] = {
    { "sht30_tpse2", 0 },
    { }
};
MODULE_DEVICE_TABLE(i2c, sht30_id);

static struct i2c_driver sht30_driver = {
    .driver = {
        .name = "sht30_tpse2",
        .of_match_table = sht30_of_match,
    },
    .probe = sht30_probe,
    .remove = sht30_remove,
    .id_table = sht30_id,
};

module_i2c_driver(sht30_driver);

MODULE_AUTHOR("TPSE II - UFC Campus Quixada");
MODULE_DESCRIPTION("Driver I2C proprio para sensor Sensirion SHT30");
MODULE_LICENSE("GPL");

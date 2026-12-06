// SPDX-License-Identifier: GPL-2.0
/*
 * Benchmark do SHT30 na BeagleBone Black (TPSE II).
 *
 * Compara duas formas de ler o sensor:
 *   -m i2cdev : espaco de usuario, /dev/i2c-2 (write + espera + read + CRC)
 *   -m sysfs  : driver de kernel sht30_tpse2, atributos temperature/humidity
 *
 * Cada repeticao (-r) executa N amostras (-n) de temperatura+umidade e imprime
 * uma linha CSV. Metricas: latencia por leitura, taxa de amostras (T+UR) por
 * segundo e ocupacao de CPU (processo e sistema).
 *
 * Compilar (host da toolchain):
 *   arm-tpse2-linux-musleabihf-gcc -O2 -Wall -Wextra sht30_bench.c -o sht30_bench
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

#define I2C_DEV     "/dev/i2c-2"
#define SHT30_ADDR  0x44
#define TEMP_PATH   "/sys/bus/i2c/devices/2-0044/temperature"
#define HUM_PATH    "/sys/bus/i2c/devices/2-0044/humidity"
#define WARMUP      5

static uint64_t now_ns(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static uint8_t crc8(const uint8_t *d, size_t len)
{
    uint8_t crc = 0xFF;
    size_t i;
    int b;

    for (i = 0; i < len; i++) {
        crc ^= d[i];
        for (b = 0; b < 8; b++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
    }
    return crc;
}

/* Le a linha "cpu" de /proc/stat: devolve total e ocioso (idle+iowait) */
static int read_cpu_stat(uint64_t *total, uint64_t *idle)
{
    unsigned long long v[8] = {0};
    FILE *f = fopen("/proc/stat", "r");

    if (!f)
        return -1;
    if (fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
               &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]) < 4) {
        fclose(f);
        return -1;
    }
    fclose(f);
    *total = v[0] + v[1] + v[2] + v[3] + v[4] + v[5] + v[6] + v[7];
    *idle = v[3] + v[4];
    return 0;
}

static double tv_s(struct timeval t)
{
    return (double)t.tv_sec + (double)t.tv_usec / 1e6;
}

static int cmp_d(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;

    return (x > y) - (x < y);
}

static double pct(const double *sorted, size_t n, double p)
{
    size_t i = (size_t)(p * (double)(n - 1) + 0.5);

    return sorted[i];
}

/* --- Leitura por i2c-dev (espaco de usuario) ---------------------------- */
static int i2cdev_sample(int fd, unsigned wait_us,
                         double *lat_us, double *wr_us, double *rd_us)
{
    static const uint8_t cmd[2] = {0x24, 0x00};
    uint8_t buf[6];
    uint64_t t0, t1, t2, t3;

    t0 = now_ns();
    if (write(fd, cmd, 2) != 2)
        return -1;
    t1 = now_ns();
    {
        struct timespec w = { .tv_sec = 0, .tv_nsec = (long)wait_us * 1000L };

        nanosleep(&w, NULL);
    }
    t2 = now_ns();
    if (read(fd, buf, 6) != 6)
        return -1;
    t3 = now_ns();

    if (crc8(buf, 2) != buf[2] || crc8(buf + 3, 2) != buf[5])
        return -2;

    *lat_us = (double)(t3 - t0) / 1e3;
    *wr_us  = (double)(t1 - t0) / 1e3;
    *rd_us  = (double)(t3 - t2) / 1e3;
    return 0;
}

/* --- Leitura de um atributo sysfs do driver de kernel ------------------- */
static int sysfs_read(const char *path, double *lat_us)
{
    char buf[32];
    uint64_t t0, t1;
    int fd;
    ssize_t n;

    t0 = now_ns();
    fd = open(path, O_RDONLY);
    if (fd < 0)
        return -1;
    n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    t1 = now_ns();
    if (n <= 0)
        return -1;
    buf[n] = '\0';
    (void)strtod(buf, NULL);
    *lat_us = (double)(t1 - t0) / 1e3;
    return 0;
}

static void usage(const char *p)
{
    fprintf(stderr,
            "uso: %s -m {i2cdev|sysfs} [-c config] [-n amostras] [-r repeticoes]\n"
            "          [-w espera_us (i2cdev)] [-H (imprime cabecalho)]\n", p);
    exit(1);
}

int main(int argc, char **argv)
{
    const char *mode = NULL, *cfg = "cfg";
    int n = 100, reps = 30, header = 0, opt, fd = -1;
    unsigned wait_us = 20000;

    while ((opt = getopt(argc, argv, "m:c:n:r:w:H")) != -1) {
        switch (opt) {
        case 'm': mode = optarg; break;
        case 'c': cfg = optarg; break;
        case 'n': n = atoi(optarg); break;
        case 'r': reps = atoi(optarg); break;
        case 'w': wait_us = (unsigned)atoi(optarg); break;
        case 'H': header = 1; break;
        default: usage(argv[0]);
        }
    }
    if (!mode || n <= 0 || reps <= 0)
        usage(argv[0]);

    int is_i2c = !strcmp(mode, "i2cdev");

    if (!is_i2c && strcmp(mode, "sysfs"))
        usage(argv[0]);

    if (is_i2c) {
        fd = open(I2C_DEV, O_RDWR);
        if (fd < 0) { perror(I2C_DEV); return 1; }
        if (ioctl(fd, I2C_SLAVE, SHT30_ADDR) < 0) {
            perror("ioctl I2C_SLAVE (driver de kernel ainda carregado? rmmod sht30_tpse2)");
            return 1;
        }
    }

    size_t cap = (size_t)n * 2;
    double *lat = malloc(cap * sizeof(double));
    if (!lat) return 1;

    if (header)
        printf("cfg,run,n,lat_mean_us,lat_p50_us,lat_p95_us,lat_max_us,"
               "amostra_mean_ms,taxa_hz,cpu_proc_pct,cpu_sys_pct,wr_us,rd_us,erros\n");

    /* aquecimento: descarta as primeiras leituras */
    for (int i = 0; i < WARMUP; i++) {
        double a, b, c;
        if (is_i2c) i2cdev_sample(fd, wait_us, &a, &b, &c);
        else { sysfs_read(TEMP_PATH, &a); sysfs_read(HUM_PATH, &a); }
    }

    for (int r = 0; r < reps; r++) {
        size_t nl = 0;
        int erros = 0;
        double sum_wr = 0, sum_rd = 0;
        uint64_t tot0, idl0, tot1, idl1;
        struct rusage ru0, ru1;

        read_cpu_stat(&tot0, &idl0);
        getrusage(RUSAGE_SELF, &ru0);
        uint64_t t_start = now_ns();

        for (int i = 0; i < n; i++) {
            double a = 0, w = 0, rd = 0;

            if (is_i2c) {
                if (i2cdev_sample(fd, wait_us, &a, &w, &rd) == 0) {
                    lat[nl++] = a;
                    sum_wr += w;
                    sum_rd += rd;
                } else {
                    erros++;
                }
            } else {
                if (sysfs_read(TEMP_PATH, &a) == 0) lat[nl++] = a; else erros++;
                if (sysfs_read(HUM_PATH, &a) == 0)  lat[nl++] = a; else erros++;
            }
        }

        uint64_t t_end = now_ns();
        getrusage(RUSAGE_SELF, &ru1);
        read_cpu_stat(&tot1, &idl1);

        double wall = (double)(t_end - t_start) / 1e9;
        double cpu_proc = ((tv_s(ru1.ru_utime) + tv_s(ru1.ru_stime)) -
                           (tv_s(ru0.ru_utime) + tv_s(ru0.ru_stime))) / wall * 100.0;
        double dtot = (double)(tot1 - tot0), didl = (double)(idl1 - idl0);
        double cpu_sys = dtot > 0 ? (dtot - didl) / dtot * 100.0 : 0.0;

        if (nl == 0) { fprintf(stderr, "run %d: nenhuma leitura valida\n", r); continue; }

        double sum = 0;
        for (size_t i = 0; i < nl; i++) sum += lat[i];
        double mean = sum / (double)nl, mx;
        qsort(lat, nl, sizeof(double), cmp_d);
        mx = lat[nl - 1];

        printf("%s,%d,%d,%.1f,%.1f,%.1f,%.1f,%.3f,%.3f,%.3f,%.3f,%.1f,%.1f,%d\n",
               cfg, r + 1, n, mean, pct(lat, nl, 0.50), pct(lat, nl, 0.95), mx,
               wall / n * 1e3, n / wall, cpu_proc, cpu_sys,
               is_i2c ? sum_wr / (double)nl : 0.0,
               is_i2c ? sum_rd / (double)nl : 0.0, erros);
        fflush(stdout);
    }

    free(lat);
    if (fd >= 0) close(fd);
    return 0;
}

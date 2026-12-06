## Trabalho-final-PISO

Este projeto foi desenvolvido como trabalho final da disciplina de Projeto e Implementação de Sistemas Operacionais da Universidade Federal do Ceará (UFC), Campus Quixadá.

O objetivo é implementar a comunicação com o sensor de temperatura e umidade SHT30, utilizando o protocolo I2C na plataforma BeagleBone Black, explorando a integração entre hardware e kernel Linux por meio de Device Tree, interface sysfs e aplicações em espaço de usuário.

O projeto também contempla o acesso direto ao barramento I2C por meio da interface i2c-dev, permitindo comparar diferentes abordagens de comunicação com o sensor.

# Hardware e tecnologias

- Plataforma: BeagleBone Black.
- Sensor: Sensirion SHT30.
- Protocolo de comunicação: I2C.
- Linguagem de programação: C.
- Sistema operacional: Linux.
- Configuração de hardware: Device Tree Overlay.
- Interface de comunicação: sysfs e i2c-dev.

# Organização do repositório

| Arquivo ou diretório | Descrição |
|---|---|
| `sht30_driver/` | Diretório destinado à implementação do driver do sensor. |
| `BB-SHT30-00A0.dts` | Código-fonte do Device Tree Overlay para declaração do SHT30. |
| `BB-SHT30-00A0.dtbo` | Device Tree Overlay compilado. |
| `am335x-boneblack-custom.dts` | Device Tree customizado para a BeagleBone Black. |
| `i2c_app.c` | Aplicação em C para comunicação direta com o sensor utilizando i2c-dev. |
| `i2c_app-testes.c` | Aplicação de testes utilizando o módulo i2c-stub. |
| `sht30_sysfs.c` | Aplicação em C para leitura dos atributos de temperatura e umidade disponibilizados via sysfs. |
| `sht30_40_leituras.txt` | Registro de leituras do sensor. |


# 4. Device Tree Overlay

O sensor SHT30 é declarado no barramento I2C2 da BeagleBone Black, utilizando o endereço `0x44`.

O arquivo `BB-SHT30-00A0.dts` define a compatibilidade do dispositivo com a família SHT3x e habilita o barramento I2C2.

Para compilar o overlay, utilizando o Device Tree Compiler (dtc):

```bash
dtc -@ -I dts -O dtb -o BB-SHT30-00A0.dtbo BB-SHT30-00A0.dts
```

A configuração deve ser carregada na BeagleBone Black antes da utilização do sensor.

# 5. Comunicação direta utilizando i2c-dev

A aplicação `i2c_app.c` realiza a comunicação diretamente com o sensor por meio da interface `/dev/i2c-2`, utilizando o endereço I2C `0x44`.

O procedimento de leitura consiste em:

1. Abrir o dispositivo I2C.
2. Configurar o endereço do sensor.
3. Enviar o comando de medição `0x2400`.
4. Aguardar o tempo necessário para a conversão.
5. Receber os dados de temperatura e umidade.
6. Converter os valores brutos para Celsius e umidade relativa.

### Compilação

```bash
gcc -Wall -O2 i2c_app-testes.c -o i2c_app-testes
```

### Execução

como o acesso aos dispositivos /dev/i2c-* exige privilégios de superusuário, execute o binário gerado com sudo:

```bash
sudo ./i2c_app-testes
```
# Saída esperada:

Comunicacao estabelecida com o dispositivo 0x44
Realizando leituras a cada 500ms. Pressione Ctrl+C para encerrar.

Temperatura: 25.00 C | Umidade: 50.00 %RH
Temperatura: 25.00 C | Umidade: 50.00 %RH
…

# limpeza (opcional):

```bash
sudo rmmod i2c-stub
```

## 6. Leitura por meio da interface sysfs

O arquivo `sht30_sysfs.c` contém uma aplicação que consulta os atributos de temperatura e umidade disponibilizados em:

```text
/sys/bus/i2c/devices/2-0044/temperature
/sys/bus/i2c/devices/2-0044/humidity
```

### Compilação

```bash
gcc -Wall -O2 sht30_sysfs.c -o sht30_sysfs
```

### Execução

```bash
sudo ./sht30_sysfs
```

A aplicação consulta os atributos periodicamente, apresentando os valores de temperatura em graus Celsius e umidade relativa em porcentagem.

Essa etapa depende da existência dos atributos sysfs disponibilizados pelo driver carregado no sistema.


## 8. Avaliação de desempenho

A avaliação de desempenho tem como objetivo comparar o acesso ao sensor por meio do driver no kernel Linux com a comunicação direta em espaço de usuário utilizando `i2c-dev`.

Serão considerados os seguintes indicadores:

- Tempo médio por leitura.
- Latência de comunicação.
- Vazão de leituras.
- Taxa máxima de amostragem.
- Utilização de CPU.

Os resultados experimentais e a análise comparativa devem ser apresentados nesta seção após a realização das medições.

## 9. Referências

- Sensirion. SHT3x-DIS Datasheet.
- Linux Kernel Documentation. I2C Subsystem.
- Linux Kernel Documentation. Device Tree.
- BeagleBoard.org. BeagleBone Black Documentation.

# Observações:

1. é necessário ter instalado o i2c-tools
2. talvez seja necessário alterar a linha 10 do cod. C dependendo da saída de 
i2cdetect -l

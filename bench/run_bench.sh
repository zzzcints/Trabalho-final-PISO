#!/bin/sh
# Roda toda a avaliacao de desempenho na BeagleBone Black (como root).
#
# Pre-requisitos na BBB:
#   - /home/sht30_tpse2.ko  (driver)      - /home/sht30_bench (benchmark)
#   - sensor no I2C2 (0x44), /dev/i2c-2 disponivel
#
# Saida: /home/resultados/*.csv  e  /home/resultados/ambiente.txt
# Copie a pasta resultados/ para o PC e rode:  python3 analyze.py resultados/

N=${N:-100}       # amostras (T+UR) por repeticao
R=${R:-30}        # repeticoes por configuracao (minimo exigido: 30)
BENCH=${BENCH:-/home/sht30_bench}
KO=${KO:-/home/sht30_tpse2.ko}
OUT=${OUT:-/home/resultados}

mkdir -p "$OUT"

{
  echo "data: $(date)"
  echo "kernel: $(uname -a)"
  grep -m1 -i 'model name' /proc/cpuinfo
  grep -i -E 'bogomips|Hardware' /proc/cpuinfo
  echo "N=$N R=$R"
  zcat /proc/config.gz 2>/dev/null | grep -E 'CONFIG_HZ=|CONFIG_PREEMPT|CONFIG_HIGH_RES_TIMERS|CONFIG_NO_HZ'
} > "$OUT/ambiente.txt"

load_on()  { yes > /dev/null & LOADPID=$!; sleep 1; }
load_off() { kill "$LOADPID" 2>/dev/null; wait "$LOADPID" 2>/dev/null; sleep 1; }

run_i2cdev() {   # $1 = nome da config  $2 = espera em us  $3 = on|off (carga)
  [ "$3" = on ] && load_on
  "$BENCH" -m i2cdev -c "$1" -n "$N" -r "$R" -w "$2" -H > "$OUT/$1.csv"
  [ "$3" = on ] && load_off
}

run_sysfs() {    # $1 = nome da config  $2 = on|off (carga)
  [ "$2" = on ] && load_on
  "$BENCH" -m sysfs -c "$1" -n "$N" -r "$R" -H > "$OUT/$1.csv"
  [ "$2" = on ] && load_off
}

# ---- 1) acesso direto ao barramento (driver de kernel descarregado) -------
rmmod sht30_tpse2 2>/dev/null
echo "[i2cdev] sem carga";   run_i2cdev i2cdev_idle    20000 off
echo "[i2cdev] com carga";   run_i2cdev i2cdev_load    20000 on
echo "[i2cdev] espera 16 ms (limite do sensor)"; run_i2cdev i2cdev16_idle 16000 off

# ---- 2) driver de kernel + sysfs -------------------------------------------
insmod "$KO" || { echo "falha ao carregar o driver"; exit 1; }
sleep 1
echo "[sysfs] sem carga";    run_sysfs sysfs_idle off
echo "[sysfs] com carga";    run_sysfs sysfs_load on

echo "Concluido. Arquivos em $OUT:"; ls -l "$OUT"

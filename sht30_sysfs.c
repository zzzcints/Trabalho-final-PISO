#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <errno.h>

#define TEMP_PATH "/sys/bus/i2c/devices/2-0044/temperature"
#define HUM_PATH  "/sys/bus/i2c/devices/2-0044/humidity"

#define INTERVALO_MS 500

static volatile sig_atomic_t executando = 1;

static void encerrar(int sinal)
{
    (void)sinal;
    executando = 0;
}

static int ler_atributo(const char *caminho, double *valor)
{
    FILE *arquivo = fopen(caminho, "r");

    if (arquivo == NULL) {
        perror(caminho);
        return -1;
    }

    if (fscanf(arquivo, "%lf", valor) != 1) {
        fprintf(stderr, "Erro ao interpretar %s\n", caminho);
        fclose(arquivo);
        return -1;
    }

    fclose(arquivo);
    return 0;
}

static void esperar_intervalo(void)
{
    struct timespec tempo = {
        .tv_sec = 0,
        .tv_nsec = INTERVALO_MS * 1000000L
    };

    while (nanosleep(&tempo, &tempo) == -1 &&
           errno == EINTR && executando)
        ;
}

int main(void)
{
    double temperatura;
    double umidade;

    signal(SIGINT, encerrar);
    signal(SIGTERM, encerrar);

    printf("Monitor SHT30 - Driver de Kernel TPSE II\n");
    printf("Leitura via atributos sysfs\n");
    printf("Pressione Ctrl+C para encerrar.\n\n");

    while (executando) {
        int erro_temp;
        int erro_umid;

        erro_temp = ler_atributo(TEMP_PATH, &temperatura);
        erro_umid = ler_atributo(HUM_PATH, &umidade);

        if (erro_temp == 0 && erro_umid == 0) {
            printf("Temperatura: %.2f C | Umidade: %.2f %%RH\n",
                   temperatura, umidade);
            fflush(stdout);
        } else {
            fprintf(stderr, "Falha na leitura dos atributos do SHT30.\n");
        }

        if (executando)
            esperar_intervalo();
    }

    printf("\nEncerrando monitor SHT30.\n");

    return EXIT_SUCCESS;
}

/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 10_sostener_latencia.c - sostiene /dev/cpu_dma_latency mientras vive */
/* Uso (como servicio de systemd o a mano): sudo ./10_sostener_latencia [microsegundos] */
#include <stdio.h>               /* perror, printf                                  */
#include <stdlib.h>              /* atoi                                            */
#include <stdint.h>              /* int32_t                                         */
#include <fcntl.h>               /* open, O_WRONLY                                  */
#include <unistd.h>              /* write, pause, close                             */
#include <signal.h>              /* signal, SIGTERM, SIGINT                         */

static volatile sig_atomic_t seguir = 1;
static void terminar(int s) { (void)s; seguir = 0; }    /* systemd manda SIGTERM al parar */

int main(int argc, char *argv[])
{
    int32_t us = (argc > 1) ? atoi(argv[1]) : 0;      /* 0 = ningún estado de reposo lento */

    int fd = open("/dev/cpu_dma_latency", O_WRONLY);  /* hace falta root                   */
    if (fd < 0) { perror("open /dev/cpu_dma_latency"); return 1; }

    /* El kernel espera un entero binario de 32 bits (también acepta texto hexadecimal). */
    if (write(fd, &us, sizeof us) != sizeof us) { perror("write"); return 1; }
    printf("pedido: salir de reposo en %d us como máximo; sostenido mientras viva el PID %d\n",
           (int)us, (int)getpid());
    fflush(stdout);                                   /* que llegue al journal ya          */

    signal(SIGTERM, terminar);
    signal(SIGINT, terminar);
    while (seguir) pause();          /* dormir sin gastar CPU; el pedido sigue en pie       */

    close(fd);                       /* solo aquí el kernel retira el pedido                */
    return 0;
}

/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 32_ptp_cuentas.c
 * Las cuentas de PTP y de una ventana de TSN, con números de ejemplo (capítulo 9):
 *   1. offset y retardo a partir de las cuatro marcas de tiempo t1..t4;
 *   2. qué le hace al resultado un camino asimétrico;
 *   3. cuánto dura una trama en el cable y la banda de guarda de una ventana Qbv.
 * Compilar: gcc -std=c11 -Wall -Wextra -Wpedantic -O2 32_ptp_cuentas.c -o 32_ptp_cuentas
 */
#include <stdio.h>
#include <stdint.h>

/* t1: el transmisor de tiempo manda Sync   (reloj del transmisor)
 * t2: el receptor de tiempo recibe Sync    (reloj del receptor)
 * t3: el receptor manda Delay_Req          (reloj del receptor)
 * t4: el transmisor recibe Delay_Req       (reloj del transmisor)
 * Con camino simétrico: t2 = t1 + retardo + offset   y   t4 = t3 + retardo - offset */
static void cuentas(const char *titulo, int64_t t1, int64_t t2, int64_t t3, int64_t t4)
{
    int64_t ida = t2 - t1, vuelta = t4 - t3;
    double offset = (double)(ida - vuelta) / 2.0;   /* cuánto adelanta el receptor */
    double retardo = (double)(ida + vuelta) / 2.0;  /* retardo medio de un sentido */
    printf("%-14s t2-t1=%6lld  t4-t3=%6lld  -> offset %+8.1f ns, retardo %7.1f ns\n",
           titulo, (long long)ida, (long long)vuelta, offset, retardo);
}

int main(void)
{
    /* Valores del ejemplo: el receptor adelanta 1500 ns y el cable tarda 600 ns cada sentido */
    const int64_t OFF = 1500, IDA = 600;
    int64_t t1 = 1000000;                 /* ns, hora del transmisor */
    int64_t t2 = t1 + IDA + OFF;          /* lo que marca el reloj del receptor al recibir */
    int64_t t3 = t2 + 20000;              /* el receptor contesta 20 µs después */
    int64_t t4 = t3 + IDA - OFF;          /* llega al transmisor: su reloj va 1500 ns detrás */
    printf("1. Camino simétrico (offset real +1500 ns, retardo real 600 ns)\n");
    cuentas("   simétrico", t1, t2, t3, t4);

    /* 2. Mismo offset, pero la ida tarda 800 ns y la vuelta 400 ns (media: 600 ns) */
    printf("2. Camino asimétrico: ida 800 ns, vuelta 400 ns\n");
    t2 = t1 + 800 + OFF;
    t3 = t2 + 20000;
    t4 = t3 + 400 - OFF;
    cuentas("   asimétrico", t1, t2, t3, t4);
    printf("   error = (ida - vuelta) / 2 = %d ns, y PTP no lo puede ver\n\n", (800 - 400) / 2);

    /* 3. Tiempo en el cable: preámbulo y SFD (8) + trama + FCS + separación entre tramas (12) */
    printf("3. Duración en el cable (preámbulo, FCS y separación incluidos)\n");
    printf("   trama(bytes)   100 Mbit/s (µs)   1 Gbit/s (µs)\n");
    static const int tramas[] = {64, 128, 256, 1522};    /* 1522: la mayor, con etiqueta VLAN */
    for (int i = 0; i < 4; i++) {
        int bytes_cable = 8 + tramas[i] + 12;             /* tramas[i] ya incluye el FCS */
        double us100 = bytes_cable * 8 / 100.0;           /* 100 bit/µs */
        double us1g = bytes_cable * 8 / 1000.0;           /* 1000 bit/µs */
        printf("   %8d      %12.2f      %12.3f\n", tramas[i], us100, us1g);
    }
    /* Banda de guarda: antes de abrir la ventana protegida, la puerta del resto se cierra con
     * anticipación igual a la trama más larga, para que ninguna quede a mitad de camino. */
    double guarda100 = (8 + 1522 + 12) * 8 / 100.0;
    double ciclo = 1000.0, ventana = 50.0;                /* µs: ciclo de 1 ms, ventana de 50 µs */
    printf("\n   Ciclo %.0f µs, ventana protegida %.0f µs, banda de guarda a 100 Mbit/s %.2f µs\n",
           ciclo, ventana, guarda100);
    printf("   queda para el tráfico común: %.2f µs por ciclo (%.1f %%)\n",
           ciclo - ventana - guarda100, 100.0 * (ciclo - ventana - guarda100) / ciclo);
    return 0;
}

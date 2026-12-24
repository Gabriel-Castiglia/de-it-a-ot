/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 21_estados.c - Decodifica palabras de estado de un drive CiA 402 y dice qué mandar.
 * Capítulo 6, sección 6.2.   gcc -std=c11 -Wall -Wextra -O2 21_estados.c -o 21_estados
 * Uso: ./21_estados               (tabla con valores típicos)
 *      ./21_estados 0x0637 ...    (los valores que se pasen, en hexadecimal)
 */
#include <stdio.h>
#include <stdlib.h>
#include "21_cia402.h"

static void una(uint16_t sw)
{
    cia402_estado e = cia402_decodificar(sw);
    int cw = cia402_paso_hacia_operacion(e);
    printf("0x%04X  &0x6F=0x%04X  %-24s", sw, sw & 0x006F, CIA402_NOMBRE[e]);
    if (cw < 0)
        printf("  esperar");
    else
        printf("  mandar 0x%04X", cw);
    if (e == FAULT) printf(" (un pulso, por orden de una persona)");
    if (e == QUICK_STOP_ACTIVE) printf(" (0x0000, solo con el eje quieto)");
    /* Los bits que no deciden el estado pero se miran en cada ciclo. */
    if (sw & SW_LLEGO)  printf("  [bit 10]");
    if (sw & SW_BIT12)  printf("  [bit 12]");
    if (sw & SW_BIT13)  printf("  [bit 13]");
    if (!(sw & SW_REMOTO)) printf("  [sin bit 9]");
    printf("\n");
}

int main(int argc, char **argv)
{
    /* Valores que se ven en un arranque real, en este orden; después, una parada rápida,
     * dos de falla y dos sin el bit 9. */
    static const uint16_t tipicos[] = { 0x0250, 0x0231, 0x0233, 0x0637, 0x1237,
                                        0x0217, 0x021F, 0x0218, 0x0050, 0x0000 };
    if (argc > 1) {
        for (int i = 1; i < argc; i++)
            una((uint16_t)strtoul(argv[i], NULL, 16));   /* acepta "0x0637" o "637" */
        return 0;
    }
    for (size_t i = 0; i < sizeof tipicos / sizeof tipicos[0]; i++)
        una(tipicos[i]);

    /* La trampa: comparar la palabra entera. Con el bit 9 (remoto) y el 4 (tensión)
     * en 1, "sw == 0x0027" no se cumple nunca, aunque el drive esté habilitado.      */
    uint16_t sw = 0x0637;
    printf("\nsw = 0x%04X: (sw == 0x0027) da %d; ((sw & 0x006F) == 0x0027) da %d\n",
           sw, sw == 0x0027, (sw & 0x006F) == 0x0027);
    return 0;
}

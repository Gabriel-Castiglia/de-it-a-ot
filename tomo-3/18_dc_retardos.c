/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 18_dc_retardos.c - las tres cuentas de Distributed Clocks, con números de ejemplo.
   1) Retardo de propagación: a partir de las horas de recepción que cada SubDevice
      anotó en sus puertos (registros 0x0900 y 0x0904) cuando pasó la trama de medición.
   2) Offset: cuánto hay que sumarle al reloj local de cada uno para que diga la hora
      del reloj de referencia (lo que el MainDevice escribe en 0x0920).
   3) Deriva: un reloj que adelanta 50 ppm, con y sin el lazo de corrección.
   Las horas de entrada son de ejemplo; las cuentas son las que hace un MainDevice.
   Compilar: gcc -std=c11 -Wall -Wextra -O2 18_dc_retardos.c -o 18_dc_retardos */
#include <stdio.h>
#include <stdint.h>

#define N 4                               /* SubDevices en línea; el 1 es la referencia */

int main(void)
{
    /* Horas locales (ns, 32 bits) anotadas por cada SubDevice cuando la misma trama
       pasó por su puerto 0 (ida) y volvió por su puerto 1 (vuelta). Cada reloj tiene
       su propio origen: los valores absolutos no se comparan entre equipos, solo las
       diferencias dentro de un mismo equipo. El último no tiene puerto 1 conectado. */
    uint32_t p0[N] = { 1000000u, 7340520u,  52000980u, 900001510u };
    uint32_t p1[N] = { 1003120u, 7342600u,  52002040u, 0 };
    uint32_t vuelta[N];                    /* cuánto tardó la trama en ir y volver desde i */
    int32_t tramo[N];                      /* retardo entre i-1 e i */
    int32_t retardo[N];                    /* retardo acumulado desde la referencia */

    for (int i = 0; i < N; i++)            /* resta en 32 bits sin signo: tolera el desborde */
        vuelta[i] = (i < N - 1) ? (uint32_t)(p1[i] - p0[i]) : 0;

    retardo[0] = 0;
    printf("SubDevice  vuelta(ns)  tramo(ns)  retardo desde la referencia(ns)\n");
    printf("    1      %6u          -            0\n", vuelta[0]);
    for (int i = 1; i < N; i++) {
        /* lo que tarda en ir y volver desde i-1, menos lo que tarda desde i,
           es dos veces el tramo entre los dos (ida y vuelta por el mismo cable) */
        tramo[i] = (int32_t)(vuelta[i - 1] - vuelta[i]) / 2;
        retardo[i] = retardo[i - 1] + tramo[i];
        printf("    %d      %6u      %6d       %6d\n", i + 1, vuelta[i], tramo[i], retardo[i]);
    }

    /* Offset: la trama de medición pasó por la referencia a la hora p0[0] (hora de la
       referencia) y llegó al SubDevice i retardo[i] ns más tarde. En ese instante el reloj
       local de i decía p0[i]. Lo que hay que sumarle para que diga la hora de la referencia: */
    printf("\nSubDevice  offset a escribir en 0x0920 (ns)\n");
    for (int i = 0; i < N; i++) {
        int64_t off = ((int64_t)p0[0] + retardo[i]) - (int64_t)p0[i];
        printf("    %d      %+lld\n", i + 1, (long long)off);
    }

    /* Deriva: el reloj del SubDevice 2 adelanta 50 ppm = 50 ns por cada ms. Cada ciclo de
       1 ms el MainDevice manda la hora de la referencia (ARMW/FRMW sobre 0x0910) y el
       SubDevice compara. Modelo simplificado del lazo: corrige una fracción del error y
       acumula una corrección de velocidad. Un ESC real lo hace con su propio filtro. */
    double err_libre = 0, err = 0, velocidad = 0;
    const double deriva = 50.0;            /* ns ganados por ciclo de 1 ms */
    printf("\nciclo  sin corrección(ns)  con corrección(ns)\n");
    for (int c = 1; c <= 400; c++) {
        err_libre += deriva;               /* nadie lo corrige: crece sin parar */
        err += deriva + velocidad;         /* el lazo ajusta la velocidad del reloj */
        velocidad -= 0.05 * err;           /* integral: aprende la deriva */
        err -= 0.3 * err;                  /* proporcional: recorta parte del error */
        if (c == 1 || c == 2 || c == 5 || c == 10 || c == 20 || c == 50 || c == 100 || c == 400)
            printf("%5d  %18.0f  %18.1f\n", c, err_libre,
                   (err > -0.05 && err < 0.05) ? 0.0 : err);   /* sin "-0.0" */
    }
    return 0;
}

/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 22_grilla.c - Por qué un lazo periódico de RTOS no debe reiniciar su referencia de tiempo.
 * Capítulo 7, sección 7.3. Simula, con un reloj virtual, el "esperar hasta" de un RTOS
 * (xTaskDelayUntil en FreeRTOS, un manejador cíclico en µITRON): la tarea despierta en
 * múltiplos exactos del período, salvo que el código pise la referencia.
 *   gcc -std=c11 -Wall -Wextra -O2 22_grilla.c -o 22_grilla
 *   ./22_grilla [periodo_us] [vueltas] [cada_cuantas_una_larga] [duracion_larga_us]
 */
#include <stdio.h>
#include <stdlib.h>

typedef struct { long vueltas, tarde; double fin_us; } resultado;

/* politica 0: la referencia avanza siempre un período (la grilla no se mueve).
 * politica 1: si la vuelta se pasó del período, la referencia se reinicia a "ahora"
 *             (el error: una línea como 'ultimo = ahora' en el camino de sobrecarga). */
static resultado correr(int politica, long periodo, long n, long cada, long larga)
{
    resultado r = {0, 0, 0};
    long ahora = 0, ultimo = 0;                    /* µs, reloj virtual */
    for (long v = 0; v < n; v++) {
        long trabajo = (v % cada == cada - 1) ? larga : periodo * 3 / 10;  /* 30 % o una larga */
        ahora += trabajo;                          /* la vuelta trabaja */
        long objetivo = ultimo + periodo;          /* el próximo despertar de la grilla */
        if (ahora >= objetivo) {                   /* llegó tarde: no hay que dormir */
            r.tarde++;
            if (politica == 1) ultimo = ahora;     /* EL ERROR: corre la grilla para siempre */
            else               ultimo = objetivo;  /* la grilla sigue en su lugar */
        } else {
            ahora = objetivo;                      /* dormir hasta el objetivo */
            ultimo = objetivo;
        }
        r.vueltas++;
    }
    r.fin_us = (double)ahora;
    return r;
}

int main(int argc, char **argv)
{
    long periodo = argc > 1 ? atol(argv[1]) : 1000;   /* 1 ms */
    long n       = argc > 2 ? atol(argv[2]) : 100000;
    long cada    = argc > 3 ? atol(argv[3]) : 300;    /* una vuelta larga cada 300 */
    long larga   = argc > 4 ? atol(argv[4]) : 1900;   /* que dura 1,9 períodos */
    printf("período %ld µs, %ld vueltas, una de %ld µs cada %ld\n", periodo, n, larga, cada);
    const char *nombre[] = { "referencia que avanza un período", "referencia reiniciada al llegar tarde" };
    for (int p = 0; p < 2; p++) {
        resultado r = correr(p, periodo, n, cada, larga);
        printf("%-38s: período medio %.2f µs, vueltas tarde %ld, atraso %.1f ms\n",
               nombre[p], r.fin_us / r.vueltas, r.tarde, (r.fin_us - (double)n * periodo) / 1000);
    }
    return 0;
}

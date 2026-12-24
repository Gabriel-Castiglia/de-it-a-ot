/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 33_scan.c  -  Un ciclo de PLC (scan) escrito en C, para ver qué hace por dentro
 * un programa de IEC 61131-3. No es CODESYS ni ningún runtime real: es el MISMO
 * modelo de ejecución (leer entradas -> ejecutar la lógica -> escribir salidas),
 * para que se vea por qué un enclavamiento "se sostiene" y cómo cuenta un TON.
 *
 * Reproduce tres de los ejemplos del capítulo, en un solo barrido por iteración:
 *   - Enclavamiento (seal-in):  Motor := (Marcha OR Motor) AND NOT Paro;
 *   - Temporizador TON:         la salida se pone en 1 PT milisegundos después
 *                               de que la entrada se puso en 1, y no antes.
 *   - Contador CTUD:            cuenta flancos de subida de arriba y de abajo.
 *
 * Compilar:  gcc -std=c11 -Wall -Wextra -Wpedantic -O2 33_scan.c -o 33_scan
 * Correr:    ./33_scan
 */
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>

/* ----- El bloque TON, tal como lo define IEC 61131-3 -------------------------
 * Un bloque de función tiene ESTADO propio que sobrevive entre barridos: por eso
 * es una struct, no una función suelta. 'IN' es la entrada, 'PT' el tiempo
 * preseleccionado (preset), 'Q' la salida, 'ET' el tiempo transcurrido.         */
typedef struct {
    bool    q;          /* salida Q: 1 cuando IN estuvo en 1 durante PT          */
    uint32_t et;        /* ET: tiempo transcurrido con IN en 1, en ms            */
} Ton;

/* Un "barrido" del TON. dt_ms = cuánto tiempo pasó desde el barrido anterior.   */
static void ton(Ton *t, bool in, uint32_t pt_ms, uint32_t dt_ms)
{
    if (!in) {                 /* IN en 0: el temporizador se resetea de inmediato */
        t->et = 0;
        t->q  = false;
    } else {                   /* IN en 1: acumula tiempo hasta llegar a PT        */
        if (t->et < pt_ms) {
            t->et += dt_ms;
            if (t->et > pt_ms) t->et = pt_ms;  /* ET no pasa de PT                 */
        }
        t->q = (t->et >= pt_ms);               /* Q se enciende solo al llegar     */
    }
}

/* ----- El bloque CTUD (contador arriba/abajo) -------------------------------- */
typedef struct {
    int16_t cv;         /* CV: valor actual del contador                          */
    bool    cu_previa;  /* estado anterior de CU, para contar solo los flancos    */
    bool    cd_previa;  /* estado anterior de CD                                   */
} Ctud;

static void ctud(Ctud *c, bool cu, bool cd, bool reset, int16_t pv, bool *qu, bool *qd)
{
    if (reset) c->cv = 0;                               /* RESET manda sobre todo */
    else {
        if (cu && !c->cu_previa && c->cv < 32767) c->cv++;  /* flanco de subida de CU */
        if (cd && !c->cd_previa && c->cv > -32768) c->cv--; /* flanco de subida de CD */
    }
    c->cu_previa = cu;
    c->cd_previa = cd;
    *qu = (c->cv >= pv);   /* QU: llegó al preset                                  */
    *qd = (c->cv <= 0);    /* QD: llegó a cero                                     */
}

int main(void)
{
    /* Imagen de proceso de entradas: una copia que se lee UNA vez por barrido.
     * Toda la lógica trabaja sobre esta copia, no sobre el mundo real: por eso una
     * entrada que cambia a mitad de barrido no se ve hasta el barrido siguiente.   */
    bool Marcha, Paro;          /* botones del enclavamiento (pulsadores)          */
    bool Motor = false;         /* salida con memoria: se sostiene sola            */

    Ton  t1 = {0};
    Ctud piezas = {0};
    bool QU, QD;

    const uint32_t PT_MS = 500;   /* el TON enciende 500 ms después               */
    const uint32_t DT_MS = 100;   /* cada barrido representa 100 ms de reloj       */
    const int16_t  PV    = 3;     /* el contador avisa a las 3 piezas             */

    /* Un guion de entradas, un renglón por barrido: {Marcha, Paro, sensorTON,
     * sensorSube, sensorBaja}. Es lo que "vería" el PLC en cada ciclo.
     * En los barridos 2 y 3 el sensor de piezas sigue en 1: es UNA pieza.       */
    struct { bool marcha, paro, ton_in, sube, baja; } guion[] = {
        {0,0,0,0,0}, {1,0,0,0,0}, {0,0,1,1,0}, {0,0,1,1,0}, {0,0,1,0,0},
        {0,0,1,1,0}, {0,0,1,0,0}, {0,0,0,1,0}, {0,1,0,0,1}, {1,0,0,0,0},
    };
    const int N = (int)(sizeof guion / sizeof guion[0]);

    printf("barrido  t(ms)  Marcha Paro | Motor | TON.Q PT=%3ums | CV QU QD\n", PT_MS);
    printf("-------  -----  ------ ---- | ----- | ---------------- | --------\n");

    for (int k = 0; k < N; k++) {
        /* 1) LEER ENTRADAS a la imagen de proceso (una sola vez)                  */
        Marcha = guion[k].marcha;
        Paro   = guion[k].paro;

        /* 2) EJECUTAR LA LÓGICA sobre la imagen de proceso                        */
        Motor = (Marcha || Motor) && !Paro;       /* enclavamiento (seal-in)       */
        ton(&t1, guion[k].ton_in, PT_MS, DT_MS);  /* temporizador                  */
        ctud(&piezas, guion[k].sube, guion[k].baja, false, PV, &QU, &QD);

        /* 3) ESCRIBIR SALIDAS (aquí solo las mostramos)                           */
        printf("  %2d     %4u     %d     %d   |   %d   |   %d    ET=%3u    | %2d  %d  %d\n",
               k, (unsigned)k * DT_MS, Marcha, Paro, Motor,
               t1.q, (unsigned)t1.et, piezas.cv, QU, QD);
    }
    return 0;
}

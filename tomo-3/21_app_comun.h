/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 21_app_comun.h - Lo que comparten las tres aplicaciones de ejemplo del capítulo 6:
 * el ciclo, la conversión de milisegundos a llamadas y el arranque. Las dos de PP, también la parada.
 */
#ifndef APP_COMUN_H
#define APP_COMUN_H
#include <stdio.h>
#include <stdlib.h>
#include "21_drive_sim.h"

#define CICLO_US  250                              /* el ciclo de E/S del MainDevice      */
#define MS(x)     ((x) * 1000 / CICLO_US)          /* milisegundos -> llamadas al ciclo   */
#define UNID_REV  10000                            /* unidades de usuario por vuelta: se  */
                                                   /* LEEN del drive (sección 6.4)       */
#define MREV(m)   ((int32_t)((int64_t)(m) * UNID_REV / 1000))   /* milésimas de vuelta -> unidades */

static long g_ciclo;                               /* contador de llamadas, solo para imprimir */
#define LOG(...)  (printf("%6ld %8.2f ms  ", g_ciclo, g_ciclo * CICLO_US / 1000.0), printf(__VA_ARGS__))

/* Un paso del arranque CiA 402. Se llama una vez por ciclo, NUNCA espera.
 * st: 0 = mandar Shutdown, 1 = Switch on, 2 = Enable operation, 3 = listo.
 * Mientras arranca, el destino es la posición real: sin eso, en CSP el eje salta al habilitarse. */
static inline int arrancar(drive_sim *d, int *st, int8_t modo)
{
    uint16_t est = d->sw & 0x006F;
    d->destino = d->pos_real;
    switch (*st) {
    case 0: d->cw = CW_SHUTDOWN;         if (est == 0x0021) *st = 1; break;
    case 1: d->cw = CW_SWITCH_ON;        if (est == 0x0023) *st = 2; break;
    case 2: d->cw = CW_ENABLE_OPERATION;
            if (est == 0x0027 && d->modo_en_uso == modo) *st = 3;   /* y el modo confirmado */
            break;
    }
    return *st == 3;
}

/* Un paso de la parada: 0x0002 mientras el eje se mueva y 0x0000 solo quieto (100 ms sin moverse más
 * de 1 mrev). Una vez por ciclo. Devuelve 1 cuando el drive ya no da torque, o si no informa (sw = 0). */
typedef struct { int32_t pos; long quieto, ciclos; } freno;     /* empieza en cero */
static inline int frenar(drive_sim *d, freno *f)
{
    uint16_t est = d->sw & 0x006F;
    int con_torque = est == 0x0027 || est == 0x0007 || (est & 0x004F) == 0x000F;
    if (!con_torque) {
        d->cw = d->sw ? CW_DESHABILITAR_TENSION : CW_QUICK_STOP;   /* sin datos: frenar */
        *f = (freno){0};
        return 1;
    }
    f->quieto = labs((long)d->pos_real - f->pos) <= MREV(1) ? f->quieto + 1 : 0;
    if (f->quieto == 0) f->pos = d->pos_real;      /* se movió más de 1 mrev: otra referencia */
    d->cw = f->quieto >= MS(100) ? CW_DESHABILITAR_TENSION : CW_QUICK_STOP;
    if (f->quieto == MS(100))
        LOG("aviso: quieto y con torque, sw 0x%04X (¿0x605A de 5 a 8?): se manda 0x0000\n", d->sw);
    if (++f->ciclos == MS(3000))
        LOG("aviso: 3 s frenando y no para: hace falta la parada de emergencia\n");
    return 0;
}
#endif

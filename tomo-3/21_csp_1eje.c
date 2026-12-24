/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 21_csp_1eje.c - Posición cíclica sincronizada (CSP) para un eje: la aplicación arma la rampa.
 * Capítulo 6, sección 6.6.
 *   gcc -std=c11 -Wall -Wextra -O2 21_csp_1eje.c -o 21_csp_1eje -lm
 *   ./21_csp_1eje               rampa trapezoidal de 0 a 1500 mrev y vuelta
 *   ./21_csp_1eje salto         manda el destino de golpe, sin rampa
 *   ./21_csp_1eje sin-copiar    no copia la posición real al destino durante el arranque
 * Las dos últimas repiten un error a propósito: en un motor real, el eje puede moverse antes de que el
 * drive entre en falla. Todo el programa es para el simulador: habilita y mueve apenas se lo ejecuta.
 * Termina ante una falla o si el drive deja de informar, no se habilita en 1 s o se deshabilita solo;
 * en esos casos sale con 1.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "21_app_comun.h"

/* Generador trapezoidal en aritmética entera. Todo en micro-vueltas (µrev = mrev x 1000) para
 * que los redondeos de cada ciclo no se acumulen: con mrev enteros, 0,45 mrev por ciclo se
 * redondearía a 0 o a 1 y el perfil saldría torcido. */
typedef struct { int64_t pos, vel; } perfil;        /* µrev y µrev/s */
#define DT_US          CICLO_US
#define MAX_PASO_UREV  2000                         /* tope de seguridad: 2 mrev por ciclo */

/* Avanza un ciclo hacia 'dest'. Devuelve 1 cuando llegó. vmax en µrev/s, acel en µrev/s^2. */
static int perfil_paso(perfil *p, int64_t dest, int64_t vmax, int64_t acel)
{
    int64_t falta = dest - p->pos;
    int64_t dv = acel * DT_US / 1000000;            /* cuánto cambia la velocidad en un ciclo */
    int64_t frenado = p->vel * p->vel / (2 * acel); /* distancia para frenar desde vel: v^2/2a */
    int64_t s = falta >= 0 ? 1 : -1;
    if (llabs(falta) <= frenado)                    /* ya hay que frenar */
        p->vel -= (p->vel > 0 ? 1 : -1) * (llabs(p->vel) < dv ? llabs(p->vel) : dv);
    else if (llabs(p->vel) < vmax)                  /* si no, acelerar hasta la de crucero */
        p->vel += s * dv;
    if (llabs(p->vel) > vmax) p->vel = s * vmax;
    int64_t paso = p->vel * DT_US / 1000000;
    if (llabs(paso) > MAX_PASO_UREV) paso = (paso > 0 ? 1 : -1) * MAX_PASO_UREV;
    p->pos += paso;
    if (llabs(dest - p->pos) <= 1000 && llabs(p->vel) <= dv) {  /* a 1 mrev y casi quieto */
        p->pos = dest; p->vel = 0;
        return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    const char *variante = argc > 1 ? argv[1] : "";
    drive_sim d;
    drive_iniciar(&d, CICLO_US / 1e6, 4321);        /* el eje quedó en 4321 unidades */
    int st = 0, tramo = 0, hay_origen = 0, hubo_datos = 0, codigo = 0;
    int32_t origen = 0;
    long t0 = 0;
    perfil p = {0, 0};
    static const int64_t DEST_MREV[] = { 1500, 0 };

    for (g_ciclo = 0; g_ciclo < 40000; g_ciclo++) {
        uint16_t sw = d.sw;
        if ((sw == 0 && hubo_datos) || (st < 3 && g_ciclo > MS(1000))) {
            LOG("%s: parada rápida\n", sw ? "no se habilitó en 1 s" : "sin datos del drive");
            d.cw = CW_QUICK_STOP; drive_ciclo(&d); codigo = 1;       /* la última orden: frenar */
            break;
        }
        if (sw != 0) {
            hubo_datos = 1;
            d.modo = MODO_CSP;
            if (sw & SW_FALLA) {
                LOG("FALLA: 0x603F = 0x%04X, consigna %d, posición %d, error %d unidades\n",
                    d.cod_error, d.destino, d.pos_real, d.destino - d.pos_real);
                codigo = 1; break;
            }
            if (st == 3 && (sw & 0x006F) != 0x0027) {                /* por STO, por ejemplo: sale con 1 */
                LOG("el drive se deshabilitó solo: sw 0x%04X, posición %d\n", sw, d.pos_real);
                d.cw = CW_QUICK_STOP; drive_ciclo(&d); codigo = 1; break;      /* si aún se mueve, frenar */
            }
            if (st < 3) {
                arrancar(&d, &st, MODO_CSP);
                if (strcmp(variante, "sin-copiar") == 0) d.destino = 0;   /* el error a propósito */
                if (st == 3) { origen = d.pos_real; hay_origen = 1; t0 = g_ciclo + 1;
                               LOG("Operation enabled en CSP, origen %d\n", origen); }
            } else if (hay_origen && tramo < 2) {
                int64_t dest = DEST_MREV[tramo] * 1000;              /* a µrev */
                int llego;
                if (strcmp(variante, "salto") == 0) { p.pos = dest; llego = 1; }   /* sin rampa */
                else llego = perfil_paso(&p, dest, 1800 * 1000, 8000 * 1000); /* 1800 mrev/s, 8000 mrev/s^2 */
                d.destino = origen + (int32_t)(p.pos * UNID_REV / 1000000); /* µrev -> unidades */
                d.cw = CW_ENABLE_OPERATION;                          /* en CSP no hay pulsos */
                if (llego) {
                    LOG("tramo %d: llegó a %lld mrev en %ld ciclos (%.3f s)\n", tramo,
                        (long long)DEST_MREV[tramo], g_ciclo - t0 + 1, (g_ciclo - t0 + 1) * CICLO_US / 1e6);
                    tramo++; t0 = g_ciclo + 1;
                }
            } else
                d.cw = CW_ENABLE_OPERATION;                          /* quieto en el último punto */
        }
        drive_ciclo(&d);
    }
    LOG("fin: sw 0x%04X, posición %d (origen %d)\n", d.sw, d.pos_real, origen);
    return codigo;
}

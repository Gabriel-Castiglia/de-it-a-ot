/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 21_pp_2ejes.c - Dos ejes: búsqueda de origen y después posición por perfil coordinada.
 * Capítulo 6, sección 6.7.
 *   gcc -std=c11 -Wall -Wextra -O2 21_pp_2ejes.c -o 21_pp_2ejes -lm
 *   ./21_pp_2ejes                 los dos ejes con el mismo perfil
 *   ./21_pp_2ejes perfil-distinto el eje 2 se quedó con otras rampas (dos SDO que no entraron)
 *   ./21_pp_2ejes falla           el eje 2 entra en falla a mitad de un movimiento
 *   ./21_pp_2ejes falla-6         lo mismo, y el eje 1 quedó con 0x605A = 6: para y no suelta
 *   ./21_pp_2ejes sin-datos       el eje 2 deja de informar a mitad de un movimiento
 * Cada ciclo la aplicación escribe las salidas de los DOS drives y después "sale la trama":
 * los dos reciben el destino y el bit 4 en el mismo ciclo. Si un eje falla, se deshabilita, deja de
 * informar o tarda de más, el otro frena con rampa y el programa termina sin rehabilitar: eso lo
 * ordena una persona. Es para el simulador: habilita y mueve apenas se lo ejecuta.
 */
#include <stdlib.h>
#include <string.h>
#include "21_app_comun.h"

#define N 2
static drive_sim eje[N];
static int hubo_datos[N];                          /* 1 desde que cada drive informó algo válido */

static void configurar(int perfil_distinto)        /* lo que la app hace en Pre-Op, por SDO */
{
    for (int k = 0; k < N; k++) {
        /* El método de homing: primero como dice la norma (1 byte), después en 2 bytes. */
        uint32_t r = drive_sdo_escribir(&eje[k], OD_METODO_HOMING, 0, 33, 1);
        printf("eje %d: 0x6098 <- 33 en 1 byte: %s", k + 1, r ? "" : "aceptado\n");
        if (r) {
            printf("abort 0x%08X; ", r);
            r = drive_sdo_escribir(&eje[k], OD_METODO_HOMING, 0, 33, 2);
            printf("en 2 bytes: %s\n", r ? "abort" : "aceptado");
        }
        drive_sdo_escribir(&eje[k], OD_VEL_PERFIL, 0, MREV(800), 4);
        uint32_t acel = (perfil_distinto && k == 1) ? MREV(2000) : MREV(4000);
        drive_sdo_escribir(&eje[k], OD_ACEL_PERFIL, 0, acel, 4);
        drive_sdo_escribir(&eje[k], OD_DECEL_PERFIL, 0, acel, 4);        /* la rampa de frenar */
        drive_sdo_escribir(&eje[k], OD_ACEL_PARADA, 0, MREV(8000), 4);   /* la parada rápida */
        drive_sdo_escribir(&eje[k], OD_OPCION_QS, 0, 2, 2);   /* y que al final suelte el torque */
    }
}

/* Se llama en cada ciclo. Devuelve 1 si hay que frenar los dos ejes. */
static int algo_anda_mal(const int st[N], long en_paso)
{
    int mal = 0;
    for (int k = 0; k < N; k++) {
        uint16_t sw = eje[k].sw;
        if (sw == 0) {                              /* antes del primer dato, solo se espera */
            if (hubo_datos[k]) { LOG("eje %d: dejó de informar\n", k + 1); mal = 1; }
        } else if (sw & SW_FALLA) {
            LOG("eje %d: FALLA, 0x603F = 0x%04X, pos %d\n", k + 1, eje[k].cod_error, eje[k].pos_real); mal = 1;
        } else if (st[k] == 3 && (sw & 0x006F) != 0x0027) {
            LOG("eje %d: se deshabilitó solo, sw 0x%04X\n", k + 1, sw); mal = 1;
        }
    }
    if (!mal && en_paso > MS(3000)) { LOG("se agotó el tiempo del paso\n"); mal = 1; }
    return mal;
}

int main(int argc, char **argv)
{
    int perfil_distinto = argc > 1 && strcmp(argv[1], "perfil-distinto") == 0;
    drive_iniciar(&eje[0], CICLO_US / 1e6, 1500);   /* cada eje quedó en otro lugar...     */
    drive_iniciar(&eje[1], CICLO_US / 1e6, 2200);
    eje[0].pulso_z = -1800; eje[1].pulso_z = -2600;  /* ...y su referencia física también  */
    eje[1].latencia_acuse = 12;                      /* el eje 2 tarda más en arrancar     */
    if (argc > 1 && strncmp(argv[1], "falla", 5) == 0) eje[1].falla_en_ciclo = 12000;
    if (argc > 1 && strcmp(argv[1], "sin-datos") == 0) eje[1].mudo_en_ciclo = 12000;
    configurar(perfil_distinto);
    if (argc > 1 && strcmp(argv[1], "falla-6") == 0) eje[0].opcion_qs = 6;   /* un SDO que no entró */

    static const int32_t PUNTOS[] = { 500, -500, 1000, 0 };   /* mrev, iguales para los dos */
    int st[N] = {0}, seq = 0, seq_previa = 0, i = 0;
    long en_paso = 0, t_pulso = 0, t_acuse[N] = {0}, t_llego[N] = {0};
    int armado[N] = {0};
    freno fr[N] = {{0}};

    for (g_ciclo = 0; g_ciclo < 60000 && seq < 7; g_ciclo++) {
        int listos = 1;
        for (int k = 0; k < N; k++) { if (eje[k].sw) hubo_datos[k] = 1; listos &= hubo_datos[k]; }
        en_paso = (seq == seq_previa) ? en_paso + 1 : 0;   /* cuánto lleva en este paso */
        seq_previa = seq;
        if (seq < 6 && algo_anda_mal(st, en_paso)) { LOG("se frenan los dos ejes\n"); seq = 6; }
        if (listos || seq == 6) switch (seq) {
        case 0:                                     /* habilitar los dos, en modo homing */
            for (int k = 0; k < N; k++) { eje[k].modo = MODO_HM; arrancar(&eje[k], &st[k], MODO_HM); }
            if (st[0] == 3 && st[1] == 3) { LOG("los dos en Operation enabled, modo 6\n"); seq = 1; }
            break;
        case 1:                                     /* arrancar el homing: bit 4 en los dos */
            for (int k = 0; k < N; k++) eje[k].cw = 0x001F;
            if ((eje[0].sw & eje[1].sw & (SW_BIT12 | SW_LLEGO)) == (SW_BIT12 | SW_LLEGO)) {
                LOG("homing terminado en los dos: pos %d y %d\n", eje[0].pos_real, eje[1].pos_real);
                seq = 2;
            }
            break;
        case 2:                                     /* pasar a PP y confirmarlo en 0x6061 */
            for (int k = 0; k < N; k++) {
                eje[k].modo = MODO_PP; eje[k].cw = CW_ENABLE_OPERATION; eje[k].destino = eje[k].pos_real;
            }
            if (eje[0].modo_en_uso == MODO_PP && eje[1].modo_en_uso == MODO_PP) {
                LOG("los dos en PP\n"); seq = 3;
            }
            break;
        case 3:                                     /* el mismo destino y el pulso, en la MISMA trama */
            if (i == 4) { seq = 7; break; }           /* terminó */
            for (int k = 0; k < N; k++) {
                eje[k].destino = MREV(PUNTOS[i]); eje[k].cw = 0x003F;
                t_acuse[k] = t_llego[k] = -1; armado[k] = 0;
            }
            t_pulso = g_ciclo; seq = 4;
            break;
        case 4:                                     /* el bit 4 baja solo con el acuse de los DOS   */
            for (int k = 0; k < N; k++) {
                if ((eje[k].sw & SW_BIT12) && t_acuse[k] < 0) t_acuse[k] = g_ciclo - t_pulso;
            }
            if (t_acuse[0] >= 0 && t_acuse[1] >= 0) {
                for (int k = 0; k < N; k++) eje[k].cw = CW_ENABLE_OPERATION;
                seq = 5;
            }
            break;
        case 5:                                     /* esperar la llegada de los dos */
            for (int k = 0; k < N; k++) {
                if (!(eje[k].sw & SW_LLEGO)) armado[k] = 1;
                if (armado[k] && (eje[k].sw & SW_LLEGO) && t_llego[k] < 0) t_llego[k] = g_ciclo - t_pulso;
            }
            if (t_llego[0] >= 0 && t_llego[1] >= 0) {
                LOG("punto %5d mrev: acuse %ld/%ld ciclos, llegada %ld/%ld ciclos, diferencia %ld ciclos\n",
                    PUNTOS[i], t_acuse[0], t_acuse[1], t_llego[0], t_llego[1], labs(t_llego[0] - t_llego[1]));
                i++; seq = 3;
            }
            break;
        case 6: {                                   /* frenar con rampa; sin torque, no se rehabilita */
            int terminaron = 0;
            for (int k = 0; k < N; k++) terminaron += frenar(&eje[k], &fr[k]);
            if (terminaron < N) break;
            for (int k = 0; k < N; k++) {
                if (eje[k].sw) LOG("eje %d: sin torque, pos %d\n", k + 1, eje[k].pos_real);
                else           LOG("eje %d: sin datos, puede seguir moviéndose\n", k + 1);
            }
            LOG("falta la orden de una persona\n");
            seq = 8;
            break;
        }
        }
        for (int k = 0; k < N; k++) drive_ciclo(&eje[k]);   /* sale la trama */
    }
    return seq == 7 ? 0 : 1;
}

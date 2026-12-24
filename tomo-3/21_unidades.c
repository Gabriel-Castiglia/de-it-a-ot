/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 21_unidades.c - Unidades de usuario de un servo CiA 402: cuántas hay por vuelta y qué pasa
 * si se confunden con cuentas de encoder. Capítulo 6, sección 6.4.
 *   gcc -std=c11 -Wall -Wextra -O2 21_unidades.c -o 21_unidades
 *   ./21_unidades                       los valores de un servo de un banco (sección 6.4)
 *   ./21_unidades ENC MOT EJE AV EJE2 VMAX_RPM
 *        ENC = 0x608F:01 / 0x608F:02 (por vuelta)   MOT/EJE  = 0x6091:01 / 0x6091:02
 *        AV/EJE2 = 0x6092:01 / 0x6092:02            VMAX_RPM = 0x6080 (rpm)
 */
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    /* Leídos por SDO de un servo real: encoder de 2^27, engranaje 36000:1, avance 2^27. */
    double enc = 134217728, mot = 36000, eje = 1, avance = 134217728, eje2 = 1, vmax_rpm = 7150;
    if (argc == 7) {
        enc = atof(argv[1]); mot = atof(argv[2]); eje = atof(argv[3]);
        avance = atof(argv[4]); eje2 = atof(argv[5]); vmax_rpm = atof(argv[6]);
    }
    /* Relación de engranaje = vueltas del motor / vueltas del eje de salida (0x6091).
     * Constante de avance  = unidades de usuario / vuelta del eje de salida (0x6092).
     * => unidades por vuelta de MOTOR = avance / engranaje.                              */
    double engranaje = mot / eje;
    double unid_por_vuelta = (avance / eje2) / engranaje;
    printf("encoder 0x608F      : %.0f incrementos por vuelta\n", enc);
    printf("engranaje 0x6091    : %.0f:%.0f\n", mot, eje);
    printf("avance 0x6092       : %.0f por %.0f vuelta(s) del eje\n", avance, eje2);
    printf("=> unidades/vuelta  : %.2f   (una unidad = %.1f incrementos)\n",
           unid_por_vuelta, enc / unid_por_vuelta);

    /* Pedir 0,08 de vuelta con la escala correcta y con la equivocada (la del encoder). */
    double pedido_rev = 0.08;
    double ok = pedido_rev * unid_por_vuelta, mal = pedido_rev * enc;
    printf("\n0,08 vuelta con la escala correcta : %12.0f unidades\n", ok);
    printf("0,08 vuelta suponiendo el encoder  : %12.0f unidades = %.2f vueltas reales\n",
           mal, mal / unid_por_vuelta);

    /* El techo 0x6080: una velocidad de perfil por encima se recorta SIN aviso. */
    double techo = vmax_rpm / 60.0 * unid_por_vuelta;   /* rpm -> unidades/s */
    printf("\ntecho 0x6080 = %.0f rpm = %.0f unidades/s\n", vmax_rpm, techo);
    static const double pruebas_rev_s[] = { 0.4, 20, 2880, 1152, 288 };
    for (unsigned i = 0; i < sizeof pruebas_rev_s / sizeof pruebas_rev_s[0]; i++) {
        double pedido = pruebas_rev_s[i] * unid_por_vuelta;
        printf("  0x6081 = %10.0f unidades/s (%7.1f rpm) -> el drive usa %10.0f%s\n",
               pedido, pruebas_rev_s[i] * 60, pedido > techo ? techo : pedido,
               pedido > techo ? "   (recortada)" : "");
    }
    return 0;
}

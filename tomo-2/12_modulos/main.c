/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: main.c - usa el módulo sensor sin saber cómo está hecho por dentro */
#include <stdio.h>
#include "sensor.h"                  /* comillas: buscar primero en esta carpeta    */

int main(void)
{
    sensor_t *s = sensor_abrir(2);
    if (!s) { fprintf(stderr, "canal ocupado o inexistente\n"); return 1; }
    for (int i = 0; i < 3; i++) {
        int32_t v;
        if (sensor_leer(s, &v) == 0) printf("lectura %d: %d milésimas\n", i, (int)v);
    }
    /* s->ultimo = 0;  no compila: fuera de sensor.c la struct es incompleta      */
    printf("lecturas totales: %u\n", sensor_lecturas_totales);
    sensor_cerrar(s);
    return 0;
}

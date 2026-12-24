/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: sensor.c - la implementación: lo que no está en sensor.h es privado */
#include "sensor.h"
#include <stdlib.h>                  /* NULL                                        */

#define CANALES 4

struct sensor {                      /* la definición completa vive SOLO aquí       */
    uint8_t canal;
    int32_t ultimo;
};

unsigned sensor_lecturas_totales = 0;        /* DEFINICIÓN: reserva el lugar        */

static struct sensor tabla[CANALES];         /* static fuera de una función:        */
static int en_uso[CANALES];                  /* invisible para los otros .c         */

static int32_t convertir(uint16_t crudo)     /* static: ayudante privado            */
{
    return (int32_t)crudo * 10 - 500;        /* conversión de ejemplo a milésimas   */
}

sensor_t *sensor_abrir(uint8_t canal)
{
    if (canal >= CANALES || en_uso[canal]) return NULL;
    en_uso[canal] = 1;                       /* sin malloc: memoria fija (RTOS)     */
    tabla[canal].canal = canal;
    return &tabla[canal];
}

int sensor_leer(sensor_t *s, int32_t *mili)
{
    if (s == NULL || mili == NULL) return -1;
    static uint16_t simulado = 100;          /* static dentro: conserva el valor    */
    simulado += 7;                           /* entre llamadas                      */
    s->ultimo = convertir(simulado);
    *mili = s->ultimo;
    sensor_lecturas_totales++;
    return 0;
}

void sensor_cerrar(sensor_t *s)
{
    if (s) en_uso[s->canal] = 0;
}

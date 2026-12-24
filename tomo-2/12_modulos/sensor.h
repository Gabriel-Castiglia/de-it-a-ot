/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: sensor.h - lo único que el resto del programa ve del módulo sensor */
#ifndef SENSOR_H                     /* guarda de inclusión: si ya se incluyó,      */
#define SENSOR_H                     /* el preprocesador salta todo hasta #endif    */

#include <stdint.h>

typedef struct sensor sensor_t;      /* tipo opaco: se declara, NO se define aquí   */

sensor_t *sensor_abrir(uint8_t canal);              /* NULL si no existe o en uso   */
int       sensor_leer(sensor_t *s, int32_t *mili);  /* 0 = bien; -1 = error        */
void      sensor_cerrar(sensor_t *s);

extern unsigned sensor_lecturas_totales;            /* DECLARACIÓN: existe en       */
                                                    /* algún .c, una sola vez       */
#endif

/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 20_app_vieja.c - una aplicación "como siempre": hace su trabajo dentro
   de app_ciclo, en el hilo del MainDevice. Copia las entradas a las salidas (espejo).
   gcc -shared -fPIC 20_app_vieja.c -o libapp_vieja.so                            */
#include <stdint.h>

struct imagen { volatile uint32_t entradas, salidas; };
extern struct imagen *md_imagen(void);   /* la exporta el MainDevice                */
static struct imagen *im;

int  app_init(void)  { im = md_imagen(); return 0; }
void app_ciclo(void) { im->salidas = im->entradas; }
void app_fin(void)   { }

/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 14_memoria.c - a qué sección va a parar cada cosa (verlo con size y el .map) */
#include <stdio.h>
#include <stdint.h>

/* const con valor: no cambia nunca -> .rodata (en un MCU, queda en la flash) */
const uint16_t tabla_curva[2048] = { 1, 2, 3 };      /* 4 KiB; el resto, en cero    */

/* global con valor inicial distinto de cero -> .data: vive en RAM, pero su valor
   inicial tiene que estar guardado en la flash para copiarlo al arrancar */
int32_t ganancias[256] = { 100, 200, 300 };          /* 1 KiB                       */

/* global sin valor inicial (o en cero) -> .bss: solo RAM; al arrancar se pone en 0
   y no ocupa nada en la flash */
uint8_t bufer_rx[8192];                              /* 8 KiB                       */

int main(void)
{
    static uint32_t llamadas;                        /* static: también va a .bss   */
    llamadas++;
    bufer_rx[0] = (uint8_t)tabla_curva[1];
    printf("%u %d %u\n", (unsigned)bufer_rx[0], (int)ganancias[2], (unsigned)llamadas);
    return 0;
}

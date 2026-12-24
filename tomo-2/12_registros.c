/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 12_registros.c - mapear los registros de un periférico con una struct.
   En un microcontrolador la base sería una dirección fija del manual (por ejemplo
   0x40001000); aquí se simula con un arreglo para poder correrlo en una PC. */
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

/* El mapa del manual de un UART imaginario: cuatro registros de 32 bits seguidos. */
typedef struct {
    volatile uint32_t DATO;          /* 0x00: escribir = transmitir un byte         */
    volatile uint32_t ESTADO;        /* 0x04: bits de estado, los cambia el aparato */
    volatile uint32_t CONTROL;       /* 0x08: habilitaciones                        */
    volatile uint32_t DIVISOR;       /* 0x0C: divisor del reloj -> velocidad        */
} uart_regs_t;

/* Que el mapa coincida con el manual, o que no compile. */
_Static_assert(offsetof(uart_regs_t, DIVISOR) == 0x0C, "DIVISOR va en 0x0C");

#define ESTADO_TX_LIBRE  (1u << 5)   /* bit 5: se puede escribir otro byte          */
#define CONTROL_HABILITA (1u << 0)   /* bit 0: periférico encendido                 */
#define CONTROL_TX       (1u << 1)   /* bit 1: transmisor encendido                 */

static uint32_t memoria_simulada[4];                 /* en el chip: no existe       */
#define UART0 ((uart_regs_t *)memoria_simulada)      /* en el chip: ((uart_regs_t *)0x40001000u) */

static void uart_iniciar(uint32_t reloj_hz, uint32_t baudios)
{
    UART0->DIVISOR = reloj_hz / (16u * baudios);      /* fórmula típica de un manual */
    UART0->CONTROL |= CONTROL_HABILITA | CONTROL_TX;  /* leer, poner bits, escribir  */
}

static void uart_enviar(uint8_t c)
{
    while ((UART0->ESTADO & ESTADO_TX_LIBRE) == 0)    /* volatile: se relee siempre  */
        ;
    UART0->DATO = c;
}

int main(void)
{
    memoria_simulada[1] = ESTADO_TX_LIBRE;            /* simular "transmisor libre"  */
    uart_iniciar(48000000u, 115200u);
    uart_enviar('A');
    printf("DIVISOR=%u CONTROL=0x%x DATO=0x%02x\n", (unsigned)UART0->DIVISOR,
           (unsigned)UART0->CONTROL, (unsigned)UART0->DATO);
    return 0;
}

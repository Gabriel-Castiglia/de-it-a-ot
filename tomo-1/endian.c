/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: endian.c - leer y escribir valores de 16 y 32 bits sin depender de la CPU */
#include <stdint.h>   /* uint8_t, uint16_t, uint32_t: enteros de tamaño fijo          */
#include <stdio.h>    /* printf: imprimir en pantalla                                  */

/* Cada función recibe 'p', un puntero (la dirección en memoria) al PRIMER byte del
   campo dentro de un búfer. 'const' promete que la función no modifica esos bytes. */

/* Little-endian de 16 bits: p[0] es el byte bajo, p[1] el alto. */
static uint16_t get_le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));    /* el alto se corre 8 lugares y se suma */
}

/* Little-endian de 32 bits: cuatro bytes, del menor peso al mayor. */
static uint32_t get_le32(const uint8_t *p)
{
    return (uint32_t)p[0]                     /* bits 0..7                          */
         | ((uint32_t)p[1] << 8)              /* bits 8..15                         */
         | ((uint32_t)p[2] << 16)             /* bits 16..23                        */
         | ((uint32_t)p[3] << 24);            /* bits 24..31: se pasa a uint32_t ANTES
                                                 de correrlo; si no, p[3] se vuelve
                                                 int con signo, y llevar un 1 al bit 31
                                                 es comportamiento indefinido        */
}

/* Escribir 'v' en little-endian: primero el byte bajo, después el alto. */
static void put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;                        /* quedarse con los 8 bits de abajo    */
    p[1] = (uint8_t)(v >> 8);                 /* bajar los 8 de arriba y guardarlos  */
}

/* Big-endian de 16 bits: al revés, p[0] es el byte alto. */
static uint16_t get_be16(const uint8_t *p)
{
    return (uint16_t)((p[0] << 8) | p[1]);
}

static void put_be16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);                 /* primero el byte alto                */
    p[1] = (uint8_t)v;                        /* después el bajo                     */
}

int main(void)
{
    /* Cuatro bytes tal como llegarían de la red, en este orden. */
    uint8_t buf[4] = { 0x78, 0x56, 0x34, 0x12 };

    /* %08X imprime en hexadecimal con 8 dígitos, rellenando con ceros a la izquierda. */
    printf("le32 = 0x%08X\n", (unsigned)get_le32(buf));   /* 0x12345678 */
    printf("le16 = 0x%04X\n", (unsigned)get_le16(buf));   /* 0x5678     */
    printf("be16 = 0x%04X\n", (unsigned)get_be16(buf));   /* 0x7856     */

    uint8_t out[2];                                       /* búfer de 2 bytes para escribir */
    put_be16(out, 0x88A4);                                /* como va en el cable            */
    printf("en big-endian:    %02X %02X\n", out[0], out[1]);
    put_le16(out, 0x88A4);                                /* el mismo número, al revés      */
    printf("en little-endian: %02X %02X\n", out[0], out[1]);

    /* ¿En qué orden guarda los números ESTA máquina? Se guarda un 1 en 16 bits y se
       mira el primer byte de la variable: si es 1, el byte bajo está primero.
       Mirar los bytes con un puntero a uint8_t sí está permitido: es la excepción
       a la regla de C sobre punteros de otro tipo (sección 1.5). */
    uint16_t x = 1;
    printf("esta CPU es %s-endian\n", *(uint8_t *)&x ? "little" : "big");
    return 0;
}

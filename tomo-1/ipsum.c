/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: ipsum.c - la suma de verificación del encabezado IPv4 del capítulo 2 */
#include <stdio.h>    /* printf                     */
#include <stdint.h>   /* uint8_t, uint16_t, uint32_t */
#include <stddef.h>   /* size_t                     */

/* Suma en complemento a uno de palabras de 16 bits en big-endian (RFC 1071).
   'p' apunta al primer byte del encabezado y 'n' es su largo en bytes: 20 en IPv4
   sin opciones. Los dos se los pasa main(). */
static uint16_t suma_internet(const uint8_t *p, size_t n)
{
    uint32_t s = 0;                            /* 32 bits para que entren los acarreos */
    for (size_t i = 0; i + 1 < n; i += 2)      /* de dos en dos bytes                  */
        s += (uint32_t)((p[i] << 8) | p[i + 1]); /* cada palabra, leída en big-endian  */
    if (n & 1)                                 /* si el largo fuera impar...           */
        s += (uint32_t)(p[n - 1] << 8);        /* ...el último byte va como byte alto  */
    while (s >> 16)                            /* mientras haya algo arriba del bit 15 */
        s = (s & 0xFFFF) + (s >> 16);          /* se suma el acarreo abajo             */
    return (uint16_t)~s;                       /* y se invierten todos los bits        */
}

int main(void)
{
    uint8_t h[20] = {                          /* el encabezado IPv4 del capítulo 2    */
        0x45, 0x00, 0x00, 0x34, 0x1c, 0x46, 0x40, 0x00,
        0x40, 0x06, 0x00, 0x00,                /* offset 10-11: la suma, en 0 para calcular */
        0xc0, 0x00, 0x02, 0x01,                /* origen  192.0.2.1                    */
        0xc0, 0x00, 0x02, 0x0a };              /* destino 192.0.2.10                   */

    uint16_t sum = suma_internet(h, sizeof h); /* sizeof h = 20: el tamaño del arreglo */
    printf("suma calculada = 0x%04X\n", sum);  /* esperado: 0x9A72                      */

    h[10] = (uint8_t)(sum >> 8);               /* se guarda en big-endian              */
    h[11] = (uint8_t)sum;
    printf("verificación   = 0x%04X (0 = encabezado sano)\n", suma_internet(h, sizeof h));
    return 0;
}

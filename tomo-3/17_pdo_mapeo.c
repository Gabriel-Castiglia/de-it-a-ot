/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 17_pdo_mapeo.c - leer una lista de mapeo de PDO como la lee un MainDevice.
   1) Decodifica el campo Data de los SDO de un ENI ("10004160" -> 0x6041:00, 16 bits).
   2) Calcula en qué byte de la imagen de proceso cae cada objeto.
   3) Comprueba que la struct de la aplicación tiene el mismo tamaño que el mapeo.
   Compilar: gcc -std=c11 -Wall -Wextra -O2 17_pdo_mapeo.c -o 17_pdo_mapeo */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

/* Una entrada de mapeo es un UNSIGNED32: índice (16 bits) | subíndice (8) | largo en bits (8). */
static uint16_t indice(uint32_t e)   { return (uint16_t)(e >> 16); }
static uint8_t  subindice(uint32_t e) { return (uint8_t)(e >> 8); }
static uint8_t  bits(uint32_t e)      { return (uint8_t)e; }

/* El Data del ENI viene como texto hexadecimal en el orden del cable: el byte bajo primero. */
static uint32_t desde_eni(const char *hex)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        char par[3] = { hex[2 * i], hex[2 * i + 1], 0 };   /* dos caracteres = un byte */
        v |= (uint32_t)strtoul(par, NULL, 16) << (8 * i);  /* byte i va a la posición i */
    }
    return v;
}

/* La struct que una aplicación usaría para las entradas (TxPDO 0x1A00).
   pack(1): sin relleno entre campos; si no, el compilador alinea y todo queda corrido. */
#pragma pack(push, 1)
struct entradas {
    uint16_t error;          /* 0x603F */
    uint16_t statusword;     /* 0x6041 */
    int8_t   modo_display;   /* 0x6061 */
    int32_t  posicion_real;  /* 0x6064 */
};
#pragma pack(pop)

/* La misma struct sin pack, para ver qué hace el compilador. */
struct entradas_sin_pack {
    uint16_t error;
    uint16_t statusword;
    int8_t   modo_display;
    int32_t  posicion_real;
};

int main(void)
{
    /* Los Data de los SDO 0x1A00:01..04 tal como aparecen en un ENI. */
    const char *data_eni[] = { "10003F60", "10004160", "08006160", "20006460" };
    const char *nombre[]   = { "código de error", "statusword", "modo en uso", "posición real" };
    unsigned bit = 0;                          /* posición acumulada dentro del bloque */

    printf("entrada  Data(ENI)  valor       objeto     bits  byte\n");
    for (int i = 0; i < 4; i++) {
        uint32_t e = desde_eni(data_eni[i]);
        printf("1A00:%02d  %s   0x%08X  0x%04X:%02X  %3u   %2u   %s\n",
               i + 1, data_eni[i], (unsigned)e, indice(e), subindice(e), bits(e),
               bit / 8, nombre[i]);
        bit += bits(e);                        /* el siguiente empieza donde terminó este */
    }
    printf("total: %u bits = %u bytes\n", bit, bit / 8);
    printf("sizeof(struct entradas) con pack(1) = %zu\n", sizeof(struct entradas));
    printf("sizeof(struct entradas) sin pack    = %zu\n", sizeof(struct entradas_sin_pack));
    return (sizeof(struct entradas) * 8 == bit) ? 0 : 1;   /* 0 = coinciden */
}

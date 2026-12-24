/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 22_leer_blob.c - El cargador del lado del firmware: recorre el bloque del ENI EN SU LUGAR,
 * sin asignar memoria, y verifica lo que el MainDevice va a necesitar. Capítulo 7, sección 7.4.
 *   gcc -std=c11 -Wall -Wextra -O2 22_leer_blob.c -o 22_leer_blob
 *   ./22_leer_blob eni.bin
 * En el microcontrolador el bloque no se lee de un archivo: es el arreglo constante del .h que
 * genera 22_eni_a_blob.py, enlazado en la flash. Aquí se lee de un archivo para probarlo en una PC.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint32_t crc32(const uint8_t *p, size_t n)       /* el mismo CRC que zlib.crc32 */
{
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}
/* Lectura little-endian byte a byte: el bloque no tiene por qué estar alineado, y un acceso
 * de 32 bits a una dirección no alineada puede fallar en un microcontrolador (sección 7.3 del tomo 2). */
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
                                                (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static const char *TR[] = { "?", "IP", "PS", "SO", "SP", "OP", "PI", "SI", "OI", "IB", "BI", "OS" };

int main(int argc, char **argv)
{
    static uint8_t blob[64 * 1024];                    /* en el firmware: el arreglo en flash */
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) { fprintf(stderr, "uso: %s <bloque.bin>\n", argv[0]); return 2; }
    size_t n = fread(blob, 1, sizeof blob, f);
    fclose(f);

    if (n < 32 || memcmp(blob, "ENIP", 4) != 0) { puts("no es un bloque ENIP"); return 1; }
    uint16_t banderas = le16(blob + 6), nsub = le16(blob + 8), ncmd = le16(blob + 10);
    uint32_t ciclo_us = le32(blob + 12), dc_ns = le32(blob + 16), largo = le32(blob + 20);
    if (32 + largo != n) {
        printf("largo: la cabecera dice %u, el archivo trae %zu\n", largo, n - 32);
        return 1;
    }
    if (crc32(blob + 32, largo) != le32(blob + 24)) { puts("CRC distinto: bloque dañado"); return 1; }
    printf("ENIP v%u: %u SubDevices, %u comandos, ciclo %u us, DC %s\n", le16(blob + 4), nsub, ncmd,
           ciclo_us, (banderas & 1) ? "activo" : "apagado");

    const uint8_t *p = blob + 32;                      /* un cursor, nada más: sin copias */
    unsigned total = 0;
    for (unsigned s = 0; s < nsub; s++) {
        unsigned cmds = le16(p + 14), regs = 0, sdos = 0;
        printf("  SubDevice %u: dirección %u, fabricante 0x%X, producto 0x%X, "
               "salidas %u bits, entradas %u bits\n",
               s, le16(p), le32(p + 2), le32(p + 6), le16(p + 10), le16(p + 12));
        p += 16;
        for (unsigned c = 0; c < cmds; c++) {
            unsigned tipo = p[0], tr = p[1], dir = le16(p + 2), ln = le16(p + 6);
            if (tipo == 0) regs++; else sdos++;
            if (tipo == 1 && dir == 0x6060)            /* un ejemplo de lo que se puede vigilar */
                printf("    %s: SDO 0x6060 <- %u (modo fijado por el ENI)\n", TR[tr < 12 ? tr : 0], p[8]);
            p += 8 + ln;
        }
        printf("    %u comandos a registros y %u SDO\n", regs, sdos);
        total += cmds;
    }
    if (total != ncmd || p != blob + n) { puts("la cuenta de comandos no cierra"); return 1; }
    /* El período de SYNC0 tiene que coincidir con el ciclo (sección 7.5, defecto 11). */
    if ((banderas & 1) && dc_ns != ciclo_us * 1000u)
        printf("AVISO: SYNC0 cada %u ns y ciclo de %u us:\n"
               "       los SubDevices pueden rechazar Safe-Op -> Op "
               "(en el caso del capítulo, código AL 0x001A)\n",
               dc_ns, ciclo_us);
    return 0;
}

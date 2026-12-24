/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 30_modbus_rtu.c
 * Modbus RTU sin puerto serie: arma una trama (dirección + PDU + CRC), verifica el CRC de
 * una trama recibida y calcula los silencios de 1,5 y 3,5 caracteres para cada velocidad.
 * También arma la misma trama en Modbus ASCII (':' + hexa en texto + LRC + CR LF).
 *
 * Uso:   ./30_modbus_rtu armar <dirección> <bytes del PDU en hexa...>
 *        ./30_modbus_rtu verificar <bytes de la trama completa en hexa...>
 *        ./30_modbus_rtu ascii <dirección> <bytes del PDU en hexa...>
 *        ./30_modbus_rtu tiempos
 * Compilar: gcc -std=c11 -Wall -Wextra -Wpedantic -O2 30_modbus_rtu.c -o 30_modbus_rtu
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* CRC-16 de Modbus: polinomio 0x8005 reflejado (0xA001), valor inicial 0xFFFF.
 * Se procesa bit a bit, del menos significativo al más significativo de cada byte. */
static uint16_t crc16_modbus(const uint8_t *p, size_t len)
{
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= p[i];                            /* el byte entra por la parte baja */
        for (int b = 0; b < 8; b++)
            crc = (crc & 1) ? (uint16_t)((crc >> 1) ^ 0xA001) : (uint16_t)(crc >> 1);
    }
    return crc;
}

/* LRC de Modbus ASCII: suma de los bytes (dirección y PDU, no los caracteres) sin el acarreo,
 * y después el complemento a dos. Sumando todos los bytes más el LRC da 0. */
static uint8_t lrc_modbus(const uint8_t *p, size_t len)
{
    uint8_t suma = 0;
    for (size_t i = 0; i < len; i++) suma = (uint8_t)(suma + p[i]);
    return (uint8_t)(-suma);
}

static size_t leer_hex(int argc, char **argv, int desde, uint8_t *buf, size_t max)
{
    size_t n = 0;
    for (int i = desde; i < argc && n < max; i++) buf[n++] = (uint8_t)strtoul(argv[i], NULL, 16);
    return n;
}

int main(int argc, char **argv)
{
    uint8_t t[256];                             /* 256 bytes: la trama RTU más larga */
    if (argc >= 4 && strcmp(argv[1], "armar") == 0) {
        t[0] = (uint8_t)strtoul(argv[2], NULL, 0);      /* dirección del servidor, 1..247 */
        size_t n = 1 + leer_hex(argc, argv, 3, t + 1, 253);   /* PDU: hasta 253 bytes */
        uint16_t crc = crc16_modbus(t, n);
        t[n++] = (uint8_t)(crc & 0xFF);         /* el CRC va con el byte BAJO primero, */
        t[n++] = (uint8_t)(crc >> 8);           /* al revés que los registros (big-endian) */
        for (size_t i = 0; i < n; i++) printf("%02X ", t[i]);
        printf("  (CRC = 0x%04X)\n", crc);
        return 0;
    }
    if (argc >= 4 && strcmp(argv[1], "ascii") == 0) {
        t[0] = (uint8_t)strtoul(argv[2], NULL, 0);
        size_t n = 1 + leer_hex(argc, argv, 3, t + 1, 253);
        uint8_t lrc = lrc_modbus(t, n);
        printf(":");                            /* el ':' abre la trama */
        for (size_t i = 0; i < n; i++) printf("%02X", t[i]);   /* cada byte, dos caracteres */
        printf("%02X\\r\\n   (LRC = 0x%02X; %zu caracteres en la línea)\n", lrc, lrc, 1 + 2 * (n + 1) + 2);
        return 0;
    }
    if (argc >= 5 && strcmp(argv[1], "verificar") == 0) {
        size_t n = leer_hex(argc, argv, 2, t, sizeof t);
        /* Propiedad útil: el CRC calculado sobre la trama ENTERA, CRC incluido, da 0 */
        uint16_t resto = crc16_modbus(t, n);
        printf("%s (CRC sobre toda la trama = 0x%04X)\n",
               resto == 0 ? "trama válida" : "CRC INCORRECTO", resto);
        return resto != 0;
    }
    if (argc == 2 && strcmp(argv[1], "tiempos") == 0) {
        /* Un carácter RTU son 11 bits: arranque, 8 de datos, paridad (o un segundo stop) y stop.
         * Por encima de 19200 bit/s la especificación fija 750 µs y 1750 µs. */
        static const long veloc[] = {9600, 19200, 38400, 57600, 115200};
        printf("bit/s   carácter(µs)  1,5 car.(µs)  3,5 car.(µs)\n");
        for (size_t i = 0; i < sizeof veloc / sizeof veloc[0]; i++) {
            double car = 11.0 * 1e6 / (double)veloc[i];
            double t15 = veloc[i] > 19200 ? 750.0 : 1.5 * car;
            double t35 = veloc[i] > 19200 ? 1750.0 : 3.5 * car;
            printf("%6ld  %10.1f  %12.1f  %12.1f\n", veloc[i], car, t15, t35);
        }
        return 0;
    }
    fprintf(stderr, "uso: armar <dir> <pdu...> | verificar <trama...> | ascii <dir> <pdu...> | tiempos\n");
    return 2;
}

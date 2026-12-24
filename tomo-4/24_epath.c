/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 24_epath.c - Arma y desarma mensajes CIP explícitos: servicio + EPATH + datos.
 *
 * Uso:  ./24_epath armar <servicio> <clase> <instancia> <atributo>
 *           (números en decimal o en hexa con 0x; atributo 0 = sin atributo)
 *       ./24_epath leer <byte> <byte> ...
 *           (los bytes en hexa, tal como aparecen en un log o en Wireshark;
 *            lee también el segmento simbólico 0x91 y las respuestas de Read_Tag)
 *
 * Compilar: gcc -std=c11 -Wall -Wextra -O2 24_epath.c -o 24_epath
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Tipos lógicos de segmento (bits 4-2 del byte de segmento, CIP Vol. 1, apéndice C) */
enum { L_CLASE = 0, L_INSTANCIA = 1, L_MIEMBRO = 2, L_PUNTO_CONEX = 3, L_ATRIBUTO = 4 };
static const char *nombre_logico[8] = { "Clase", "Instancia", "Miembro", "Punto de conexión",
                                        "Atributo", "Especial", "ID de servicio", "Lógico extendido" };

static const char *nombre_servicio(uint8_t s)
{
    switch (s) {                                  /* los servicios comunes más vistos */
    case 0x01: return "Get_Attributes_All";
    case 0x02: return "Set_Attributes_All";
    case 0x03: return "Get_Attribute_List";
    case 0x05: return "Reset";
    case 0x0A: return "Multiple_Service_Packet";
    case 0x0E: return "Get_Attribute_Single";
    case 0x10: return "Set_Attribute_Single";
    case 0x4C: return "Read_Tag";
    case 0x4D: return "Write_Tag";
    case 0x4E: return "Forward_Close";
    case 0x52: return "Unconnected_Send";
    case 0x54: return "Forward_Open";
    case 0x5B: return "Large_Forward_Open";
    default:   return (s >= 0x4B && s <= 0x63) ? "(específico del objeto)" : "(otro)";
    }
}

static const char *nombre_estado(uint8_t e)
{
    switch (e) {                                  /* códigos de estado generales */
    case 0x00: return "Success";
    case 0x01: return "Connection failure (mirar el estado extendido)";
    case 0x04: return "Path segment error (el path no se entiende)";
    case 0x05: return "Path destination unknown (no existe la clase o la instancia)";
    case 0x06: return "Partial transfer (llegó una parte: pedir el resto)";
    case 0x08: return "Service not supported";
    case 0x09: return "Invalid attribute value";
    case 0x0C: return "Object state conflict";
    case 0x0E: return "Attribute not settable";
    case 0x10: return "Device state conflict";
    case 0x13: return "Not enough data";
    case 0x14: return "Attribute not supported (la clase existe, el atributo no)";
    case 0x15: return "Too much data";
    case 0x16: return "Object does not exist";
    case 0x1E: return "Embedded service error";
    case 0x20: return "Invalid parameter";
    default:   return "(ver la tabla de la especificación)";
    }
}

/* Escribe un segmento lógico "padded" y devuelve cuántos bytes ocupó.
 * Valores hasta 0xFF: 1 byte. Hasta 0xFFFF: un byte de relleno 00 y 2 bytes little-endian. */
static size_t segmento_logico(uint8_t *p, int tipo, uint32_t valor)
{
    uint8_t base = (uint8_t)(0x20 | (tipo << 2));  /* 001 = segmento lógico, tipo en bits 4-2 */
    if (valor <= 0xFF) {
        p[0] = base;                               /* formato 00: valor de 8 bits */
        p[1] = (uint8_t)valor;
        return 2;
    }
    p[0] = base | 0x01;                            /* formato 01: valor de 16 bits */
    p[1] = 0x00;                                   /* el byte de relleno (pad) */
    p[2] = (uint8_t)(valor & 0xFF);                /* little-endian: primero el byte bajo */
    p[3] = (uint8_t)(valor >> 8);
    return 4;
}

static int armar(uint8_t serv, uint32_t clase, uint32_t inst, uint32_t attr)
{
    uint8_t m[32];
    size_t n = 2;                                  /* m[0] servicio, m[1] tamaño del path */
    n += segmento_logico(m + n, L_CLASE, clase);
    n += segmento_logico(m + n, L_INSTANCIA, inst);
    if (attr != 0)
        n += segmento_logico(m + n, L_ATRIBUTO, attr);
    m[0] = serv;
    m[1] = (uint8_t)((n - 2) / 2);                 /* el tamaño va en PALABRAS de 16 bits */
    printf("%s, clase 0x%02X, instancia %u, atributo %u:\n  ", nombre_servicio(serv),
           (unsigned)clase, (unsigned)inst, (unsigned)attr);
    for (size_t i = 0; i < n; i++)
        printf("%02X ", m[i]);
    printf("\n");
    return 0;
}

/* Recorre un EPATH de 'largo' bytes; devuelve 0 si lo entendió entero. */
static int leer_path(const uint8_t *p, size_t largo)
{
    size_t i = 0;
    while (i < largo) {
        uint8_t s = p[i];
        int tipo_seg = s >> 5;                     /* bits 7-5 */
        if (tipo_seg == 0) {                       /* segmento de puerto: ruteo a otra red */
            if (i + 1 >= largo) { printf("    !! segmento de puerto cortado\n"); return -1; }
            if (s >= 0x0F) { printf("    !! %02X: puerto o enlace extendido, no soportado\n", s); return -1; }
            printf("    %02X %02X       Puerto %u, dirección de enlace %u\n", s, p[i + 1], s & 0x0F, p[i + 1]);
            i += 2;
            continue;
        }
        if (s == 0x91) {                           /* segmento de datos (100), símbolo ANSI extendido */
            if (i + 1 >= largo) { printf("    !! segmento simbólico cortado\n"); return -1; }
            size_t n = p[i + 1], pad = n & 1;      /* largo impar: un 00 de relleno al final */
            if (i + 2 + n + pad > largo) { printf("    !! el símbolo no entra en el path\n"); return -1; }
            printf("    %02X %02X       Símbolo de %zu bytes: \"%.*s\"%s\n", s, p[i + 1], n, (int)n,
                   (const char *)p + i + 2, pad ? " + 00 de relleno" : "");
            i += 2 + n + pad;
            continue;
        }
        if (tipo_seg != 1) {
            printf("    %02X          segmento de tipo %d: este programa solo lee lógicos y de puerto\n",
                   s, tipo_seg);
            return -1;
        }
        int tipo = (s >> 2) & 0x07;                /* bits 4-2 */
        int formato = tipo == 5 ? 3 : s & 0x03;    /* bits 1-0; el tipo 5 (llave electrónica) no se lee */
        uint32_t v;
        if (formato == 0 && i + 1 < largo) {
            v = p[i + 1];
            printf("    %02X %02X       %s = 0x%02X (%u)\n", s, p[i + 1], nombre_logico[tipo],
                   (unsigned)v, (unsigned)v);
            i += 2;
        } else if (formato == 1 && i + 3 < largo) {
            if (p[i + 1] != 0x00)
                printf("    !! se esperaba el byte de relleno 00 y hay %02X: ¿falta el pad?\n", p[i + 1]);
            v = (uint32_t)p[i + 2] | ((uint32_t)p[i + 3] << 8);   /* little-endian */
            printf("    %02X %02X %02X %02X %s = 0x%04X (%u), 16 bits\n", s, p[i + 1], p[i + 2],
                   p[i + 3], nombre_logico[tipo], (unsigned)v, (unsigned)v);
            i += 4;
        } else {
            printf("    !! segmento %02X incompleto o con formato no soportado\n", s);
            return -1;
        }
    }
    return 0;
}

/* Datos de una respuesta a Read_Tag: el tipo de dato (UINT) y después el valor, en little-endian. */
static void leer_valor(const uint8_t *d, size_t n)
{
    static const struct { uint8_t cod; const char *nom; size_t tam; } tipos[] = {
        { 0xC1, "BOOL", 1 }, { 0xC2, "SINT", 1 }, { 0xC3, "INT", 2 }, { 0xC4, "DINT", 4 },
        { 0xC6, "USINT", 1 }, { 0xC7, "UINT", 2 }, { 0xC8, "UDINT", 4 }, { 0xCA, "REAL", 4 } };
    if (d[1] != 0x00) {                            /* A0 02 = estructura, con un identificador después */
        printf("    %02X %02X       tipo: estructura u otro (no lo desarma)\n", d[0], d[1]);
        return;
    }
    for (size_t k = 0; k < sizeof tipos / sizeof tipos[0]; k++) {
        if (tipos[k].cod != d[0])
            continue;
        printf("    %02X %02X       tipo de dato %s (%zu bytes)\n", d[0], d[1], tipos[k].nom, tipos[k].tam);
        if (n < 2 + tipos[k].tam || d[0] == 0xCA)
            return;                                /* REAL: este programa no lo convierte */
        uint32_t v = 0;
        for (size_t b = 0; b < tipos[k].tam; b++)
            v |= (uint32_t)d[2 + b] << (8 * b);    /* little-endian: el primer byte es el bajo */
        printf("    valor: 0x%0*X = %u\n", (int)(2 * tipos[k].tam), (unsigned)v, (unsigned)v);
        return;
    }
    printf("    %02X %02X       tipo de dato 0x%02X: ver la tabla de la sección 1.8\n", d[0], d[1], d[0]);
}

static int leer(const uint8_t *m, size_t n)
{
    if (n < 2) { printf("muy corto\n"); return 1; }
    if (m[0] & 0x80) {                             /* bit 7 en 1: es una RESPUESTA */
        if (n < 4) { printf("respuesta cortada\n"); return 1; }
        uint8_t serv = m[0] & 0x7F;
        printf("Respuesta a 0x%02X %s\n", serv, nombre_servicio(serv));
        printf("  estado general 0x%02X: %s\n", m[2], nombre_estado(m[2]));
        size_t extra = (size_t)m[3] * 2;           /* estado adicional, en palabras */
        if (extra && 4 + extra <= n) {
            printf("  estado adicional:");
            for (size_t i = 0; i < extra; i += 2)
                printf(" 0x%04X", (unsigned)(m[4 + i] | (m[5 + i] << 8)));
            printf("\n");
        }
        if (n > 4 + extra)
            printf("  datos: %zu bytes (encabezado de respuesta: %zu bytes)\n", n - 4 - extra, 4 + extra);
        if (serv == 0x4C && n >= 6 + extra)
            leer_valor(m + 4 + extra, n - 4 - extra);
        return 0;
    }
    size_t largo = (size_t)m[1] * 2;               /* path size: PALABRAS, no bytes */
    printf("Pedido 0x%02X %s, path de %u palabras = %zu bytes\n", m[0], nombre_servicio(m[0]),
           m[1], largo);
    if (2 + largo > n) {
        printf("  !! el path dice %zu bytes y solo hay %zu\n", largo, n - 2);
        return 1;
    }
    if (leer_path(m + 2, largo) != 0)
        return 1;
    if (n > 2 + largo)
        printf("  datos del pedido: %zu B\n", n - 2 - largo);   /* «B»: sin «1 bytes» */
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 6 && strcmp(argv[1], "armar") == 0) {
        unsigned long v[4];                        /* servicio, clase, instancia, atributo */
        for (int i = 0; i < 4; i++) v[i] = strtoul(argv[i + 2], NULL, 0);
        if (v[0] > 0x7F || v[1] > 0xFFFF || v[2] > 0xFFFF || v[3] > 0xFFFF) {
            fprintf(stderr, "servicio: hasta 0x7F; clase, instancia y atributo: hasta 0xFFFF\n"); return 2;
        }
        return armar((uint8_t)v[0], (uint32_t)v[1], (uint32_t)v[2], (uint32_t)v[3]);
    }
    if (argc >= 3 && strcmp(argv[1], "leer") == 0) {
        uint8_t m[256];
        size_t n = 0;
        for (int i = 2; i < argc && n < sizeof m; i++)
            m[n++] = (uint8_t)strtoul(argv[i], NULL, 16);   /* cada argumento: un byte en hexa */
        return leer(m, n);
    }
    fprintf(stderr, "uso: %s armar <serv> <clase> <inst> <attr> | leer <hex> <hex> ...\n", argv[0]);
    return 2;
}

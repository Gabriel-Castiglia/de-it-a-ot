/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 19_sii.c - lee el contenido de la EEPROM (SII) de un SubDevice:
   el área de configuración del ESC con su checksum, la identidad, los buzones
   y la lista de categorías. Sin argumentos arma una imagen de ejemplo; con un
   argumento lee un volcado binario de una EEPROM (por ejemplo, el que exporta
   un configurador). Solo lee: no habla con ningún equipo. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define TAM_MAX 8192                     /* 64 kbit: más que cualquier SII habitual */

static uint8_t sii[TAM_MAX];
static size_t  tam;                      /* bytes válidos en sii[]                  */

/* Las palabras de la SII son de 16 bits y little-endian (capítulo 2 del tomo 1). */
static uint16_t palabra(size_t w)  { return (uint16_t)(sii[2 * w] | sii[2 * w + 1] << 8); }
static uint32_t dpalabra(size_t w) { return palabra(w) | (uint32_t)palabra(w + 1) << 16; }
static void poner16(size_t w, uint16_t v) { sii[2 * w] = v & 0xFF; sii[2 * w + 1] = v >> 8; }
static void poner32(size_t w, uint32_t v) { poner16(w, v & 0xFFFF); poner16(w + 1, v >> 16); }

/* CRC-8 de la SII: polinomio x^8 + x^2 + x + 1 (0x07), valor inicial 0xFF,
   sobre los 14 primeros bytes (palabras 0 a 6). Se guarda en el byte bajo de
   la palabra 7. El ESC lo verifica al arrancar: si no coincide, no carga el
   área de configuración y la PDI no se habilita. */
static uint8_t crc_sii(const uint8_t *p, size_t n)
{
    uint8_t crc = 0xFF;
    for (size_t i = 0; i < n; i++) {
        crc ^= p[i];
        for (int b = 0; b < 8; b++)                      /* bit a bit, MSB primero */
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
    }
    return crc;
}

/* Arma una SII de ejemplo, con valores ficticios, como lo haría una herramienta
   a partir del ESI (sección 4.2). */
static void armar_ejemplo(void)
{
    memset(sii, 0, sizeof sii);
    poner16(0x0000, 0x0C05);             /* PDI control (0x0140): tipo de PDI       */
    poner16(0x0001, 0x0E00);             /* PDI configuration (0x0150)              */
    poner16(0x0002, 100);                /* largo del pulso SYNC: 100 × 10 ns = 1 µs */
    poner16(0x0003, 0x0000);             /* PDI configuration extendida (0x0152)    */
    poner16(0x0004, 0x0000);             /* alias de estación (va a 0x0012)         */
    sii[14] = crc_sii(sii, 14);          /* palabra 7: checksum                     */
    poner32(0x0008, 0x00000000);         /* Vendor ID (de ejemplo: cero)            */
    poner32(0x000A, 0x00010001);         /* Product Code                            */
    poner32(0x000C, 0x00000002);         /* Revision Number                         */
    poner32(0x000E, 0x00000000);         /* Serial Number (0 = no se usa)           */
    poner16(0x0014, 0x1000); poner16(0x0015, 0x0080);   /* buzón Bootstrap de salida  */
    poner16(0x0016, 0x1080); poner16(0x0017, 0x0080);   /* buzón Bootstrap de entrada */
    poner16(0x0018, 0x1000); poner16(0x0019, 0x0080);   /* buzón estándar de salida   */
    poner16(0x001A, 0x1080); poner16(0x001B, 0x0080);   /* buzón estándar de entrada  */
    poner16(0x001C, 0x000C);             /* protocolos: CoE (0x04) + FoE (0x08)     */
    poner16(0x003E, 0x000F);             /* tamaño: (16 kbit / 1 kbit) - 1          */
    poner16(0x003F, 0x0001);             /* versión del formato                     */

    size_t w = 0x0040;                   /* desde aquí, las categorías              */
    /* Categoría 10, Strings: cantidad y luego cada texto con su largo adelante. */
    const char *txt[] = { "Ejemplo E/S", "IO-8" };
    uint8_t buf[64]; size_t n = 0;
    buf[n++] = 2;
    for (int i = 0; i < 2; i++) {
        size_t l = strlen(txt[i]);
        buf[n++] = (uint8_t)l; memcpy(buf + n, txt[i], l); n += l;
    }
    if (n % 2) buf[n++] = 0;             /* las categorías ocupan palabras enteras  */
    poner16(w, 10); poner16(w + 1, (uint16_t)(n / 2)); memcpy(&sii[2 * (w + 2)], buf, n); w += 2 + n / 2;
    /* Categoría 41, SyncM: 8 bytes por SyncManager (inicio, largo, control, -, habilitación, tipo). */
    static const uint8_t sm[4][8] = {
        { 0x00, 0x10, 0x80, 0x00, 0x26, 0x00, 0x01, 1 },   /* SM0 0x1000, 128 B, buzón salida  */
        { 0x80, 0x10, 0x80, 0x00, 0x22, 0x00, 0x01, 2 },   /* SM1 0x1080, 128 B, buzón entrada */
        { 0x00, 0x11, 0x01, 0x00, 0x64, 0x00, 0x01, 3 },   /* SM2 0x1100,   1 B, salidas       */
        { 0x00, 0x14, 0x01, 0x00, 0x20, 0x00, 0x01, 4 } }; /* SM3 0x1400,   1 B, entradas      */
    poner16(w, 41); poner16(w + 1, 16); memcpy(&sii[2 * (w + 2)], sm, sizeof sm); w += 2 + 16;
    poner16(w, 0xFFFF);                  /* fin de la lista de categorías           */
    tam = 2 * (w + 1);
}

static const char *nombre_cat(uint16_t t)
{
    switch (t) {
    case 10: return "Strings";  case 20: return "DataTypes"; case 30: return "General";
    case 40: return "FMMU";     case 41: return "SyncM";     case 50: return "TxPDO";
    case 51: return "RxPDO";    case 60: return "DC";        default: return "otra";
    }
}

static int analizar(void)
{
    if (tam < 0x40 * 2 + 4) {               /* encabezado de 64 palabras + una categoría */
        printf("volcado demasiado corto (%zu bytes)\n", tam);
        return 1;
    }
    uint8_t calc = crc_sii(sii, 14), guardado = sii[14];
    printf("checksum   guardado 0x%02X, calculado 0x%02X  %s\n", guardado, calc,
           calc == guardado ? "OK" : "<-- NO COINCIDE: el ESC no carga la configuración");
    printf("alias      %u\n", palabra(0x0004));
    printf("vendor     0x%08X   product 0x%08X   revision 0x%08X\n",
           dpalabra(0x0008), dpalabra(0x000A), dpalabra(0x000C));
    printf("buzón std  salida 0x%04X (%u B)   entrada 0x%04X (%u B)   protocolos 0x%04X\n",
           palabra(0x0018), palabra(0x0019), palabra(0x001A), palabra(0x001B), palabra(0x001C));
    printf("tamaño     %u kbit\n", palabra(0x003E) + 1u);
    size_t w = 0x0040;
    while (2 * (w + 1) <= tam) {
        uint16_t tipo = palabra(w);
        if (tipo == 0xFFFF) { printf("categoría  fin (palabra 0x%04zX)\n", w); return calc != guardado; }
        if (2 * (w + 2) > tam) break;                       /* falta la palabra de largo */
        uint16_t largo = palabra(w + 1);
        printf("categoría  %-3u %-9s %3u palabras\n", tipo, nombre_cat(tipo), largo);
        if (2 * (w + 2 + (size_t)largo) > tam) {            /* volcado dañado o cortado */
            printf("             el largo se sale del volcado\n");
            break;
        }
        const uint8_t *d = &sii[2 * (w + 2)];
        if (tipo == 10) {                                   /* textos: largo + bytes */
            size_t p = 1, fin = 2 * (size_t)largo;          /* sin salir de la categoría */
            for (int i = 0; p < fin && i < d[0] && p + 1 + d[p] <= fin; i++) {
                printf("             texto %d: \"%.*s\"\n", i + 1, d[p], (const char *)d + p + 1);
                p += 1 + d[p];
            }
        } else if (tipo == 41) {                            /* un renglón por SM     */
            for (int i = 0; i < largo / 4; i++, d += 8)
                printf("             SM%d inicio 0x%04X largo %4u control 0x%02X tipo %u\n",
                       i, d[0] | d[1] << 8, d[2] | d[3] << 8, d[4], d[7]);
        }
        w += 2 + largo;
    }
    printf("la lista de categorías no termina en 0xFFFF\n");
    return 1;
}

int main(int argc, char **argv)
{
    if (argc > 1) {                                         /* volcado de una EEPROM */
        FILE *f = fopen(argv[1], "rb");
        if (!f) { perror(argv[1]); return 2; }
        tam = fread(sii, 1, sizeof sii, f);
        fclose(f);
        return analizar();
    }
    armar_ejemplo();
    printf("== imagen de ejemplo (%zu bytes)\n", tam);
    analizar();
    sii[8] = 7;                          /* alias cambiado "a mano", sin recalcular  */
    printf("\n== el mismo contenido con el alias editado sin recalcular el checksum\n");
    return analizar() ? 0 : 1;           /* aquí se espera la falla: devuelve 0     */
}

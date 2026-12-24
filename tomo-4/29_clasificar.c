/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 29_clasificar.c
 * El reparto que hace el driver de un equipo de campo con varios protocolos (sección 6.4):
 * lee el EtherType (saltando la etiqueta VLAN si la hay) y decide si la trama la "consume"
 * la pila del protocolo industrial o sigue hacia la pila IP. Es un modelo didáctico,
 * no el código de un driver real.
 *
 * Uso:   ./29_clasificar <bytes en hexa de la trama, desde la MAC destino>
 *        ./29_clasificar demo          clasifica un juego de tramas de ejemplo
 * Compilar: gcc -std=c11 -Wall -Wextra -Wpedantic -O2 29_clasificar.c -o 29_clasificar
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum destino { CONSUMIDA, A_LA_PILA_IP, DESCARTADA };

struct resultado {
    uint16_t ethertype;             /* el EtherType "verdadero", después de la VLAN */
    int      con_vlan;              /* 1 si había etiqueta 802.1Q */
    unsigned pcp, vid;              /* prioridad (0..7) y VLAN ID (0..4095) */
    const char *protocolo;
    enum destino destino;
};

static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }

static struct resultado clasificar(const uint8_t *t, size_t len)
{
    struct resultado r = {0, 0, 0, 0, "trama demasiado corta", DESCARTADA};
    if (len < 14) return r;
    size_t pos = 12;                /* después de las dos MAC */
    uint16_t et = be16(t + pos);
    if (et == 0x8100) {             /* TPID: hay etiqueta VLAN de 4 bytes (capítulo 3 del tomo 1) */
        if (len < 18) return r;
        uint16_t tci = be16(t + 14);
        r.con_vlan = 1;
        r.pcp = tci >> 13;          /* los 3 bits altos: prioridad */
        r.vid = tci & 0x0FFF;       /* los 12 bajos: VLAN ID (0 = solo prioridad) */
        pos += 4;                   /* el EtherType verdadero está 4 bytes más adelante */
        et = be16(t + pos);
    }
    r.ethertype = et;
    switch (et) {                   /* los que este equipo "conoce" */
    case 0x890F: r.protocolo = "CC-Link IE TSN";     r.destino = CONSUMIDA;    break;
    case 0x88F7: r.protocolo = "PTP (capa 2)";       r.destino = CONSUMIDA;    break;
    case 0x0800: r.protocolo = "IPv4";               r.destino = A_LA_PILA_IP; break;
    case 0x0806: r.protocolo = "ARP";                r.destino = A_LA_PILA_IP; break;
    case 0x88CC: r.protocolo = "LLDP";               r.destino = CONSUMIDA;    break;
    default:     r.protocolo = "desconocido";        r.destino = DESCARTADA;   break;
    }
    return r;
}

static void mostrar(const char *nombre, const uint8_t *t, size_t len)
{
    static const char *txt[] = {"consumida por su pila", "a la pila IP", "descartada"};
    struct resultado r = clasificar(t, len);
    size_t chars = 0;               /* %-24s cuenta bytes; en UTF-8 una "ó" son 2 bytes */
    for (const char *c = nombre; *c; c++) if ((*c & 0xC0) != 0x80) chars++;
    printf("%s%*s EtherType 0x%04X  %-16s", nombre, (int)(chars < 24 ? 24 - chars : 0), "",
           r.ethertype, r.protocolo);
    if (r.con_vlan) printf(" VLAN %u PCP %u", r.vid, r.pcp);
    else            printf("              ");
    printf("  -> %s\n", txt[r.destino]);
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "demo") == 0) {
        /* Solo importan los primeros 18 bytes: MAC destino, MAC origen, VLAN, EtherType */
        static const uint8_t cclink_vlan[] = {0x00,0x00,0x5E,0x00,0x53,0x10, 0x02,0,0,0,0,0x01,
                                              0x81,0x00, 0xC0,0x00, 0x89,0x0F};   /* PCP 6, VLAN 0 */
        static const uint8_t cclink[]      = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF, 0x02,0,0,0,0,0x01,
                                              0x89,0x0F, 0,0,0,0};
        static const uint8_t ptp[]         = {0x01,0x80,0xC2,0x00,0x00,0x0E, 0x02,0,0,0,0,0x01,
                                              0x88,0xF7, 0,0,0,0};
        static const uint8_t ipv4_vlan[]   = {0x02,0,0,0,0,0x10, 0x02,0,0,0,0,0x01,
                                              0x81,0x00, 0x00,0x0A, 0x08,0x00};   /* PCP 0, VLAN 10 */
        static const uint8_t arp[]         = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF, 0x02,0,0,0,0,0x01,
                                              0x08,0x06, 0,0,0,0};
        static const uint8_t ecat[]        = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF, 0x02,0,0,0,0,0x01,
                                              0x88,0xA4, 0,0,0,0};
        mostrar("cíclica con VLAN",     cclink_vlan, sizeof cclink_vlan);
        mostrar("detección (broadcast)", cclink,     sizeof cclink);
        mostrar("PTP / gPTP",           ptp,         sizeof ptp);
        mostrar("IPv4 en VLAN 10",      ipv4_vlan,   sizeof ipv4_vlan);
        mostrar("ARP",                  arp,         sizeof arp);
        mostrar("EtherCAT",             ecat,        sizeof ecat);
        return 0;
    }
    if (argc < 15) { fprintf(stderr, "uso: %s demo | <al menos 14 bytes en hexa>\n", argv[0]); return 2; }
    uint8_t t[64]; size_t len = 0;
    for (int i = 1; i < argc && len < sizeof t; i++) t[len++] = (uint8_t)strtoul(argv[i], NULL, 16);
    mostrar("trama", t, len);
    return 0;
}

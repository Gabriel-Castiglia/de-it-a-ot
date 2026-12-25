/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 16_datagramas.c - una trama EtherCAT recorre tres SubDevices simulados.
   Arma una trama con dos datagramas (un BRD al registro de estado y un LRW sobre la
   imagen de proceso), la hace pasar "al vuelo" por tres SubDevices con sus FMMU y
   muestra cómo vuelve: los datos cambiados, el ADP del BRD, el working counter de
   cada datagrama y el bit U/L de la MAC de origen, que pone en 1 el primer SubDevice.
   No usa la red: es la cuenta que hace el hardware, escrita en C para poder seguirla.
   Compilar: gcc -std=c11 -Wall -Wextra -O2 16_datagramas.c -o 16_datagramas */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define CMD_BRD 7                 /* lectura a todos (broadcast read) */
#define CMD_LRW 12                /* lectura y escritura lógica (logical read/write) */
#define LOG_INICIO 0x00010000u    /* dónde empieza la imagen de proceso lógica */

/* Una FMMU: "los bytes lógicos [log, log+largo) son mi memoria física fis". */
struct fmmu { uint32_t log; uint16_t largo; uint16_t fis; int escribe; };
/* escribe = 1: el SubDevice toma esos bytes de la trama (salidas, SM2).
   escribe = 0: el SubDevice pone sus bytes en la trama (entradas, SM3). */

struct subdevice {
    const char *nombre;
    uint16_t estado_al;           /* registro 0x0130: 1 Init, 2 PreOp, 4 SafeOp, 8 Op */
    uint8_t mem[0x2000];          /* la memoria interna del ESC (registros + DPRAM) */
    struct fmmu f[2]; int nf;     /* sus FMMU configuradas */
};

/* Lee y escribe enteros little-endian dentro de la trama (capítulo 2 del tomo 1). */
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static void pon16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void pon32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> 8 * i); }

/* Agrega un datagrama al final; devuelve el nuevo largo usado. */
static size_t datagrama(uint8_t *t, size_t pos, uint8_t cmd, uint8_t idx,
                        uint32_t dir, uint16_t n, int hay_mas)
{
    t[pos] = cmd;                              /* comando */
    t[pos + 1] = idx;                          /* índice: el MainDevice empareja con él */
    pon32(t + pos + 2, dir);                   /* dirección (32 bits) */
    pon16(t + pos + 6, (uint16_t)(n | (hay_mas ? 0x8000 : 0)));  /* largo + bit M */
    pon16(t + pos + 8, 0);                     /* IRQ */
    memset(t + pos + 10, 0, n);                /* datos: el MainDevice manda ceros o salidas */
    pon16(t + pos + 10 + n, 0);                /* working counter, sale en 0 */
    return pos + 10 + n + 2;
}

/* Lo que hace el ESC de un SubDevice con cada datagrama, mientras la trama pasa.
   primero = 1: es el primero de la línea, el que marca la trama (bit U/L de la MAC). */
static void procesar(struct subdevice *s, uint8_t *t, size_t ini, size_t fin, int primero)
{
    size_t p = ini;
    if (primero) t[6] |= 0x02;              /* bit U/L del 1.er byte de la MAC de origen */
    while (p < fin) {
        uint8_t cmd = t[p];
        uint32_t dir = (uint32_t)(t[p + 2] | t[p + 3] << 8 | t[p + 4] << 16 | (uint32_t)t[p + 5] << 24);
        uint16_t n = le16(t + p + 6) & 0x07FF;  /* 11 bits de largo */
        int hay_mas = le16(t + p + 6) & 0x8000; /* bit M: viene otro datagrama */
        uint8_t *dat = t + p + 10;
        uint8_t *wkc = dat + n;
        if (cmd == CMD_BRD) {                   /* todos leen: OR de sus valores */
            uint16_t reg = (uint16_t)(dir >> 16);   /* en BRD la mitad alta es el registro */
            for (uint16_t i = 0; i < n; i++) dat[i] |= s->mem[reg + i];
            pon16(t + p + 2, (uint16_t)(le16(t + p + 2) + 1));      /* cada ESC suma 1 al ADP */
            pon16(wkc, (uint16_t)(le16(wkc) + 1));
        } else if (cmd == CMD_LRW) {            /* cada uno mira si alguna FMMU cae dentro  */
            int leyo = 0, escribio = 0;
            for (int k = 0; k < s->nf; k++) {
                struct fmmu *f = &s->f[k];
                for (uint16_t i = 0; i < f->largo; i++) {
                    uint32_t l = f->log + i;
                    if (l < dir || l >= dir + n) continue;      /* fuera de este datagrama */
                    if (f->escribe) { s->mem[f->fis + i] = dat[l - dir]; escribio = 1; }
                    else            { dat[l - dir] = s->mem[f->fis + i]; leyo = 1; }
                }
            }
            /* Regla del LRW: +1 si leyó, +2 si escribió, +3 si las dos cosas. */
            pon16(wkc, (uint16_t)(le16(wkc) + leyo + 2 * escribio));
        }
        p += 10 + n + 2;                        /* siguiente datagrama */
        if (!hay_mas) break;                    /* bit M en 0: era el último */
    }
}

static void volcar(const char *titulo, const uint8_t *t, size_t n)
{
    printf("%s (%zu bytes)\n", titulo, n);
    for (size_t i = 0; i < n; i++) printf("%02x%s", t[i], (i % 16 == 15 || i == n - 1) ? "\n" : " ");
}

static void informar(const uint8_t *t, size_t d1, size_t d2)
{
    printf("  BRD 0x0130: estado AL (OR de todos) = 0x%04x, WKC = %u\n",
           le16(t + d1 + 10), le16(t + d1 + 12));
    printf("  LRW 0x%08x: datos =", LOG_INICIO);
    for (int i = 0; i < 4; i++) printf(" %02x", t[d2 + 10 + i]);
    printf(", WKC = %u\n", le16(t + d2 + 14));
}

int main(void)
{
    /* Tres SubDevices: salidas (1 byte), entradas (1 byte) y un equipo con las dos (1+1). */
    static struct subdevice sd[3] = {
        { "salidas",  8, {0}, { {LOG_INICIO + 0, 1, 0x1000, 1} }, 1 },
        { "entradas", 8, {0}, { {LOG_INICIO + 1, 1, 0x1100, 0} }, 1 },
        { "mixto",    8, {0}, { {LOG_INICIO + 2, 1, 0x1000, 1}, {LOG_INICIO + 3, 1, 0x1100, 0} }, 2 },
    };
    for (int i = 0; i < 3; i++) pon16(sd[i].mem + 0x0130, sd[i].estado_al);
    sd[1].mem[0x1100] = 0x5A;                  /* lo que "lee del campo" el de entradas */
    sd[2].mem[0x1100] = 0x3C;                  /* y el mixto */

    for (int corrida = 0; corrida < 2; corrida++) {
        int cuantos = corrida == 0 ? 3 : 2;    /* segunda corrida: el tercero desconectado */
        uint8_t t[64] = {0};
        memset(t, 0xFF, 6);                    /* MAC destino: broadcast */
        /* MAC de origen del MainDevice: una del rango para documentación 00:00:5E:00:53:xx
           (RFC 9542), con el bit U/L en 0, para que se vea el cambio al volver. */
        uint8_t mac[6] = {0x00, 0x00, 0x5E, 0x00, 0x53, 0x01};
        memcpy(t + 6, mac, 6);
        t[12] = 0x88; t[13] = 0xA4;            /* EtherType EtherCAT, big-endian */
        size_t d1 = 16;
        size_t d2 = datagrama(t, d1, CMD_BRD, 0, 0x0130u << 16, 2, 1);
        size_t fin = datagrama(t, d2, CMD_LRW, 1, LOG_INICIO, 4, 0);
        t[d2 + 10] = 0xA1;                     /* salida para "salidas" */
        t[d2 + 12] = 0xB2;                     /* salida para "mixto" */
        pon16(t + 14, (uint16_t)((fin - 16) | 0x1000));   /* encabezado: largo + tipo 1 */

        printf("=== corrida %d: %d SubDevices en la línea ===\n", corrida + 1, cuantos);
        if (corrida == 0) volcar("sale del MainDevice", t, fin < 60 ? 60 : fin);
        for (int i = 0; i < cuantos; i++) procesar(&sd[i], t, d1, fin, i == 0);
        if (corrida == 0) volcar("vuelve al MainDevice", t, fin < 60 ? 60 : fin);
        printf("  MAC de origen: sale 00:00:5e:00:53:01, vuelve %02x:%02x:%02x:%02x:%02x:%02x\n",
               t[6], t[7], t[8], t[9], t[10], t[11]);
        informar(t, d1, d2);
        printf("  esperado: BRD = 3, LRW = 2 (salidas) + 1 (entradas) + 3 (mixto) = 6\n");
        printf("  memoria de salidas: \"salidas\" 0x%02x, \"mixto\" 0x%02x\n",
               sd[0].mem[0x1000], sd[2].mem[0x1000]);
        memset(sd[2].mem + 0x1000, 0, 1);      /* se borra para la segunda corrida */
    }
    return 0;
}

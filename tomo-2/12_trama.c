/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 12_trama.c - leer el encabezado de un datagrama EtherCAT de tres maneras */
#include <stdio.h>
#include <stdint.h>      /* uint8_t, uint16_t, uint32_t                             */
#include <stddef.h>      /* offsetof: a cuántos bytes del principio está un campo   */
#include <string.h>      /* memcpy                                                  */
/* El encabezado de un datagrama EtherCAT (10 bytes, todo en little-endian):
   comando (1), índice (1), dirección (4), largo y banderas (2), IRQ (2).          */
struct dgram_natural {               /* como lo escribiría cualquiera               */
    uint8_t  cmd;
    uint8_t  idx;
    uint32_t addr;                   /* el compilador lo quiere en múltiplo de 4    */
    uint16_t len;
    uint16_t irq;
};

struct __attribute__((packed)) dgram_empaquetado {   /* sin relleno: como en el cable */
    uint8_t  cmd;
    uint8_t  idx;
    uint32_t addr;
    uint16_t len;
    uint16_t irq;
};
/* Si alguien toca la estructura y deja de medir 10, que no compile. */
_Static_assert(sizeof(struct dgram_empaquetado) == 10, "el encabezado mide 10 bytes");

/* La forma portable: armar cada número byte a byte, sin estructuras. */
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int main(void)
{
    /* Los 10 bytes de un FPRD: leer 2 bytes del registro 0x0130 del equipo 0x1001. */
    const uint8_t cable[10] = { 0x04, 0x05, 0x01, 0x10, 0x30, 0x01, 0x02, 0x00, 0x00, 0x00 };

    printf("natural:     sizeof = %zu, addr en offset %zu, len en offset %zu\n",
           sizeof(struct dgram_natural), offsetof(struct dgram_natural, addr),
           offsetof(struct dgram_natural, len));
    printf("empaquetado: sizeof = %zu, addr en offset %zu, len en offset %zu\n",
           sizeof(struct dgram_empaquetado), offsetof(struct dgram_empaquetado, addr),
           offsetof(struct dgram_empaquetado, len));

    /* 1. Copiar los bytes a la estructura natural: los campos quedan corridos. */
    struct dgram_natural n = { 0 };
    memcpy(&n, cable, sizeof cable);              /* 10 bytes en una de 12         */
    printf("natural:     cmd=0x%02x addr=0x%08x len=%u   <- mal\n",
           (unsigned)n.cmd, (unsigned)n.addr, (unsigned)n.len);

    /* 2. Copiar a la empaquetada: coincide con el cable (en una CPU little-endian). */
    struct dgram_empaquetado e;
    memcpy(&e, cable, sizeof e);
    printf("empaquetado: cmd=0x%02x addr=0x%08x len=%u\n",
           (unsigned)e.cmd, (unsigned)e.addr, (unsigned)e.len);

    /* 3. Byte a byte: igual en cualquier CPU, con cualquier compilador. */
    uint16_t lf = le16(cable + 6);                /* largo (11 bits) y banderas    */
    printf("byte a byte: cmd=0x%02x equipo=0x%04x registro=0x%04x largo=%u\n",
           (unsigned)cable[0], (unsigned)le16(cable + 2), (unsigned)le16(cable + 4),
           (unsigned)(lf & 0x07FF));
    printf("             (addr completa como un solo número: 0x%08x)\n", (unsigned)le32(cable + 2));
    return 0;
}

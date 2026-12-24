/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 27_dcp.c
 * Arma tramas PROFINET DCP (Identify, respuesta a Identify, Set de IP y de nombre) y
 * valida nombres de estación. No manda nada a la red: imprime la trama como volcado
 * hexadecimal con offsets, el formato que text2pcap convierte en captura (sección 4.3).
 *
 * Uso:
 *   ./27_dcp identify                        pedido Identify a todos (multicast)
 *   ./27_dcp identify <nombre>               pedido Identify filtrado por nombre
 *   ./27_dcp respuesta <nombre> <ip> <mascara> <gateway>
 *   ./27_dcp set-ip <ip> <mascara> <gateway> pedido Set del parámetro IP (permanente)
 *   ./27_dcp set-nombre <nombre>             pedido Set del nombre de estación
 *   ./27_dcp validar <nombre>                aplica las reglas de nombre de estación
 * Compilar: gcc -std=c11 -Wall -Wextra -Wpedantic -O2 27_dcp.c -o 27_dcp
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <arpa/inet.h>              /* inet_pton: texto "192.0.2.10" -> 4 bytes */

/* MAC de ejemplo: el bloque 00:00:5E:00:53:xx, reservado para documentación (capítulo 3 del tomo 1) */
static const uint8_t MAC_CONTROLADOR[6] = {0x00, 0x00, 0x5E, 0x00, 0x53, 0x01};
static const uint8_t MAC_EQUIPO[6]      = {0x00, 0x00, 0x5E, 0x00, 0x53, 0x10};
/* Destino del Identify: la dirección multicast que la especificación reserva para DCP */
static const uint8_t MAC_DCP_IDENTIFY[6] = {0x01, 0x0E, 0xCF, 0x00, 0x00, 0x00};

static uint8_t trama[1514];         /* una trama Ethernet sin FCS (lo agrega la tarjeta) */
static size_t  n;                   /* bytes escritos hasta ahora */
static void cabe(size_t k) { if (n + k > sizeof trama) { fprintf(stderr, "no entra en la trama\n"); exit(1); } }
static void u8(uint8_t v)   { cabe(1); trama[n++] = v; }
static void u16(uint16_t v) { u8((uint8_t)(v >> 8)); u8((uint8_t)v); }  /* PROFINET es big-endian */
static void u32(uint32_t v) { u16((uint16_t)(v >> 16)); u16((uint16_t)v); }
static void bytes(const void *p, size_t len) { cabe(len); memcpy(trama + n, p, len); n += len; }

/* Encabezado Ethernet + FrameID + encabezado DCP. Devuelve el offset de DCPDataLength,
 * que se completa al final, cuando ya se sabe cuánto miden los bloques. */
static size_t encabezado(const uint8_t dst[6], const uint8_t src[6], uint16_t frame_id,
                         uint8_t service_id, uint8_t service_type, uint32_t xid,
                         uint16_t delay_o_reservado)
{
    n = 0;
    bytes(dst, 6); bytes(src, 6);
    u16(0x8892);                    /* EtherType de PROFINET en tiempo real */
    u16(frame_id);                  /* qué clase de trama PROFINET es */
    u8(service_id);                 /* 3 Get, 4 Set, 5 Identify, 6 Hello */
    u8(service_type);               /* 0 pedido, 1 respuesta con éxito */
    u32(xid);                       /* número de transacción: empareja pedido y respuesta */
    u16(delay_o_reservado);         /* Identify: ResponseDelay; el resto: reservado (0) */
    size_t pos_largo = n;
    u16(0);                         /* DCPDataLength, se corrige al final */
    return pos_largo;
}

/* Un bloque DCP: opción, subopción, largo, y en las respuestas un BlockInfo de 2 bytes
 * (en los Set, el mismo lugar lo ocupa el BlockQualifier). Si el largo es impar se
 * agrega un byte de relleno que NO se cuenta en el largo del bloque. */
static void bloque(uint8_t opcion, uint8_t subopcion, int con_info, uint16_t info,
                   const void *datos, size_t len)
{
    u8(opcion); u8(subopcion);
    u16((uint16_t)(len + (con_info ? 2 : 0)));
    if (con_info) u16(info);
    bytes(datos, len);
    if ((len + (con_info ? 2 : 0)) % 2) u8(0);
}

static void cerrar(size_t pos_largo)
{
    size_t largo_dcp = n - (pos_largo + 2);           /* lo que viene después del campo */
    trama[pos_largo] = (uint8_t)(largo_dcp >> 8);
    trama[pos_largo + 1] = (uint8_t)largo_dcp;
    while (n < 60) u8(0);           /* mínimo de Ethernet: 60 bytes sin FCS (capítulo 3 del tomo 1) */
}

static void volcar(void)            /* formato "offset  bytes" que entiende text2pcap */
{
    for (size_t i = 0; i < n; i += 16) {
        printf("%06zx ", i);
        for (size_t j = i; j < i + 16 && j < n; j++) printf(" %02x", trama[j]);
        printf("\n");
    }
}

static int ip4(const char *txt, uint8_t out[4])
{
    if (inet_pton(AF_INET, txt, out) != 1) { fprintf(stderr, "IP inválida: %s\n", txt); return -1; }
    return 0;
}

/* Reglas del nombre de estación (las que más se cruzan en la práctica; la especificación
 * tiene algunas más). Devuelve NULL si el nombre es válido, o el motivo del rechazo. */
static const char *validar(const char *s)
{
    size_t len = strlen(s);
    if (len == 0 || len > 240) return "largo total fuera de 1..240";
    size_t etiqueta = 0;            /* largo de la etiqueta en curso (entre puntos) */
    for (size_t i = 0; i <= len; i++) {
        char c = s[i];
        if (c == '.' || c == '\0') {
            if (etiqueta == 0) return "etiqueta vacía (punto al principio, al final o doble)";
            if (etiqueta > 63) return "una etiqueta supera los 63 caracteres";
            if (s[i - 1] == '-') return "una etiqueta termina en guion";
            etiqueta = 0;
            continue;
        }
        if (etiqueta == 0 && c == '-') return "una etiqueta empieza con guion";
        if (isupper((unsigned char)c)) return "mayúsculas: solo se admiten minúsculas";
        if (!(islower((unsigned char)c) || isdigit((unsigned char)c) || c == '-'))
            return "carácter no permitido (solo a-z, 0-9, guion y punto)";
        etiqueta++;
    }
    unsigned a, b, c4, d; char resto;              /* ¿tiene forma de dirección IPv4? */
    if (sscanf(s, "%u.%u.%u.%u%c", &a, &b, &c4, &d, &resto) == 4)
        return "tiene la forma n.n.n.n de una dirección IP";
    /* La primera etiqueta no puede ser "port-xyz" ni "port-xyz-abcde" (todas cifras):
     * esa forma está reservada para los nombres de los puertos. */
    size_t e1 = strcspn(s, ".");                   /* largo de la primera etiqueta */
    int cifras = 1;
    for (size_t i = 5; i < e1; i++)
        if (i != 8 && !isdigit((unsigned char)s[i])) cifras = 0;
    if (strncmp(s, "port-", 5) == 0 && cifras && (e1 == 8 || (e1 == 14 && s[8] == '-')))
        return "la primera etiqueta tiene la forma port-xyz o port-xyz-abcde, reservada";
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "uso: ver el comentario del principio\n"); return 2; }
    const char *cmd = argv[1];
    size_t p;

    if (strcmp(cmd, "identify") == 0) {
        /* Identify: FrameID 0xFEFE, multicast. ResponseDelay reparte las respuestas en el tiempo;
         * aquí va 1, sin reparto: con muchos equipos se manda un valor mayor. */
        p = encabezado(MAC_DCP_IDENTIFY, MAC_CONTROLADOR, 0xFEFE, 5, 0, 0x00001001, 1);
        if (argc > 2) bloque(0x02, 0x02, 0, 0, argv[2], strlen(argv[2])); /* filtro: nombre */
        else          bloque(0xFF, 0xFF, 0, 0, "", 0);                    /* "todos" */
    } else if (strcmp(cmd, "respuesta") == 0 && argc == 6) {
        uint8_t ip[12];
        if (ip4(argv[3], ip) || ip4(argv[4], ip + 4) || ip4(argv[5], ip + 8)) return 1;
        p = encabezado(MAC_CONTROLADOR, MAC_EQUIPO, 0xFEFF, 5, 1, 0x00001001, 0);
        bloque(0x02, 0x02, 1, 0x0000, argv[2], strlen(argv[2]));   /* NameOfStation */
        bloque(0x01, 0x02, 1, 0x0001, ip, 12);                     /* IP; info 1 = IP fijada */
        uint8_t id[4] = {0x00, 0x00, 0x00, 0x01};                  /* VendorID (cero) y DeviceID de EJEMPLO */
        bloque(0x02, 0x03, 1, 0x0000, id, 4);                      /* DeviceID */
        uint8_t rol[2] = {0x01, 0x00};                             /* bit 0: IO-Device */
        bloque(0x02, 0x04, 1, 0x0000, rol, 2);                     /* DeviceRole */
    } else if (strcmp(cmd, "set-ip") == 0 && argc == 5) {
        uint8_t ip[12];
        if (ip4(argv[2], ip) || ip4(argv[3], ip + 4) || ip4(argv[4], ip + 8)) return 1;
        /* Set: FrameID 0xFEFD, unicast al equipo. BlockQualifier 1 = guardar (permanente) */
        p = encabezado(MAC_EQUIPO, MAC_CONTROLADOR, 0xFEFD, 4, 0, 0x00001002, 0);
        bloque(0x01, 0x02, 1, 0x0001, ip, 12);
    } else if (strcmp(cmd, "set-nombre") == 0 && argc == 3) {
        const char *motivo = validar(argv[2]);
        if (motivo) { fprintf(stderr, "nombre rechazado: %s\n", motivo); return 1; }
        p = encabezado(MAC_EQUIPO, MAC_CONTROLADOR, 0xFEFD, 4, 0, 0x00001003, 0);
        bloque(0x02, 0x02, 1, 0x0001, argv[2], strlen(argv[2]));
    } else if (strcmp(cmd, "validar") == 0 && argc == 3) {
        const char *motivo = validar(argv[2]);
        printf("%-28s %s\n", argv[2], motivo ? motivo : "válido");
        return motivo ? 1 : 0;
    } else {
        fprintf(stderr, "comando o cantidad de argumentos incorrectos\n");
        return 2;
    }
    cerrar(p);
    volcar();
    return 0;
}

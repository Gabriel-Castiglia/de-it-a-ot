/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 25_eip_target.c - Un target EtherNet/IP mínimo, para aprender y para probar clientes.
 *
 * Atiende lo justo para ver la encapsulación y la mensajería explícita no conectada:
 *   UDP: ListIdentity.
 *   TCP: ListIdentity, RegisterSession, UnRegisterSession y SendRRData con un Message
 *        Router que solo conoce el objeto Identity (clase 0x01, instancia 1, atributos 1-7).
 * No tiene conexiones (Forward_Open), ni E/S implícita, ni los objetos TCP/IP y Ethernet
 * Link que un equipo real está obligado a tener: NO es un dispositivo conforme.
 *
 * Uso:  ./25_eip_target [ip_escucha] [puerto] [ip_anunciada]
 *       (por defecto 127.0.0.1 44818; ip_anunciada es la que va dentro de ListIdentity)
 * Compilar: gcc -std=c11 -Wall -Wextra -O2 25_eip_target.c -o 25_eip_target
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <poll.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

/* EtherNet/IP va en little-endian, salvo la sockaddr de ListIdentity (big-endian). */
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t le32(const uint8_t *p) { return (uint32_t)le16(p) | ((uint32_t)le16(p + 2) << 16); }
static void pon16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void pon32(uint8_t *p, uint32_t v) { pon16(p, (uint16_t)v); pon16(p + 2, (uint16_t)(v >> 16)); }

/* Los datos del objeto Identity de este equipo de ejemplo */
#define VENDOR      0x0000       /* ID de fabricante: lo asigna ODVA; 0 = ninguno real */
#define TIPO_EQUIPO 0x002B       /* 43: Generic Device (keyable) */
#define PRODUCTO    0x0001
#define REV_MAYOR   1
#define REV_MENOR   1
#define ESTADO_ID   0x0030       /* bits 4-7 = 3: sin conexiones de E/S establecidas */
#define SERIE       0x0000ABCDu
static const char NOMBRE[] = "Equipo de ejemplo";

static uint32_t ip_anunciada;    /* en orden de red */
static uint16_t puerto_eip;
static uint32_t sesion_activa;   /* 0 = ninguna registrada */

/* Copia un atributo de Identity en p; devuelve los bytes o 0 si no existe. */
static size_t atributo_identidad(int attr, uint8_t *p)
{
    switch (attr) {
    case 1: pon16(p, VENDOR); return 2;
    case 2: pon16(p, TIPO_EQUIPO); return 2;
    case 3: pon16(p, PRODUCTO); return 2;
    case 4: p[0] = REV_MAYOR; p[1] = REV_MENOR; return 2;
    case 5: pon16(p, ESTADO_ID); return 2;
    case 6: pon32(p, SERIE); return 4;
    case 7: p[0] = (uint8_t)strlen(NOMBRE);              /* SHORT_STRING: largo + texto */
            memcpy(p + 1, NOMBRE, p[0]); return 1u + p[0];
    default: return 0;
    }
}

/* Arma el ítem 0x000C de ListIdentity (con su contador de ítems) y devuelve el largo. */
static size_t item_identidad(uint8_t *p)
{
    uint8_t *d = p + 6;                          /* datos del ítem, tras cuenta, tipo y largo */
    size_t n = 0;
    pon16(d + n, 1); n += 2;                     /* versión del protocolo de encapsulación */
    uint16_t fam = htons(AF_INET), pto = htons(puerto_eip);
    memcpy(d + n, &fam, 2); memcpy(d + n + 2, &pto, 2);  /* sockaddr: BIG-endian */
    memcpy(d + n + 4, &ip_anunciada, 4);
    memset(d + n + 8, 0, 8); n += 16;
    for (int a = 1; a <= 7; a++)                 /* atributos 1 a 7 de Identity, en orden */
        n += atributo_identidad(a, d + n);
    d[n++] = 3;                                  /* estado del equipo: 3 = operacional */
    pon16(p, 1);                                 /* un ítem */
    pon16(p + 2, 0x000C);                        /* tipo: identidad CIP */
    pon16(p + 4, (uint16_t)n);
    return 6 + n;
}

/* El Message Router: recibe un pedido CIP y escribe la respuesta. */
static size_t router(const uint8_t *q, size_t n, uint8_t *r)
{
    uint8_t est = 0x00;
    size_t datos = 0;
    int clase = -1, inst = -1, attr = -1;
    if (n < 2 || 2u + q[1] * 2u > n) {
        est = 0x04;                              /* path segment error */
    } else {
        const uint8_t *p = q + 2, *fin = q + 2 + q[1] * 2;
        while (p < fin && est == 0) {            /* segmentos lógicos de 8 y 16 bits */
            int tipo = (p[0] >> 2) & 7, v;
            if ((p[0] & 0xE3) == 0x20 && p + 1 < fin)      { v = p[1]; p += 2; }
            else if ((p[0] & 0xE3) == 0x21 && p + 3 < fin) { v = le16(p + 2); p += 4; }
            else { est = 0x04; break; }
            if (tipo == 0) clase = v; else if (tipo == 1) inst = v; else if (tipo == 4) attr = v;
            else est = 0x04;
        }
    }
    const uint8_t *dq = q + 2 + (n >= 2 ? q[1] * 2 : 0);   /* datos del pedido, si hay */
    size_t ndq = n >= 2 && 2u + q[1] * 2u <= n ? n - 2 - q[1] * 2u : 0;
    uint8_t serv = n ? q[0] : 0;
    if (est == 0 && (clase != 0x01 || inst < 0 || inst > 1))
        est = 0x05;                              /* path destination unknown */
    else if (est == 0 && inst == 0) {            /* instancia 0: atributos de la CLASE */
        if (serv == 0x0E && attr == 1) { pon16(r + 4, 1); datos = 2; }   /* revisión de la clase */
        else est = (serv == 0x0E) ? 0x14 : 0x08;
    } else if (est == 0) {
        switch (serv) {
        case 0x0E:                               /* Get_Attribute_Single */
            datos = atributo_identidad(attr, r + 4);
            if (!datos) est = 0x14;              /* attribute not supported */
            break;
        case 0x01:                               /* Get_Attributes_All */
            for (int a = 1; a <= 7; a++) datos += atributo_identidad(a, r + 4 + datos);
            break;
        case 0x10:                               /* Set_Attribute_Single */
            est = atributo_identidad(attr, r + 4) ? 0x0E : 0x14;   /* 1-7: solo lectura */
            break;
        case 0x05:                               /* Reset, con el tipo como dato opcional */
            if (ndq && dq[0] > 2) est = 0x20;    /* invalid parameter */
            else printf("[target] Reset tipo %u pedido (este simulador no se reinicia)\n",
                        ndq ? dq[0] : 0);
            break;
        default:
            est = 0x08;                          /* service not supported */
        }
    }
    r[0] = serv | 0x80;                          /* respuesta = servicio con el bit 7 en 1 */
    r[1] = 0;                                    /* reservado */
    r[2] = est;                                  /* estado general */
    r[3] = 0;                                    /* sin estado adicional */
    printf("[target] servicio 0x%02X clase 0x%02X inst %d attr %d -> estado 0x%02X\n",
           serv, (unsigned)(clase < 0 ? 0 : clase), inst, attr, est);
    return 4 + (est ? 0 : datos);
}

/* Procesa un mensaje de encapsulación completo y arma la respuesta; 0 = no responder. */
static size_t procesar(const uint8_t *m, uint8_t *r, int *cerrar)
{
    uint16_t cmd = le16(m), largo = le16(m + 2);
    uint32_t ses = le32(m + 4);
    const uint8_t *d = m + 24;
    size_t nr = 0;                               /* bytes de datos de la respuesta */
    uint32_t est = 0;                            /* estado de ENCAPSULACIÓN (no CIP) */
    memcpy(r, m, 24);                            /* se copia el encabezado: mismo contexto */
    switch (cmd) {
    case 0x0063:                                 /* ListIdentity */
        nr = item_identidad(r + 24);
        printf("[target] ListIdentity\n");
        break;
    case 0x0065:                                 /* RegisterSession */
        if (largo != 4 || le16(d) != 1) {
            est = largo != 4 ? 0x0065 : 0x0069;  /* largo inválido, o versión no soportada */
        } else {
            sesion_activa = 0x00010000u + (uint32_t)(rand() & 0xFFFF);
            ses = sesion_activa;
            memcpy(r + 24, d, 4); nr = 4;        /* se devuelven versión y opciones */
        }
        printf("[target] RegisterSession -> sesión 0x%08X\n", (unsigned)ses);
        break;
    case 0x0066:                                 /* UnRegisterSession: sin respuesta */
        printf("[target] UnRegisterSession\n");
        *cerrar = 1;
        return 0;
    case 0x006F:                                 /* SendRRData: explícito no conectado */
        if (ses == 0 || ses != sesion_activa) { est = 0x0064; break; }   /* sesión inválida */
        if (largo < 16 || le16(d + 6) != 2 || le16(d + 8) != 0x0000 || le16(d + 12) != 0x00B2 ||
            16u + le16(d + 14) > largo) { est = 0x0003; break; }        /* datos incorrectos */
        memset(r + 24, 0, 8); pon16(r + 30, 2);  /* interface handle, timeout, 2 ítems */
        pon16(r + 32, 0x0000); pon16(r + 34, 0); /* ítem de dirección nula */
        pon16(r + 36, 0x00B2);                   /* ítem de datos no conectados */
        nr = router(d + 16, le16(d + 14), r + 40);
        pon16(r + 38, (uint16_t)nr);
        nr += 16;
        break;
    default:
        est = 0x0001;                            /* comando no soportado */
        printf("[target] comando 0x%04X no soportado\n", cmd);
    }
    if (est) nr = 0;
    pon16(r + 2, (uint16_t)nr);
    pon32(r + 4, ses);
    pon32(r + 8, est);
    return 24 + nr;
}

/* TCP es un flujo: hay que leer exactamente n bytes (capítulo 5 del tomo 1). */
static int leer_exacto(int s, uint8_t *b, size_t n)
{
    size_t h = 0;
    while (h < n) {
        ssize_t k = recv(s, b + h, n - h, 0);
        if (k <= 0) return -1;
        h += (size_t)k;
    }
    return 0;
}

int main(int argc, char **argv)
{
    const char *ip_esc = argc > 1 ? argv[1] : "127.0.0.1";
    puerto_eip = (uint16_t)(argc > 2 ? atoi(argv[2]) : 44818);
    struct sockaddr_in dir = { .sin_family = AF_INET, .sin_port = htons(puerto_eip) };
    if (inet_pton(AF_INET, ip_esc, &dir.sin_addr) != 1) { fprintf(stderr, "ip inválida\n"); return 2; }
    ip_anunciada = dir.sin_addr.s_addr;
    if (argc > 3) inet_pton(AF_INET, argv[3], &ip_anunciada);

    int uno = 1;
    int lt = socket(AF_INET, SOCK_STREAM, 0), lu = socket(AF_INET, SOCK_DGRAM, 0);
    setsockopt(lt, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);   /* rearrancar sin esperar */
    if (bind(lt, (struct sockaddr *)&dir, sizeof dir) < 0 || listen(lt, 1) < 0 ||
        bind(lu, (struct sockaddr *)&dir, sizeof dir) < 0) { perror("bind"); return 1; }
    printf("[target] escuchando en %s:%u (TCP y UDP)\n", ip_esc, puerto_eip);
    fflush(stdout);

    int cli = -1;
    uint8_t m[600], r[600];
    for (;;) {
        struct pollfd pf[3] = { { cli < 0 ? lt : -1, POLLIN, 0 }, { lu, POLLIN, 0 }, { cli, POLLIN, 0 } };
        if (poll(pf, cli >= 0 ? 3 : 2, -1) < 0) break;
        if (pf[1].revents & POLLIN) {            /* UDP: un datagrama = un mensaje */
            struct sockaddr_in de; socklen_t l = sizeof de; int cerrar = 0;
            ssize_t k = recvfrom(lu, m, sizeof m, 0, (struct sockaddr *)&de, &l);
            if (k >= 24 && le16(m) == 0x0063)    /* por UDP solo se contesta ListIdentity */
                sendto(lu, r, procesar(m, r, &cerrar), 0, (struct sockaddr *)&de, l);
        }
        if ((pf[0].revents & POLLIN) && cli < 0) /* un cliente TCP por vez */
            cli = accept(lt, NULL, NULL);
        else if (cli >= 0 && (pf[2].revents & (POLLIN | POLLHUP))) {
            int cerrar = 0;
            if (leer_exacto(cli, m, 24) < 0 || le16(m + 2) > sizeof m - 24 ||
                leer_exacto(cli, m + 24, le16(m + 2)) < 0) {
                cerrar = 1;                      /* el cliente cortó o mandó algo enorme */
            } else {
                size_t nr = procesar(m, r, &cerrar);
                if (nr) send(cli, r, nr, MSG_NOSIGNAL);
            }
            if (cerrar) { close(cli); cli = -1; sesion_activa = 0; }
        }
        fflush(stdout);
    }
    return 0;
}

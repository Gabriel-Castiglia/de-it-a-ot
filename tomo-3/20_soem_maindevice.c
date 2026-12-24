/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 20_soem_maindevice.c: un MainDevice EtherCAT completo con SOEM 2.x (API ecx_*).
 * Escanea la red, la lleva a Op, cicla contra un instante absoluto y vigila el WKC.
 * Uso:  sudo ./md_soem <interfaz> [ciclo_us] [segundos] [dc]
 * "dc" activa SYNC0 en los SubDevices que tienen relojes distribuidos (capítulo 3).
 * La lógica de ejemplo copia la primera entrada a la primera salida: usarla solo en un
 * banco con E/S sin nada conectado que se mueva.
 * SOEM nombra sus estructuras con "slave" (slavelist, ec_slavet): son literales de la API. */
#include "soem/soem.h"
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sched.h>
#include <sys/mman.h>
#include <time.h>

static ecx_contextt ctx;                 /* todo el estado del MainDevice: socket, SubDevices, grupos */
static uint8 imagen[4096];               /* la imagen de proceso: SOEM ubica aquí salidas y entradas */
static int64_t ciclo_ns = 1000000;       /* 1 ms por defecto */
static volatile sig_atomic_t seguir = 1;

static void al_cortar(int s) { (void)s; seguir = 0; }    /* Ctrl+C: salir del lazo en orden */

static void sumar_ns(struct timespec *t, int64_t ns)
{
    t->tv_nsec += ns;
    while (t->tv_nsec >= 1000000000L) { t->tv_nsec -= 1000000000L; t->tv_sec++; }
    while (t->tv_nsec < 0)            { t->tv_nsec += 1000000000L; t->tv_sec--; }
}

/* Gancho de Pre-Op → Safe-Op: SOEM lo llama por cada SubDevice dentro de ecx_config_map_group. */
static int activar_sync0(ecx_contextt *c, uint16 sd)
{
    ecx_dcsync0(c, sd, TRUE, (uint32)ciclo_ns, (int32)(ciclo_ns / 4));   /* desplazamiento de ejemplo */
    return 0;
}

/* Seguir al reloj de referencia (sección 3.3): un regulador PI corre el próximo despertar para que
 * la trama pase siempre en el mismo punto del ciclo de la red. Ganancias de ejemplo: P = 0,01; I = 0,00002. */
static int64_t seguir_dc(int64_t hora_dc)
{
    static int64_t integral = 0;
    int64_t error = hora_dc % ciclo_ns;                 /* dónde cayó la trama dentro del ciclo de la red */
    if (error > ciclo_ns / 2) error -= ciclo_ns;        /* entre −ciclo/2 y +ciclo/2 */
    integral += error;
    return -(error / 100 + integral / 50000);
}

static void mostrar_estados(void)
{
    ecx_readstate(&ctx);
    for (int i = 1; i <= ctx.slavecount; i++)
        if (ctx.slavelist[i].state != EC_STATE_OPERATIONAL)
            printf("  SubDevice %d: estado 0x%02X, código AL 0x%04X (%s)\n", i, ctx.slavelist[i].state,
                   ctx.slavelist[i].ALstatuscode, ec_ALstatuscode2string(ctx.slavelist[i].ALstatuscode));
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "uso: %s <interfaz> [ciclo_us] [segundos] [dc]\n", argv[0]); return 2; }
    if (argc > 2) ciclo_ns = atoll(argv[2]) * 1000;
    if (ciclo_ns <= 0) { fprintf(stderr, "ciclo_us tiene que ser mayor que 0\n"); return 2; }
    long segundos = argc > 3 ? atol(argv[3]) : 10;
    int con_dc = argc > 4 && strcmp(argv[4], "dc") == 0;

    /* 1. Abrir la tarjeta con un socket crudo y en modo promiscuo: hace falta root, o CAP_NET_RAW
     *    y CAP_NET_ADMIN. */
    if (!ecx_init(&ctx, argv[1])) { printf("no pude abrir %s\n", argv[1]); return 1; }

    /* 2. Contar los SubDevices, leer sus SII, darles dirección fija y llevarlos a Pre-Op. */
    int n = ecx_config_init(&ctx);
    if (n <= 0) {
        printf("0 SubDevices en %s: revisar alimentación y cable (sección 5.3)\n", argv[1]);
        ecx_close(&ctx);
        return 1;
    }
    printf("%d SubDevices\n", n);

    /* 3. Relojes distribuidos: medir retardos y elegir el reloj de referencia (sección 3.3). */
    if (ecx_configdc(&ctx) && con_dc)
        for (int i = 1; i <= n; i++)
            if (ctx.slavelist[i].hasdc) ctx.slavelist[i].PO2SOconfig = activar_sync0;

    /* 4. Armar SM, FMMU e imagen de proceso; SOEM pide Safe-Op a cada SubDevice. */
    ecx_config_map_group(&ctx, imagen, 0);
    for (int i = 1; i <= n; i++) {                                /* los bits se calculan en el mapeo */
        ec_slavet *s = &ctx.slavelist[i];
        printf("  %d: %-16s fabricante 0x%08" PRIX32 " producto 0x%08" PRIX32 " salidas %3u bits"
               " entradas %3u bits%s\n", i, s->name, s->eep_man, s->eep_id, s->Obits, s->Ibits,
               s->hasdc ? " DC" : "");
    }
    ec_groupt *g = &ctx.grouplist[0];
    int wkc_esperado = g->outputsWKC * 2 + g->inputsWKC;          /* LRW: salidas suman 2, entradas 1 */
    printf("imagen: salidas %u B, entradas %u B; WKC esperado %d\n",
           g->Obytes, g->Ibytes, wkc_esperado);
    if (ecx_statecheck(&ctx, 0, EC_STATE_SAFE_OP, EC_TIMEOUTSTATE * 4) != EC_STATE_SAFE_OP) {
        printf("la red no llegó a Safe-Op\n");
        mostrar_estados();
        ctx.slavelist[0].state = EC_STATE_INIT;                    /* que ninguno quede a medio camino */
        ecx_writestate(&ctx, 0);
        ecx_close(&ctx);
        return 1;
    }

    /* 5. Tiempo real: memoria bloqueada (sección 3.4 del tomo 2) y SCHED_FIFO (sección 8.1 del tomo 2). */
    if (mlockall(MCL_CURRENT | MCL_FUTURE) != 0) perror("mlockall");
    struct sched_param sp = { .sched_priority = 99 };
    if (sched_setscheduler(0, SCHED_FIFO, &sp) != 0) perror("SCHED_FIFO");
    signal(SIGINT, al_cortar);

    /* 6. Pedir Op con las salidas en cero ya circulando: el watchdog del SubDevice quiere tramas.
     *    ecx_writestate solo lo pide; el estado real lo lee ecx_statecheck, hasta 50 ms por vuelta. */
    ctx.slavelist[0].state = EC_STATE_OPERATIONAL;                 /* el 0 es "todos" (broadcast) */
    ecx_send_processdata(&ctx);
    ecx_receive_processdata(&ctx, EC_TIMEOUTRET);
    ecx_writestate(&ctx, 0);
    int estado, vueltas = 0;
    do {
        ecx_send_processdata(&ctx);
        ecx_receive_processdata(&ctx, EC_TIMEOUTRET);
        estado = ecx_statecheck(&ctx, 0, EC_STATE_OPERATIONAL, 50000);
    } while (estado != EC_STATE_OPERATIONAL && ++vueltas < 40);
    if (estado != EC_STATE_OPERATIONAL) {
        printf("la red no llegó a Op\n");
        mostrar_estados();
        ctx.slavelist[0].state = EC_STATE_INIT;                    /* que ninguno quede a medio camino */
        ecx_writestate(&ctx, 0);
        ecx_close(&ctx);
        return 1;
    }
    printf("Op\n");

    /* 7. El lazo: despertar contra un instante absoluto (sección 3.6 del tomo 2), mandar, recibir, calcular. */
    struct timespec t, ahora;
    int espera_us = (int)(ciclo_ns / 2000);      /* medio ciclo: si la trama no volvió, se da por perdida */
    clock_gettime(CLOCK_MONOTONIC, &t);
    int64_t ciclos = 0, malos = 0, tarde_max = 0, correccion = 0;
    int64_t total = segundos * 1000000000LL / ciclo_ns;
    while (seguir && ciclos < total) {
        sumar_ns(&t, ciclo_ns + correccion);
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, NULL);
        clock_gettime(CLOCK_MONOTONIC, &ahora);
        int64_t tarde = (ahora.tv_sec - t.tv_sec) * 1000000000LL + (ahora.tv_nsec - t.tv_nsec);
        if (tarde > tarde_max) tarde_max = tarde;

        ecx_send_processdata(&ctx);                                /* salidas del ciclo anterior */
        int wkc = ecx_receive_processdata(&ctx, espera_us);        /* entradas de este ciclo */
        if (wkc < wkc_esperado) malos++;                           /* algún SubDevice no cumplió */
        else if (g->Ibytes && g->Obytes) g->outputs[0] = g->inputs[0];   /* la "aplicación" */
        if (con_dc && ctx.slavelist[0].hasdc && wkc > 0) correccion = seguir_dc(ctx.DCtime);
        ciclos++;
    }

    /* 8. Cerrar en orden: todos a Init y soltar la tarjeta. */
    printf("%" PRId64 " ciclos; WKC bajo en %" PRId64 "; despertar tarde, máximo %" PRId64 " µs\n",
           ciclos, malos, tarde_max / 1000);
    ctx.slavelist[0].state = EC_STATE_INIT;
    ecx_writestate(&ctx, 0);
    ecx_close(&ctx);
    return 0;
}

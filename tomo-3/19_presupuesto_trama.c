/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 19_presupuesto_trama.c - ¿cuántas tramas por ciclo hacen falta para
   una imagen de proceso dada, y cuánto cable ocupan? Reparte los datos de proceso
   en datagramas LRW como lo hace un configurador típico (cortando entre
   SubDevices) y agrega los dos datagramas de gestión habituales: un LRD de 1 byte
   (el estado de los buzones) y un ARMW de 8 bytes (la hora del DC).
   Uso: ./19_presupuesto_trama [-s] [-n] [-c ciclo_us] sal:ent [sal:ent ...]
        -s  salidas y entradas en tramos lógicos separados (por defecto, superpuestos)
        -n  sin Distributed Clocks (no hay ARMW)                                    */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DATOS_TRAMA  1498   /* 1500 de datos Ethernet - 2 del encabezado EtherCAT    */
#define CAB_DG       12     /* 10 de encabezado del datagrama + 2 del WKC            */
#define MAX_TRAMAS   16

static int datos[MAX_TRAMAS];       /* bytes de datagramas en cada trama              */
static int lrw[MAX_TRAMAS];         /* bytes de proceso que lleva el LRW de la trama  */
static int n_tramas = 0;

static void nueva_trama(void) { datos[n_tramas] = 0; lrw[n_tramas] = 0; n_tramas++; }

int main(int argc, char **argv)
{
    int separados = 0, dc = 1, ciclo_us = 250, i = 1;
    for (; i < argc && argv[i][0] == '-'; i++) {
        if (!strcmp(argv[i], "-s")) separados = 1;
        else if (!strcmp(argv[i], "-n")) dc = 0;
        else if (!strcmp(argv[i], "-c") && i + 1 < argc) ciclo_us = atoi(argv[++i]);
        else { fprintf(stderr, "opción desconocida: %s\n", argv[i]); return 2; }
    }
    if (i >= argc) { fprintf(stderr, "uso: %s [-s] [-n] [-c ciclo_us] sal:ent ...\n", argv[0]); return 2; }

    nueva_trama();
    int total_sal = 0, total_ent = 0;
    for (; i < argc; i++) {
        int sal, ent;
        if (sscanf(argv[i], "%d:%d", &sal, &ent) != 2) { fprintf(stderr, "mal: %s\n", argv[i]); return 2; }
        total_sal += sal; total_ent += ent;
        /* Tramo lógico de este SubDevice: con superposición, el LRW lleva las salidas
           y el ESC escribe las entradas encima de los mismos bytes; sin ella, van una
           detrás de la otra. */
        int tramo = separados ? sal + ent : (sal > ent ? sal : ent);
        while (tramo > 0) {
            int cab = lrw[n_tramas - 1] ? 0 : CAB_DG;     /* el primer byte abre el LRW */
            int libre = DATOS_TRAMA - datos[n_tramas - 1] - cab;
            if (libre <= 0 || (lrw[n_tramas - 1] && tramo > libre && tramo <= DATOS_TRAMA - CAB_DG)) {
                if (n_tramas == MAX_TRAMAS) { fprintf(stderr, "demasiadas tramas\n"); return 2; }
                nueva_trama();                            /* cortar entre SubDevices    */
                continue;
            }
            int va = tramo < libre ? tramo : libre;       /* uno solo más grande que una trama se parte */
            datos[n_tramas - 1] += va + cab; lrw[n_tramas - 1] += va; tramo -= va;
        }
    }
    /* Gestión: LRD de 1 byte y, con DC, ARMW de 8 bytes; van juntos donde entren. */
    int gestion = (1 + CAB_DG) + (dc ? 8 + CAB_DG : 0);
    if (datos[n_tramas - 1] + gestion > DATOS_TRAMA) {
        if (n_tramas == MAX_TRAMAS) { fprintf(stderr, "demasiadas tramas\n"); return 2; }
        nueva_trama();
    }
    datos[n_tramas - 1] += gestion;

    printf("imagen: %d B de salidas, %d B de entradas (%s)\n", total_sal, total_ent,
           separados ? "tramos separados" : "tramos superpuestos");
    printf("trama  LRW(B)  EtherCAT(B)  en el cable(B)  tiempo(µs)\n");
    double t_total = 0;
    for (int t = 0; t < n_tramas; t++) {
        int cable = 14 + 2 + datos[t] + 4;                /* Ethernet + EtherCAT + FCS  */
        if (cable < 64) cable = 64;                       /* trama mínima de Ethernet   */
        double us = (cable + 20) * 0.08;                  /* + preámbulo y separación   */
        t_total += us;
        printf("%5d  %6d  %11d  %14d  %10.1f\n", t + 1, lrw[t], datos[t] + 2, cable, us);
    }
    printf("total: %d trama(s), %.1f µs de cable = %.0f %% de un ciclo de %d µs\n",
           n_tramas, t_total, 100.0 * t_total / ciclo_us, ciclo_us);
    return 0;
}

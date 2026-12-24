/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: costos.c - cuánto cuesta cruzar al kernel y tocar memoria nueva */
#define _GNU_SOURCE              /* para syscall() y SYS_getppid                    */
#include <stdio.h>               /* printf                                          */
#include <stdlib.h>              /* malloc, free                                    */
#include <string.h>              /* memset                                          */
#include <time.h>                /* clock_gettime, CLOCK_MONOTONIC                  */
#include <unistd.h>              /* syscall                                         */
#include <sys/syscall.h>         /* SYS_getppid: el número de la llamada            */
#include <sys/resource.h>        /* getrusage: cuántos fallos de página hubo        */

/* Nanosegundos de un reloj que no salta con la hora (capítulo 3). */
static long long ahora_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000000000LL + t.tv_nsec;
}

/* Una función común, que no entra al kernel. 'noinline' impide que el
   compilador la elimine pegando su código en el lugar de la llamada. */
__attribute__((noinline)) static long funcion_comun(long x) { return x + 1; }

/* Fallos de página "menores" acumulados por este proceso hasta ahora. */
static long fallos(void)
{
    struct rusage u;
    getrusage(RUSAGE_SELF, &u);
    return u.ru_minflt;
}

int main(void)
{
    const int N = 1000000;                        /* un millón de repeticiones     */
    volatile long acum = 0;                       /* volatile: que no se optimice  */

    long long t0 = ahora_ns();
    for (int i = 0; i < N; i++) acum += funcion_comun(i);
    long long t1 = ahora_ns();
    for (int i = 0; i < N; i++) acum += syscall(SYS_getppid);  /* entra al kernel */
    long long t2 = ahora_ns();
    printf("función común:      %6.1f ns por llamada\n", (double)(t1 - t0) / N);
    printf("llamada al sistema: %6.1f ns por llamada\n", (double)(t2 - t1) / N);

    size_t tam = 64u << 20;                       /* 64 MiB = 16 384 páginas de 4 KiB */
    char *p = malloc(tam);                        /* reserva direcciones, no RAM    */
    if (p == NULL) return 1;                      /* sin memoria: no hay qué medir  */
    long f0 = fallos();
    long long t3 = ahora_ns();
    memset(p, 1, tam);                            /* 1.ª pasada: cada página es nueva */
    __asm__ volatile("" : : "r"(p) : "memory");   /* que el compilador no la salte  */
    long long t4 = ahora_ns();
    long f1 = fallos();
    memset(p, 2, tam);                            /* 2.ª pasada: ya están en RAM    */
    __asm__ volatile("" : : "r"(p) : "memory");
    long long t5 = ahora_ns();
    long f2 = fallos();
    printf("1.a pasada por 64 MiB: %6.2f ms, %ld fallos de página\n", (t4 - t3) / 1e6, f1 - f0);
    printf("2.a pasada por 64 MiB: %6.2f ms, %ld fallos de página\n", (t5 - t4) / 1e6, f2 - f1);
    free(p);
    return 0;
}

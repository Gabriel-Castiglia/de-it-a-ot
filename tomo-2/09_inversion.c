/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 09_inversion.c - inversión de prioridad con tres hilos en una sola CPU */
/* Uso: sudo ./09_inversion ninguno|herencia [cpu]                                  */
#define _GNU_SOURCE              /* para CPU_SET y pthread_attr_setaffinity_np      */
#include <stdio.h>               /* printf, fprintf                                 */
#include <stdlib.h>              /* atoi, exit                                      */
#include <string.h>              /* strcmp                                          */
#include <time.h>                /* clock_gettime, clock_nanosleep                  */
#include <pthread.h>             /* hilos, mutex y sus atributos                    */
#include <sched.h>               /* SCHED_FIFO, cpu_set_t                           */
#include <sys/mman.h>            /* mlockall                                        */

#define MS 1000000LL             /* nanosegundos en un milisegundo                  */

static pthread_mutex_t recurso;  /* el recurso compartido (por ejemplo, una UART)   */
static struct timespec t0;       /* instante de largada, común a los tres hilos     */
static int cpu = 1;              /* la única CPU donde corren los tres              */

static long long ns(const struct timespec *t) { return t->tv_sec * 1000000000LL + t->tv_nsec; }

static long long ahora_ms_x10(void)            /* décimas de ms desde t0, para el registro */
{
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (ns(&t) - ns(&t0)) / 100000;
}

/* Dormir hasta t0 + ms (instante absoluto, como el lazo del capítulo 3). */
static void dormir_hasta(long long ms)
{
    struct timespec t = t0;
    long long n = ns(&t) + ms * MS;
    t.tv_sec = n / 1000000000LL; t.tv_nsec = n % 1000000000LL;
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, NULL);
}

/* Trabajar 'ms' milisegundos de CPU propia: si otro hilo nos desplaza, ese tiempo no cuenta. */
static void trabajar(long long ms)
{
    struct timespec a, b;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &a);
    do clock_gettime(CLOCK_THREAD_CPUTIME_ID, &b); while (ns(&b) - ns(&a) < ms * MS);
}

/* Registro en memoria: nada de printf mientras compiten (capítulo 3). */
static char registro[16][64];
static int  nreg;
static pthread_mutex_t mreg = PTHREAD_MUTEX_INITIALIZER;
static void anotar(const char *que)
{
    long long t = ahora_ms_x10();
    pthread_mutex_lock(&mreg);
    snprintf(registro[nreg++], sizeof registro[0], "%6.1f ms  %s", t / 10.0, que);
    pthread_mutex_unlock(&mreg);
}

static void *baja(void *arg)      /* prioridad 10: toma el recurso y trabaja 20 ms con él */
{
    (void)arg;
    dormir_hasta(0);
    pthread_mutex_lock(&recurso);   anotar("BAJA  toma el recurso");
    trabajar(20);
    anotar("BAJA  suelta el recurso");  pthread_mutex_unlock(&recurso);
    return NULL;
}

static long long espera_alta;     /* cuánto esperó la tarea alta por el recurso, en ns */

static void *alta(void *arg)      /* prioridad 30: a los 2 ms necesita el recurso      */
{
    (void)arg;
    struct timespec a, b;
    dormir_hasta(2);
    anotar("ALTA  pide el recurso");
    clock_gettime(CLOCK_MONOTONIC, &a);
    pthread_mutex_lock(&recurso);
    clock_gettime(CLOCK_MONOTONIC, &b);
    anotar("ALTA  obtiene el recurso");
    trabajar(1);
    pthread_mutex_unlock(&recurso);
    espera_alta = ns(&b) - ns(&a);
    return NULL;
}

static void *media(void *arg)     /* prioridad 20: a los 4 ms trabaja 100 ms sin tocar nada */
{
    (void)arg;
    dormir_hasta(4);
    anotar("MEDIA empieza 100 ms de cálculo");
    trabajar(100);
    anotar("MEDIA termina");
    return NULL;
}

/* Crear un hilo SCHED_FIFO con la prioridad pedida, fijado a la CPU elegida. */
static pthread_t lanzar(void *(*f)(void *), int prio)
{
    pthread_attr_t at; struct sched_param sp = { .sched_priority = prio };
    cpu_set_t c; CPU_ZERO(&c); CPU_SET(cpu, &c);
    pthread_attr_init(&at);
    pthread_attr_setinheritsched(&at, PTHREAD_EXPLICIT_SCHED);   /* usar ESTOS atributos  */
    pthread_attr_setschedpolicy(&at, SCHED_FIFO);
    pthread_attr_setschedparam(&at, &sp);
    pthread_attr_setaffinity_np(&at, sizeof c, &c);
    pthread_t h;
    int e = pthread_create(&h, &at, f, NULL);
    if (e) { fprintf(stderr, "pthread_create: error %d (¿falta sudo?)\n", e); exit(1); }
    return h;
}

int main(int argc, char *argv[])
{
    if (argc < 2) { fprintf(stderr, "uso: %s ninguno|herencia [cpu]\n", argv[0]); return 1; }
    int herencia = strcmp(argv[1], "herencia") == 0;
    if (argc > 2) cpu = atoi(argv[2]);
    mlockall(MCL_CURRENT | MCL_FUTURE);               /* nada de fallos de página          */

    /* El mutex, con o sin herencia de prioridad: es la única diferencia entre corridas. */
    pthread_mutexattr_t ma;
    pthread_mutexattr_init(&ma);
    pthread_mutexattr_setprotocol(&ma, herencia ? PTHREAD_PRIO_INHERIT : PTHREAD_PRIO_NONE);
    pthread_mutex_init(&recurso, &ma);

    clock_gettime(CLOCK_MONOTONIC, &t0);
    t0.tv_nsec += 50 * MS;                            /* largada dentro de 50 ms           */
    if (t0.tv_nsec >= 1000000000L) { t0.tv_nsec -= 1000000000L; t0.tv_sec++; }

    pthread_t h1 = lanzar(baja, 10), h2 = lanzar(alta, 30), h3 = lanzar(media, 20);
    pthread_join(h1, NULL); pthread_join(h2, NULL); pthread_join(h3, NULL);

    printf("protocolo del mutex: %s, CPU %d\n", herencia ? "herencia de prioridad" : "ninguno", cpu);
    for (int i = 0; i < nreg; i++) printf("%s\n", registro[i]);
    printf("la tarea ALTA esperó el recurso %.1f ms\n", espera_alta / 1e6);
    return 0;
}

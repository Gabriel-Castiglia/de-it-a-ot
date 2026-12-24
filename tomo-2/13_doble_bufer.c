/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 13_doble_bufer.c - el hilo del "stack" y el hilo de la aplicación en dos
   núcleos, pasándose la imagen de proceso de tres maneras:
     sinlock     los dos tocan el búfer compartido sin protección (MAL, a propósito)
     intermedio  candado solo durante la copia; cada uno trabaja sobre su copia
     locklargo   la aplicación retiene el candado mientras procesa (MAL)
   Mide lecturas rotas y cuánto espera el hilo del stack por el candado. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <sched.h>
#include <pthread.h>
#include <stdatomic.h>

#define CANALES 65536        /* 256 KiB: exagerada a propósito, para que la copia tarde */

typedef struct {                               /* consistente si todos los v[i]     */
    uint32_t ciclo;                            /* son iguales a ciclo               */
    uint32_t v[CANALES];
} imagen_t;

static imagen_t imagen_stack;                  /* solo la toca el hilo del stack    */
static imagen_t compartida;                    /* la única zona que tocan los dos   */
static pthread_mutex_t candado = PTHREAD_MUTEX_INITIALIZER;
static atomic_int terminar;                    /* aviso de fin, del stack a la app  */

static int modo, cpu_stack, cpu_app, ciclos, trabajo_us;
static long long espera_max_ns, tarde_max_ns;  /* los escribe solo el stack         */
static long lecturas, rotas;                   /* los escribe solo la aplicación    */

static long long ahora_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000000000LL + t.tv_nsec;
}

static void fijar_cpu(int cpu)
{
    cpu_set_t m;
    CPU_ZERO(&m);
    CPU_SET(cpu, &m);
    if (pthread_setaffinity_np(pthread_self(), sizeof m, &m) != 0)
        fprintf(stderr, "no se pudo fijar la CPU %d\n", cpu);
}

static void trabajar(void)                     /* simula la lógica de control       */
{
    long long fin = ahora_ns() + trabajo_us * 1000LL;
    while (ahora_ns() < fin)
        ;
}

static void *hilo_stack(void *arg)
{
    (void)arg;
    fijar_cpu(cpu_stack);
    struct timespec prox;
    clock_gettime(CLOCK_MONOTONIC, &prox);
    for (int c = 1; c <= ciclos; c++) {
        prox.tv_nsec += 1000000;                               /* ciclo de 1 ms   */
        if (prox.tv_nsec >= 1000000000) { prox.tv_nsec -= 1000000000; prox.tv_sec++; }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &prox, NULL);
        long long tarde = ahora_ns() - (prox.tv_sec * 1000000000LL + prox.tv_nsec);
        if (tarde > tarde_max_ns) tarde_max_ns = tarde;

        imagen_stack.ciclo = (uint32_t)c;                      /* "llegó la trama"  */
        for (int i = 0; i < CANALES; i++) imagen_stack.v[i] = (uint32_t)c;

        if (modo == 0) {                                       /* sin candado       */
            volatile uint32_t *d = (volatile uint32_t *)&compartida;
            const uint32_t *o = (const uint32_t *)&imagen_stack;
            for (size_t i = 0; i < sizeof(imagen_t) / 4; i++) d[i] = o[i];
        } else {
            long long t0 = ahora_ns();
            pthread_mutex_lock(&candado);                      /* puede esperar     */
            long long espera = ahora_ns() - t0;
            memcpy(&compartida, &imagen_stack, sizeof compartida);
            pthread_mutex_unlock(&candado);
            if (espera > espera_max_ns) espera_max_ns = espera;
        }
    }
    atomic_store(&terminar, 1);
    return NULL;
}

static void *hilo_app(void *arg)
{
    (void)arg;
    fijar_cpu(cpu_app);
    static imagen_t privada;                                   /* la copia propia   */
    struct timespec prox;
    clock_gettime(CLOCK_MONOTONIC, &prox);
    while (!atomic_load(&terminar)) {
        prox.tv_nsec += 1700000;                     /* su ciclo: 1,7 ms (no múltiplo de 1 ms) */
        if (prox.tv_nsec >= 1000000000) { prox.tv_nsec -= 1000000000; prox.tv_sec++; }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &prox, NULL);
        if (modo == 0) {
            const volatile uint32_t *o = (const volatile uint32_t *)&compartida;
            uint32_t *d = (uint32_t *)&privada;
            for (size_t i = 0; i < sizeof(imagen_t) / 4; i++) d[i] = o[i];
            trabajar();
        } else if (modo == 1) {
            pthread_mutex_lock(&candado);
            memcpy(&privada, &compartida, sizeof privada);     /* solo la copia     */
            pthread_mutex_unlock(&candado);
            trabajar();                                        /* fuera del candado */
        } else {
            pthread_mutex_lock(&candado);
            memcpy(&privada, &compartida, sizeof privada);
            trabajar();                                        /* ¡con el candado!  */
            pthread_mutex_unlock(&candado);
        }
        lecturas++;
        for (int i = 0; i < CANALES; i++)
            if (privada.v[i] != privada.ciclo) { rotas++; break; }   /* mezcla vieja/nueva */
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "uso: %s sinlock|intermedio|locklargo [cpu_stack cpu_app ciclos trabajo_us]\n", argv[0]);
        return 1;
    }
    modo       = !strcmp(argv[1], "sinlock") ? 0 : !strcmp(argv[1], "intermedio") ? 1 : 2;
    cpu_stack  = (argc > 2) ? atoi(argv[2]) : 0;
    cpu_app    = (argc > 3) ? atoi(argv[3]) : 1;
    ciclos     = (argc > 4) ? atoi(argv[4]) : 5000;
    trabajo_us = (argc > 5) ? atoi(argv[5]) : 200;

    pthread_t s, a;
    pthread_create(&a, NULL, hilo_app, NULL);
    pthread_create(&s, NULL, hilo_stack, NULL);
    pthread_join(s, NULL);
    pthread_join(a, NULL);
    printf("%-10s lecturas %ld, rotas %ld | stack: espera máx. por el candado %lld us, "
           "despertar más tarde %lld us\n", argv[1], lecturas, rotas,
           espera_max_ns / 1000, tarde_max_ns / 1000);
    return 0;
}

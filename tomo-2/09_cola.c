/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 09_cola.c - una cola de mensajes por copia, y la trampa de pasar punteros */
/* Uso: ./09_cola copia|referencia                                                  */
#include <stdio.h>               /* printf                                          */
#include <string.h>              /* strcmp, memcpy                                  */
#include <time.h>                /* nanosleep                                       */
#include <pthread.h>             /* hilos, mutex, variables de condición            */

#define CAPACIDAD 4              /* lugares de la cola                              */
#define MENSAJES  200            /* cuántos manda el productor                      */

typedef struct { unsigned n; unsigned copia_de_n; } muestra_t;   /* dos campos que deben coincidir */

/* La cola: un anillo de CAPACIDAD elementos de 'tam' bytes, protegido por un mutex. */
typedef struct {
    unsigned char datos[CAPACIDAD][sizeof(muestra_t)];
    size_t tam;                                  /* bytes por elemento              */
    int cabeza, cola, cuenta;                    /* dónde sacar, dónde poner, cuántos hay */
    pthread_mutex_t m;
    pthread_cond_t hay_lugar, hay_dato;          /* para dormir sin gastar CPU      */
} cola_t;

static void cola_init(cola_t *q, size_t tam)
{
    q->tam = tam; q->cabeza = q->cola = q->cuenta = 0;
    pthread_mutex_init(&q->m, NULL);
    pthread_cond_init(&q->hay_lugar, NULL);
    pthread_cond_init(&q->hay_dato, NULL);
}

/* Enviar: COPIA 'tam' bytes dentro de la cola. Si está llena, el emisor se bloquea.  */
static void cola_enviar(cola_t *q, const void *elem)
{
    pthread_mutex_lock(&q->m);
    while (q->cuenta == CAPACIDAD) pthread_cond_wait(&q->hay_lugar, &q->m);
    memcpy(q->datos[q->cola], elem, q->tam);
    q->cola = (q->cola + 1) % CAPACIDAD; q->cuenta++;
    pthread_cond_signal(&q->hay_dato);           /* despertar al receptor, si duerme */
    pthread_mutex_unlock(&q->m);
}

/* Recibir: copia el elemento más viejo fuera. Si está vacía, el receptor se bloquea.  */
static void cola_recibir(cola_t *q, void *elem)
{
    pthread_mutex_lock(&q->m);
    while (q->cuenta == 0) pthread_cond_wait(&q->hay_dato, &q->m);
    memcpy(elem, q->datos[q->cabeza], q->tam);
    q->cabeza = (q->cabeza + 1) % CAPACIDAD; q->cuenta--;
    pthread_cond_signal(&q->hay_lugar);
    pthread_mutex_unlock(&q->m);
}

static cola_t q;
static int por_referencia;
static muestra_t compartida;     /* el ÚNICO búfer que usa el productor en modo referencia */

static void dormir_us(long us) { struct timespec t = { 0, us * 1000 }; nanosleep(&t, NULL); }

static void *productor(void *arg)     /* hace de "interrupción": una muestra cada 100 µs */
{
    (void)arg;
    for (unsigned i = 1; i <= MENSAJES; i++) {
        if (por_referencia) {
            compartida.n = i;                       /* reescribe el mismo búfer...     */
            dormir_us(1);                           /* (entre un campo y el otro)      */
            compartida.copia_de_n = i;
            muestra_t *p = &compartida;
            cola_enviar(&q, &p);                    /* ...y manda su DIRECCIÓN         */
        } else {
            muestra_t m = { i, i };                 /* variable local: muere en el ciclo */
            cola_enviar(&q, &m);                    /* se manda el CONTENIDO           */
        }
        dormir_us(100);
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    por_referencia = argc > 1 && strcmp(argv[1], "referencia") == 0;
    cola_init(&q, por_referencia ? sizeof(muestra_t *) : sizeof(muestra_t));

    pthread_t h;
    pthread_create(&h, NULL, productor, NULL);

    unsigned esperado = 1, saltados = 0, rotos = 0;
    for (int k = 0; k < MENSAJES; k++) {
        muestra_t m;
        if (por_referencia) { muestra_t *p; cola_recibir(&q, &p); dormir_us(300); m = *p; }
        else                {               cola_recibir(&q, &m); dormir_us(300); }
        /* dormir_us(300) simula un consumidor más lento que el productor */
        if (m.n != m.copia_de_n) rotos++;           /* los dos campos no coinciden      */
        if (m.n != esperado)     saltados++;        /* no es el mensaje que tocaba      */
        esperado = m.n + 1;
    }
    pthread_join(h, NULL);
    printf("modo %-10s  recibidos %d  fuera de orden o repetidos %u  incoherentes %u\n",
           por_referencia ? "referencia" : "copia", MENSAJES, saltados, rotos);
    return 0;
}

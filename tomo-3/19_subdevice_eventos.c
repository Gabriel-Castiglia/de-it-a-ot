/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 19_subdevice_eventos.c - el esqueleto de una aplicación de SubDevice
   sobre una API multiprotocolo genérica (sección 4.4). La "pila" está simulada
   con un hilo que hace de red: cada 1 ms deja salidas nuevas y llama a la función
   de aviso de la aplicación; cada 40 ms pide una lectura acíclica.
   Uso: ./19_subdevice_eventos        avisos cortos (lo correcto)
        ./19_subdevice_eventos -l     el aviso de salidas hace el trabajo él mismo (la trampa) */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>

/* ===== Lado de la "pila" (lo que en un producto real viene compilado) ===== */
typedef void (*aviso_t)(void);
static aviso_t aviso_salidas, aviso_lectura;
static uint8_t red_salidas[4], red_entradas[4];      /* la DPRAM, vista desde la pila */
static pthread_mutex_t m_red = PTHREAD_MUTEX_INITIALIZER;
static atomic_int corriendo = 1;
static long ciclos_red = 0, ciclos_tarde = 0;

static long ahora_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000000L + t.tv_nsec / 1000;
}
static void dormir_us(long us)
{
    struct timespec t = { us / 1000000, (us % 1000000) * 1000 };
    nanosleep(&t, NULL);
}

static void *hilo_red(void *arg)           /* simula la red: un ciclo de 1 ms        */
{
    (void)arg;
    long proximo = ahora_us();
    while (corriendo) {
        proximo += 1000;
        pthread_mutex_lock(&m_red);
        red_salidas[0]++;                    /* llegaron salidas nuevas del MainDevice */
        pthread_mutex_unlock(&m_red);
        aviso_salidas();                     /* la pila avisa a la aplicación          */
        if (++ciclos_red % 40 == 0) aviso_lectura();
        long espera = proximo - ahora_us();
        if (espera < 0) ciclos_tarde++;      /* el aviso tardó más que un ciclo        */
        else dormir_us(espera);
    }
    return NULL;
}
/* Las funciones de la API: registrar, leer salidas, escribir entradas. */
static void api_registrar(aviso_t s, aviso_t l) { aviso_salidas = s; aviso_lectura = l; }
static void api_leer_salidas(uint8_t *d)
{
    pthread_mutex_lock(&m_red); memcpy(d, red_salidas, 4); pthread_mutex_unlock(&m_red);
}
static void api_escribir_entradas(const uint8_t *d)
{
    pthread_mutex_lock(&m_red); memcpy(red_entradas, d, 4); pthread_mutex_unlock(&m_red);
}

/* ===== Lado de la aplicación (lo único que se escribe) ===== */
enum { EV_SALIDAS = 1, EV_LECTURA = 2 };
static unsigned eventos = 0;                 /* bits de eventos pendientes             */
static pthread_mutex_t m_ev = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  c_ev = PTHREAD_COND_INITIALIZER;
static long avisos_salidas = 0, atendidos_salidas = 0, lecturas = 0;
static int modo_lento = 0;

static void publicar(unsigned ev)            /* lo único que hace un aviso: anotar y despertar */
{
    pthread_mutex_lock(&m_ev);
    eventos |= ev;                           /* si ya estaba anotado, se fusiona       */
    pthread_cond_signal(&c_ev);
    pthread_mutex_unlock(&m_ev);
}
static void trabajo_de_aplicacion(void)      /* leer salidas, calcular, escribir entradas */
{
    uint8_t sal[4], ent[4];
    api_leer_salidas(sal);
    for (int i = 0; i < 4; i++) ent[i] = (uint8_t)(sal[i] + 1);   /* "lógica": eco + 1 */
    dormir_us(1500);                         /* un cálculo de 1,5 ms, en los dos modos */
    api_escribir_entradas(ent);
    atendidos_salidas++;
}
static void aviso_de_salidas(void)
{
    avisos_salidas++;
    if (modo_lento) trabajo_de_aplicacion(); /* LA TRAMPA: trabajar dentro del aviso   */
    else publicar(EV_SALIDAS);
}
static void aviso_de_lectura(void) { publicar(EV_LECTURA); }

int main(int argc, char **argv)
{
    modo_lento = argc > 1 && !strcmp(argv[1], "-l");
    api_registrar(aviso_de_salidas, aviso_de_lectura);   /* 1. inicializar y registrar */
    pthread_t red;
    pthread_create(&red, NULL, hilo_red, NULL);          /* 2. la pila queda en línea  */
    long fin = ahora_us() + 500000;                      /* medio segundo de prueba    */
    while (ahora_us() < fin) {                           /* 3. lazo principal          */
        pthread_mutex_lock(&m_ev);
        while (!eventos && ahora_us() < fin) {           /* esperar un evento (o 10 ms) */
            struct timespec t; clock_gettime(CLOCK_REALTIME, &t);
            t.tv_nsec += 10000000; if (t.tv_nsec >= 1000000000) { t.tv_sec++; t.tv_nsec -= 1000000000; }
            pthread_cond_timedwait(&c_ev, &m_ev, &t);
        }
        unsigned ev = eventos; eventos = 0;              /* tomar todos los pendientes  */
        pthread_mutex_unlock(&m_ev);
        if (ev & EV_SALIDAS) trabajo_de_aplicacion();
        if (ev & EV_LECTURA) lecturas++;                 /* aquí se contestaría el pedido */
    }
    corriendo = 0;
    pthread_join(red, NULL);
    printf("modo %s\n", modo_lento ? "trabajo dentro del aviso" : "aviso corto + lazo principal");
    printf("ciclos de red %ld, ciclos que la red empezó tarde %ld\n", ciclos_red, ciclos_tarde);
    printf("avisos de salidas %ld, veces que la aplicación calculó %ld, lecturas atendidas %ld\n",
           avisos_salidas, atendidos_salidas, lecturas);
    return 0;
}

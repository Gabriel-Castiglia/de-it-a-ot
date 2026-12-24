/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 20_maindevice_sim.c - el contrato entre un MainDevice y su aplicación,
   reducido a lo esencial (sección 5.4). No habla con ninguna red: simula un ciclo
   de 1 ms en el que "llegan" entradas (un contador) y "salen" las salidas que dejó
   la aplicación. Carga la aplicación con dlopen y busca sus puntos de entrada por
   nombre con dlsym. Se compila en dos versiones:
     gcc -rdynamic -DVERSION_MD=1 ... : conoce app_init, app_ciclo y app_fin
     gcc -rdynamic -DVERSION_MD=2 ... : conoce además app_inicio_ciclo (opcional)
   Uso: ./md_vN <aplicacion.so> [ciclos]                                          */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>       /* memcpy                                                  */
#include <time.h>
#include <dlfcn.h>        /* dlopen, dlsym, dlerror                                  */

#ifndef VERSION_MD
#define VERSION_MD 2
#endif

/* La imagen de proceso: lo que la aplicación lee (entradas) y escribe (salidas).
   El MainDevice la ofrece con una función exportada (por eso se enlaza con -rdynamic). */
struct imagen { volatile uint32_t entradas, salidas; };
static struct imagen img;
struct imagen *md_imagen(void) { return &img; }

typedef int  (*fn_int)(void);
typedef void (*fn_void)(void);
static void llamar(fn_void f) { if (f) f(); }      /* el "trampolín": si no está, no llama */

/* dlsym devuelve void *; C estándar no define su conversión a puntero a función (POSIX sí
   la garantiza): copiar los bytes la evita y no da avisos con -Wpedantic. */
static fn_void buscar(void *h, const char *nombre)
{
    void *p = dlsym(h, nombre);
    fn_void f;
    memcpy(&f, &p, sizeof f);
    return f;                                       /* NULL si el nombre no está      */
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "uso: %s <aplicacion.so> [ciclos]\n", argv[0]); return 2; }
    long ciclos = argc > 2 ? atol(argv[2]) : 1000;

    /* RTLD_NOW: resolver todos los símbolos ya, para que un faltante falle aquí, no a mitad de la corrida. */
    void *h = dlopen(argv[1], RTLD_NOW);
    if (!h) { fprintf(stderr, "no se pudo cargar la aplicación: %s\n", dlerror()); return 1; }

    fn_int  app_init  = (fn_int)buscar(h, "app_init");         /* obligatorio */
    fn_void app_ciclo = buscar(h, "app_ciclo");
    fn_void app_fin   = buscar(h, "app_fin");
    fn_void app_inicio_ciclo = NULL;
#if VERSION_MD >= 2
    app_inicio_ciclo = buscar(h, "app_inicio_ciclo");          /* nuevo en la versión 2 */
#endif
    printf("MainDevice v%d, aplicación %s: init %s, ciclo %s, fin %s, inicio_ciclo %s\n",
           VERSION_MD, argv[1], app_init ? "sí" : "no", app_ciclo ? "sí" : "no",
           app_fin ? "sí" : "no", app_inicio_ciclo ? "sí" : "no");
    if (!app_init || app_init() != 0) { fprintf(stderr, "app_init falta o falló\n"); return 1; }

    struct timespec prox;
    clock_gettime(CLOCK_MONOTONIC, &prox);
    uint32_t ultima = 0;
    long cambios = 0, sin_cambio = 0, max_sin_cambio = 0;
    for (long c = 1; c <= ciclos; c++) {
        prox.tv_nsec += 1000000;                            /* ciclo de 1 ms, absoluto */
        if (prox.tv_nsec >= 1000000000) { prox.tv_nsec -= 1000000000; prox.tv_sec++; }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &prox, NULL);

        img.entradas = (uint32_t)c;                         /* "volvió la trama"       */
        llamar(app_inicio_ciclo);                           /* solo la versión 2       */
        llamar(app_ciclo);
        if (img.salidas != ultima) { cambios++; ultima = img.salidas; sin_cambio = 0; }   /* "sale la trama" */
        else if (++sin_cambio > max_sin_cambio) max_sin_cambio = sin_cambio;
    }
    llamar(app_fin);
    printf("  %ld ciclos; las salidas cambiaron %ld veces; racha máxima sin cambio: %ld ciclos; "
           "última salida %u con entrada %u\n", ciclos, cambios, max_sin_cambio,
           (unsigned)img.salidas, (unsigned)img.entradas);
    dlclose(h);
    return 0;
}

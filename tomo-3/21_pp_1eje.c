/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 21_pp_1eje.c - Aplicación de posición por perfil (PP) para un eje, contra el servo simulado.
 * Capítulo 6, sección 6.5.
 *   gcc -std=c11 -Wall -Wextra -O2 21_pp_1eje.c -o 21_pp_1eje -lm
 *   ./21_pp_1eje             la aplicación correcta
 *   ./21_pp_1eje ingenua     sin "armar" el bit 10: cree que llega antes de salir
 *   ./21_pp_1eje no-llega    límite de viaje corto y 0x605A = 6: para, y el drive no suelta
 *   ./21_pp_1eje sin-datos   el drive deja de informar en pleno movimiento
 * app_ciclo() tiene la forma de la función de ciclo de una aplicación real: el MainDevice la
 * llama cada 250 µs; dentro no hay bucles ni esperas, solo una cadena de if que escribe las
 * salidas y vuelve. ayudante() hace el papel del hilo auxiliar que manda los SDO (aquí se lo
 * llama cada 20 ms desde el mismo lazo, para que la corrida sea reproducible).
 * Habilitar, mover y borrar una falla son tres órdenes de una persona, y ninguna trae a otra. Es
 * la lógica de la aplicación, probada contra un simulador: no reemplaza a la parada de emergencia.
 */
#include <stdlib.h>
#include <string.h>
#include "21_app_comun.h"

typedef struct { int fase; int32_t mrev; } punto;
static const punto PUNTOS[] = { {0, 250}, {0, 0}, {0, -250}, {0, 0},     /* fase 0: suave   */
                                {1, 1000}, {1, -1000}, {1, 0} };         /* fase 1: rápida  */
#define NPUNTOS (int)(sizeof PUNTOS / sizeof PUNTOS[0])
static const uint32_t FASE_VEL[]  = { 400, 1200 };    /* mrev/s   */
static const uint32_t FASE_ACEL[] = { 2000, 6000 };   /* mrev/s^2, al subir y al bajar */
#define LIMITE_MREV 3000                              /* primeras pruebas: nadie va a más de 3 vueltas */

/* Las "notas" entre el ciclo y el ayudante (sección 6.5): cada variable tiene un solo escritor
 * por sentido, por eso no hace falta un mutex. */
static volatile int g_fase_pedida = -1, g_fase_aplicada = -1, g_pedido_pendiente = 0;
static int g_ingenua;
static long g_limite_viaje = MS(3000);

/* AQUÍ IRÍA LA ORDEN DEL OPERADOR: un botón o una pantalla. En la simulación, cada orden llega en
 * un ciclo fijo. Con un motor real no se escriben ciclos aquí: el eje se movería solo. */
typedef enum { NINGUNA, HABILITAR, MOVER, RESET } orden;
static orden orden_operador(void)
{
    static const struct { long ciclo; orden o; } GUION[] = {
        {5, HABILITAR}, {400, MOVER},                         /* el arranque                 */
        {19000, RESET}, {23000, HABILITAR}, {27000, MOVER} }; /* después de la falla simulada */
    for (size_t k = 0; k < sizeof GUION / sizeof GUION[0]; k++)
        if (GUION[k].ciclo == g_ciclo) return GUION[k].o;
    return NINGUNA;
}

/* Lo que está permitido ahora: 0 = nada, 1 = tener torque, 2 = moverse. Solo sube con una orden. */
static int g_permiso, g_parando;
static freno g_freno;

static void parar(drive_sim *d, const char *motivo)   /* frena con rampa y vuelve a esperar órdenes */
{
    LOG("%s: parada rápida\n", motivo);
    g_permiso = 0; g_parando = 1; g_freno = (freno){0}; d->cw = CW_QUICK_STOP;
}

static void ayudante(drive_sim *d)            /* el hilo auxiliar: puede tardar lo que quiera */
{
    if (!g_pedido_pendiente) return;
    int f = g_fase_pedida;
    uint32_t r1 = drive_sdo_escribir(d, OD_VEL_PERFIL,  0, MREV(FASE_VEL[f]),  4);
    uint32_t r2 = drive_sdo_escribir(d, OD_ACEL_PERFIL, 0, MREV(FASE_ACEL[f]), 4);
    uint32_t r3 = drive_sdo_escribir(d, OD_DECEL_PERFIL, 0, MREV(FASE_ACEL[f]), 4);   /* la de frenar */
    if (r1 == 0 && r2 == 0 && r3 == 0) g_fase_aplicada = f;   /* solo si las tres entraron */
    LOG("ayudante: fase %d -> 0x6081 = %u, 0x6083 = %u unidades\n", f,
        (unsigned)MREV(FASE_VEL[f]), (unsigned)MREV(FASE_ACEL[f]));
    g_pedido_pendiente = 0;                           /* atendido, haya salido bien o mal */
}

static void app_ciclo(drive_sim *d)
{
    static int st, mov, i, en_falla, armado, hay_origen, hubo_datos;
    static int32_t origen;                        /* la posición al habilitar por primera vez */
    static long asentar, arranque_falta, acuse_falta, viaje_falta, pausa, t_salida;
    uint16_t sw = d->sw;
    int32_t pos = d->pos_real;
    orden o = orden_operador();

    if (sw == 0) {                                /* 1. sin datos válidos                */
        if (!hubo_datos) return;                  /*    todavía no llegó ninguno         */
        if (!g_parando) parar(d, "el drive dejó de informar");   /* llegaban y se cortaron  */
        g_permiso = 0; d->cw = CW_QUICK_STOP;
        return;
    }
    hubo_datos = 1;
    d->modo = MODO_PP;                            /* 2. el modo, en cada ciclo           */

    if (sw & SW_FALLA) {                          /* 3. falla: anotar y esperar la orden  */
        if (!en_falla) LOG("FALLA: sw 0x%04X, 0x603F = 0x%04X, pos %d\n", sw, d->cod_error, pos);
        en_falla = 1; g_permiso = g_parando = 0;
        if (o == RESET) LOG("orden: reset de la falla\n");
        d->cw = (sw & 0x004F) == 0x000F ? CW_QUICK_STOP          /* todavía frena por la falla  */
              : (o == RESET) ? CW_FAULT_RESET : CW_DESHABILITAR_TENSION;   /* un pulso por orden */
        d->destino = pos;
        return;
    }
    if (en_falla) { LOG("falla borrada: el eje sigue sin habilitar\n"); en_falla = 0; }
    if (g_permiso == 0) {                         /* 4. sin permiso: frenar y, quieto, sin torque */
        d->destino = pos; st = 0; mov = 0;
        if (!frenar(d, &g_freno)) return;
        if (g_parando) { LOG("sin torque, pos %d: espera la orden de habilitar\n", pos); g_parando = 0; }
        if (o != HABILITAR) return;
        LOG("orden: habilitar\n"); g_permiso = 1; arranque_falta = MS(1000);
    }
    if (st < 3) {                                 /* 5. arranque CiA 402, con tiempo límite */
        if (arrancar(d, &st, MODO_PP)) {
            if (!hay_origen) { origen = pos; hay_origen = 1; }
            LOG("Operation enabled en PP, pos %d (origen %d)\n", pos, origen);
            asentar = MS(150);
        } else if (--arranque_falta <= 0) parar(d, "no se habilitó en 1 s");
        return;
    }
    /* 6. dejó de estar habilitado sin que se lo pidieran */
    if ((sw & 0x006F) != 0x0027) { parar(d, "se deshabilitó solo (STO, potencia)"); return; }
    if (o == MOVER && g_permiso == 1) { LOG("orden: mover\n"); g_permiso = 2; }
    /* 7. recién habilitado, sin orden de mover o ya terminado: quieto, con torque */
    if (asentar > 0) { asentar--; d->cw = CW_ENABLE_OPERATION; d->destino = pos; return; }
    if (g_permiso < 2 || i >= NPUNTOS) { d->cw = CW_ENABLE_OPERATION; return; }

    int32_t destino = origen + MREV(PUNTOS[i].mrev);
    switch (mov) {                                /* 8. el movimiento                     */
    case 0:
        if (abs(PUNTOS[i].mrev) > LIMITE_MREV) {  /* a más de ±3 vueltas del origen: se salta  */
            LOG("destino %d mrev fuera de rango: se salta\n", PUNTOS[i].mrev);
            d->cw = CW_ENABLE_OPERATION; i++; return;
        }
        /* pedir el perfil de la fase, si hace falta */
        if (g_fase_aplicada != PUNTOS[i].fase) {
            if (!g_pedido_pendiente) { g_fase_pedida = PUNTOS[i].fase; g_pedido_pendiente = 1; }
            d->cw = CW_ENABLE_OPERATION;          /* mientras, quieto donde está */
            return;
        }
        if (abs(destino - pos) <= MREV(1)) { mov = 3; pausa = MS(400); break; }  /* ya está ahí */
        d->destino = destino;                     /* destino y bit 4 en la MISMA llamada */
        d->cw = CW_ENABLE_OPERATION | CW_BIT_NUEVO_DESTINO | CW_BIT_CAMBIO_YA;   /* 0x003F */
        acuse_falta = MS(100); t_salida = g_ciclo; mov = 1;
        break;
    case 1:                                       /* bit 4 arriba hasta ver el acuse (bit 12) */
        d->destino = destino; d->cw = 0x003F;
        if ((sw & SW_BIT12) || --acuse_falta <= 0) {
            if (!(sw & SW_BIT12)) LOG("aviso: el drive no mostró el bit 12\n");
            viaje_falta = g_limite_viaje; armado = g_ingenua; mov = 2;
        }
        break;
    case 2:                                       /* bit 4 abajo; esperar la llegada (bit 10) */
        d->destino = destino; d->cw = CW_ENABLE_OPERATION;
        if (!(sw & SW_LLEGO)) armado = 1;         /* primero ver el bit 10 en 0 */
        if (armado && (sw & SW_LLEGO)) {
            LOG("llegó a %5d mrev (pos %6d) en %ld ciclos\n",
                PUNTOS[i].mrev, pos - origen, g_ciclo - t_salida);
            mov = 3; pausa = MS(400);
        } else if (--viaje_falta <= 0) parar(d, "no llegó a tiempo");
        break;
    case 3:                                       /* pausa en el destino */
        d->destino = destino; d->cw = CW_ENABLE_OPERATION;
        if (--pausa <= 0) { i++; mov = 0; }
        break;
    }
}

int main(int argc, char **argv)
{
    drive_sim d;
    drive_iniciar(&d, CICLO_US / 1e6, 12345);     /* el eje arranca en 12345, no en 0 */
    g_ingenua = (argc > 1 && strcmp(argv[1], "ingenua") == 0);
    if (argc == 1) d.falla_en_ciclo = 15000;      /* una falla a los 3,75 s */
    if (argc > 1 && strcmp(argv[1], "no-llega") == 0) { g_limite_viaje = MS(300); d.opcion_qs = 6; }
    if (argc > 1 && strcmp(argv[1], "sin-datos") == 0) d.mudo_en_ciclo = 2000;
    for (g_ciclo = 0; g_ciclo < 56000; g_ciclo++) {   /* 14 s */
        app_ciclo(&d);                            /* la aplicación escribe la RxPDO   */
        drive_ciclo(&d);                          /* la trama: el drive la procesa     */
        if (g_ciclo % MS(20) == 0) ayudante(&d);  /* el hilo auxiliar, cada 20 ms      */
    }
    LOG("fin: sw 0x%04X, pos %d\n", d.sw, d.pos_real);
    return 0;
}

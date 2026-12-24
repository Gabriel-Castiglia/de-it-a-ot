/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 21_drive_sim.h - Un servo CiA 402 SIMULADO, para probar aplicaciones sin motor ni bus.
 * Capítulo 6. Imita lo que hace un drive real en cada ciclo: la máquina de estados, el
 * cambio de modo con demora, el acuse del destino en PP, la rampa que arma el drive en PP,
 * el seguimiento de la consigna en CSP, la búsqueda de origen, la parada rápida y las fallas. No
 * modela la mecánica (inercia, lazo de corriente): la posición sigue a la consigna ideal.
 * La aplicación escribe los campos "RxPDO" y lee los "TxPDO", como en la imagen de proceso.
 */
#ifndef DRIVE_SIM_H
#define DRIVE_SIM_H
#include <math.h>
#include <stdint.h>
#include "21_cia402.h"

typedef struct {
    /* RxPDO: lo que la aplicación escribe en cada ciclo */
    uint16_t cw;          /* 0x6040 */
    int8_t   modo;        /* 0x6060 */
    int32_t  destino;     /* 0x607A, unidades de usuario */
    /* TxPDO: lo que la aplicación lee en cada ciclo */
    uint16_t sw;          /* 0x6041 */
    int8_t   modo_en_uso; /* 0x6061 */
    int32_t  pos_real;    /* 0x6064 */
    int32_t  error_seg;   /* 0x60F4 */
    uint16_t cod_error;   /* 0x603F */
    /* Parámetros que la aplicación cambia por SDO */
    uint32_t vel_perfil, acel_perfil, ventana_seg, vel_max;  /* 0x6081 0x6083 0x6065 0x6080 */
    uint32_t decel_perfil, acel_parada;                       /* 0x6084 0x6085 */
    int16_t  metodo_homing;                                   /* 0x6098 */
    int16_t  opcion_qs;              /* 0x605A: 2 = frena y suelta; 6 = frena y sigue con torque */
    /* Estado interno del drive (la aplicación no lo ve) */
    cia402_estado est;
    uint16_t cw_previa;
    int      espera_modo;            /* ciclos que faltan para que el modo pedido se aplique */
    double   pos, vel;               /* posición y velocidad reales */
    double   destino_pp;             /* el destino que el drive tomó en PP */
    int      pp_en_marcha, arranque_pp, acuse;
    int      homing;                 /* 0 nada, 1 buscando, 2 hecho */
    double   pulso_z;                /* dónde está la referencia física del homing */
    int      latencia_acuse;         /* ciclos entre ver el bit 4 y empezar a moverse */
    int      sin_datos;              /* ciclos iniciales con TxPDO en cero (Safe-Op) */
    long     ciclo, falla_en_ciclo;  /* falla_en_ciclo > 0: inyecta una falla en ese ciclo */
    long     mudo_en_ciclo;          /* > 0: desde ese ciclo no informa ni recibe (salió de Op) */
    double   dt;                     /* ciclo, en segundos */
} drive_sim;

static inline void drive_iniciar(drive_sim *d, double dt, double pos_inicial)
{
    *d = (drive_sim){0};
    d->est = SWITCH_ON_DISABLED;     /* así arranca un drive después de Init -> Op */
    d->dt = dt;
    d->pos = pos_inicial;            /* donde quedó el eje: no tiene por qué ser 0 */
    d->vel_perfil = 1000; d->acel_perfil = d->decel_perfil = 10000; d->ventana_seg = 2000;
    d->acel_parada = 80000;          /* la rampa de la parada rápida, 0x6085 */
    d->opcion_qs = 2;                /* el valor de fábrica que da CiA 402 */
    d->vel_max = 100000;             /* el techo de 0x6080, en unidades/s para simplificar */
    d->latencia_acuse = 8;           /* 2 ms entre el acuse y el arranque */
    d->sin_datos = 4;
    d->pulso_z = -3000;
}

/* SDO de escritura. Devuelve 0 o el código de aborto, como un drive real. */
static inline uint32_t drive_sdo_escribir(drive_sim *d, uint16_t idx, uint8_t sub,
                                          int64_t valor, int bytes)
{
    (void)sub;
    switch (idx) {
    case OD_VEL_PERFIL: case OD_ACEL_PERFIL: case OD_VENTANA_SEG: case OD_ACEL_PARADA:
    case OD_DECEL_PERFIL:
        if (bytes != 4) return 0x06070010;            /* el largo no coincide con el tipo */
        if (idx == OD_DECEL_PERFIL) d->decel_perfil = (uint32_t)valor;
        if (idx == OD_VEL_PERFIL)  d->vel_perfil  = (uint32_t)valor;
        if (idx == OD_ACEL_PERFIL) d->acel_perfil = (uint32_t)valor;
        if (idx == OD_VENTANA_SEG) d->ventana_seg = (uint32_t)valor;
        if (idx == OD_ACEL_PARADA) d->acel_parada = (uint32_t)valor;
        return 0;
    case OD_OPCION_QS:
        if (bytes != 2) return 0x06070010;
        if (valor != 2 && valor != 6) return 0x06090030;   /* los dos que imita el simulador */
        d->opcion_qs = (int16_t)valor; return 0;
    case OD_METODO_HOMING:
        /* Imita un firmware real: la norma y el ESI dicen 1 byte, el drive exige 2 (sección 6.8). */
        if (bytes != 2) return 0x06090030;            /* "valor fuera de rango" */
        d->metodo_homing = (int16_t)valor;
        return 0;
    case OD_MODO:
        if (bytes != 1) return 0x06070010;
        d->modo = (int8_t)valor; return 0;
    }
    return 0x06020000;                                /* el objeto no existe */
}

static inline void drive_falla(drive_sim *d, uint16_t codigo)
{
    d->est = FAULT; d->cod_error = codigo;
    d->vel = 0; d->pp_en_marcha = 0; d->homing = 0;   /* frenado ideal, y sin torque     */
}

/* Un ciclo del drive: recibe la RxPDO, avanza, y deja lista la TxPDO. */
static inline void drive_ciclo(drive_sim *d)
{
    d->ciclo++;
    int mudo = d->mudo_en_ciclo && d->ciclo >= d->mudo_en_ciclo;
    uint16_t cw = mudo ? CW_QUICK_STOP : d->cw;       /* sin red frena solo, como con 0x6007 = 3 */
    int flanco4 = (cw & 0x0010) && !(d->cw_previa & 0x0010);
    int flanco7 = (cw & 0x0080) && !(d->cw_previa & 0x0080);
    d->cw_previa = cw;

    if (d->falla_en_ciclo && d->ciclo == d->falla_en_ciclo && d->est == OPERATION_ENABLED)
        drive_falla(d, 0x2310);                       /* "sobrecorriente continua" */

    /* La máquina de estados: cada comando se reconoce por una máscara de la norma. */
    cia402_estado antes = d->est;
    switch (d->est) {
    case SWITCH_ON_DISABLED:
        if ((cw & 0x87) == 0x06)      d->est = READY_TO_SWITCH_ON;   /* Shutdown            */
        break;
    case READY_TO_SWITCH_ON:
        if ((cw & 0x8F) == 0x07)      d->est = SWITCHED_ON;          /* Switch on           */
        else if (!(cw & 0x80) && (cw & 0x06) != 0x06) d->est = SWITCH_ON_DISABLED;  /* 0x0000 o 0x0002 */
        break;
    case SWITCHED_ON:
        if ((cw & 0x8F) == 0x0F)      d->est = OPERATION_ENABLED;    /* Enable operation    */
        else if ((cw & 0x87) == 0x06) d->est = READY_TO_SWITCH_ON;
        else if (!(cw & 0x80) && (cw & 0x06) != 0x06) d->est = SWITCH_ON_DISABLED;  /* igual */
        break;
    case OPERATION_ENABLED:
        if ((cw & 0x8F) == 0x07)      d->est = SWITCHED_ON;          /* Disable operation   */
        else if ((cw & 0x87) == 0x06) d->est = READY_TO_SWITCH_ON;
        else if ((cw & 0x82) == 0x00) d->est = SWITCH_ON_DISABLED;
        else if ((cw & 0x86) == 0x02) d->est = QUICK_STOP_ACTIVE;    /* Quick stop          */
        break;
    case QUICK_STOP_ACTIVE:
        if ((cw & 0x82) == 0x00)      d->est = SWITCH_ON_DISABLED;
        break;
    case FAULT:
        if (flanco7) { d->est = SWITCH_ON_DISABLED; d->cod_error = 0; }  /* solo el FLANCO */
        break;
    default:
        break;
    }
    if (d->est == OPERATION_ENABLED && antes != OPERATION_ENABLED) {
        d->destino_pp = d->pos;                       /* en PP, se queda donde está */
        d->pp_en_marcha = 0; d->vel = 0; d->homing = 0;
    }

    /* El modo pedido se aplica unos ciclos después: hasta entonces manda el viejo. */
    if (d->modo != d->modo_en_uso) {
        if (d->espera_modo == 0) d->espera_modo = 3;
        else if (--d->espera_modo == 0) {
            d->modo_en_uso = d->modo; d->pp_en_marcha = 0; d->homing = 0; d->vel = 0;
            d->destino_pp = d->pos;
        }
    }

    int habilitado = (d->est == OPERATION_ENABLED);
    if (habilitado && d->modo_en_uso == MODO_PP) {
        if (flanco4) {                                /* toma el destino del ciclo del FLANCO */
            d->acuse = 1; d->destino_pp = d->destino; d->arranque_pp = d->latencia_acuse;
        }
        if (!(cw & 0x0010)) d->acuse = 0;             /* el acuse baja cuando baja el bit 4 */
        if (d->arranque_pp > 0 && --d->arranque_pp == 0) d->pp_en_marcha = 1;  /* arranca después */
        if (d->pp_en_marcha) {                        /* la rampa trapezoidal la arma el drive */
            double v_max = d->vel_perfil < d->vel_max ? d->vel_perfil : d->vel_max; /* 0x6080 recorta */
            double falta = d->destino_pp - d->pos, s = falta >= 0 ? 1.0 : -1.0;
            double v_obj = s * fmin(v_max, sqrt(2.0 * d->decel_perfil * fabs(falta)));  /* frenado: 0x6084 */
            double a = s * d->vel >= 0 && fabs(v_obj) > fabs(d->vel) ? d->acel_perfil : d->decel_perfil;
            if (d->vel < v_obj) d->vel = fmin(d->vel + a * d->dt, v_obj);  /* acelerar... */
            else                d->vel = fmax(d->vel - a * d->dt, v_obj);  /* ...o frenar */
            double paso = d->vel * d->dt;
            if (fabs(paso) >= fabs(falta) || fabs(falta) < 0.5) {         /* llegó */
                d->pos = d->destino_pp; d->vel = 0; d->pp_en_marcha = 0;
            } else
                d->pos += paso;
        }
    } else if (habilitado && d->modo_en_uso == MODO_CSP) {
        double error = d->destino - d->pos;           /* la posición quedó en la consigna anterior */
        if (fabs(error) > d->ventana_seg) drive_falla(d, 0x8611);  /* "error de seguimiento" */
        else { d->vel = error / d->dt; d->pos = d->destino; }
    } else if (habilitado && d->modo_en_uso == MODO_HM) {
        if (flanco4 && d->homing == 0) d->homing = 1;
        if (d->homing == 1) {                         /* gira en negativo hasta el pulso Z */
            d->vel = -20000.0; d->pos += d->vel * d->dt;
            if (d->pos <= d->pulso_z) { d->pos = 0; d->vel = 0; d->homing = 2; }  /* ahí define el cero */
        }
    }

    /* La parada rápida frena con 0x6085. Ya quieto, con 0x605A = 2 saca el torque; con 6 lo deja. */
    if (d->est == QUICK_STOP_ACTIVE) {
        double dv = d->acel_parada * d->dt;
        d->vel = fabs(d->vel) <= dv ? 0 : d->vel - (d->vel > 0 ? dv : -dv);
        d->pos += d->vel * d->dt;
        if (d->vel == 0 && d->opcion_qs == 2) d->est = SWITCH_ON_DISABLED;
    } else if (d->est != OPERATION_ENABLED) d->vel = 0;   /* sin torque: el simulador lo deja quieto */

    /* La TxPDO. Los bits 4 (tensión) y 9 (remoto) quedan en 1, como en un drive real.      */
    static const uint16_t base[] = { 0x0000, 0x0040, 0x0021, 0x0023, 0x0027, 0x0007, 0x000F, 0x0008, 0 };
    uint16_t sw = base[d->est] | 0x0010 | SW_REMOTO;
    if (d->est == OPERATION_ENABLED && d->modo_en_uso == MODO_PP) {
        if (!d->pp_en_marcha) sw |= SW_LLEGO;         /* sigue en 1 hasta que arranca */
        if (d->acuse) sw |= SW_BIT12;
    } else if (d->est == OPERATION_ENABLED && d->modo_en_uso == MODO_HM) {
        if (d->homing == 2) sw |= SW_LLEGO | SW_BIT12;
    } else if (d->est == OPERATION_ENABLED && d->modo_en_uso == MODO_CSP) {
        sw |= SW_BIT12;                               /* CSP: "sigo la consigna" */
    }
    d->sw = d->sin_datos > 0 || mudo ? 0 : sw;        /* sin datos válidos, la TxPDO queda en 0 */
    if (d->sin_datos > 0) d->sin_datos--;
    d->pos_real = (int32_t)lround(d->pos);
    d->error_seg = d->destino - d->pos_real;          /* simplificado: 0x60F4 es 0x6062 - 0x6064 */
}
#endif

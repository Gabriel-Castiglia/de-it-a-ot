/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* 21_cia402.h - Constantes de CiA 402 y decodificación de la palabra de estado.
 * Capítulo 6. Sin dependencias: lo usan 21_estados.c y el simulador de servo.
 */
#ifndef CIA402_H
#define CIA402_H
#include <stdint.h>

/* Objetos del perfil que se usan en el capítulo (índice; el subíndice es 0 salvo que se diga). */
#define OD_CODIGO_ERROR     0x603F   /* U16, entrada: código de la última falla              */
#define OD_PALABRA_CONTROL  0x6040   /* U16, salida: los comandos                            */
#define OD_PALABRA_ESTADO   0x6041   /* U16, entrada: el estado y los avisos                 */
#define OD_MODO             0x6060   /* S8,  salida: el modo pedido                          */
#define OD_MODO_EN_USO      0x6061   /* S8,  entrada: el modo que el drive tiene de verdad   */
#define OD_POS_REAL         0x6064   /* S32, entrada: dónde está, en unidades de usuario     */
#define OD_VENTANA_SEG      0x6065   /* U32: error de seguimiento tolerado                   */
#define OD_POS_DESTINO      0x607A   /* S32, salida: adónde ir                               */
#define OD_OPCION_QS        0x605A   /* S16: cómo frena y dónde termina la parada rápida */
#define OD_VEL_PERFIL       0x6081   /* U32: velocidad de crucero en PP (unidades/s)         */
#define OD_ACEL_PERFIL      0x6083   /* U32: aceleración en PP (unidades/s^2)                */
#define OD_DECEL_PERFIL     0x6084   /* U32: desaceleración en PP (unidades/s^2)             */
#define OD_ACEL_PARADA      0x6085   /* U32: desaceleración de la parada rápida              */
#define OD_METODO_HOMING    0x6098   /* S8 según la norma; ver la trampa de la sección 6.8  */

/* Palabra de control: los comandos de la máquina de estados (sección 6.2). */
#define CW_DESHABILITAR_TENSION 0x0000  /* corta el torque sin frenar: solo con el eje quieto */
#define CW_SHUTDOWN             0x0006  /* a Ready to switch on                          */
#define CW_SWITCH_ON            0x0007  /* a Switched on                                 */
#define CW_ENABLE_OPERATION     0x000F  /* a Operation enabled: el motor tiene torque    */
#define CW_QUICK_STOP           0x0002  /* bit 2 en 0: frena con la rampa de 0x6085      */
#define CW_FAULT_RESET          0x0080  /* bit 7: el FLANCO 0->1 borra la falla          */
#define CW_BIT_NUEVO_DESTINO    0x0010  /* bit 4: PP new set-point / HM arranque         */
#define CW_BIT_CAMBIO_YA        0x0020  /* bit 5: PP change set immediately              */

/* Palabra de estado: bits sueltos. */
#define SW_FALLA            0x0008   /* bit 3                                        */
#define SW_SWITCH_ON_DISAB  0x0040   /* bit 6                                        */
#define SW_REMOTO           0x0200   /* bit 9: el drive acepta la palabra de control */
#define SW_LLEGO            0x0400   /* bit 10: target reached                       */
#define SW_BIT12            0x1000   /* bit 12: PP acuse del destino; HM homing hecho */
#define SW_BIT13            0x2000   /* bit 13: PP error de seguimiento; HM error     */

/* Modos de operación (0x6060 / 0x6061). */
#define MODO_PP   1   /* posición por perfil: el drive arma la rampa      */
#define MODO_PV   3   /* velocidad por perfil                              */
#define MODO_PT   4   /* torque por perfil                                 */
#define MODO_HM   6   /* búsqueda de origen (homing)                       */
#define MODO_CSP  8   /* posición cíclica sincronizada: la app arma la rampa */
#define MODO_CSV  9   /* velocidad cíclica sincronizada                    */
#define MODO_CST 10   /* torque cíclico sincronizado                       */

/* Los ocho estados de la norma. */
typedef enum { NO_LISTO, SWITCH_ON_DISABLED, READY_TO_SWITCH_ON, SWITCHED_ON,
               OPERATION_ENABLED, QUICK_STOP_ACTIVE, FAULT_REACTION_ACTIVE, FAULT,
               ESTADO_DESCONOCIDO } cia402_estado;

static const char *const CIA402_NOMBRE[] = {
    "Not ready to switch on", "Switch on disabled", "Ready to switch on", "Switched on",
    "Operation enabled", "Quick stop active", "Fault reaction active", "Fault", "(patrón inválido)" };

/* El estado sale de 6 bits (0, 1, 2, 3, 5 y 6). Cuatro estados se reconocen con la máscara
 * 0x006F; los otros cuatro no miran el bit 5 y usan 0x004F. Es la tabla de la norma. */
static inline cia402_estado cia402_decodificar(uint16_t sw)
{
    switch (sw & 0x004F) {
    case 0x0000: return NO_LISTO;
    case 0x0040: return SWITCH_ON_DISABLED;
    case 0x000F: return FAULT_REACTION_ACTIVE;
    case 0x0008: return FAULT;
    }
    switch (sw & 0x006F) {
    case 0x0021: return READY_TO_SWITCH_ON;
    case 0x0023: return SWITCHED_ON;
    case 0x0027: return OPERATION_ENABLED;
    case 0x0007: return QUICK_STOP_ACTIVE;
    }
    return ESTADO_DESCONOCIDO;
}

/* Qué escribir en la palabra de control para avanzar un paso hacia Operation enabled. Saber qué
 * sigue no es mandarlo: habilitar y borrar una falla se hacen cuando lo ordena una persona.
 * En Quick stop active el motor está frenando: se sostiene 0x0002. El 0x0000 le quitaría el torque
 * a mitad de la rampa; se manda solo con el eje quieto, y eso lo decide quien mira la posición.
 * Devuelve -1 cuando no hay nada que mandar (esperar) y el valor a escribir en otro caso. */
static inline int cia402_paso_hacia_operacion(cia402_estado e)
{
    switch (e) {
    case SWITCH_ON_DISABLED: return CW_SHUTDOWN;           /* transición 2  */
    case READY_TO_SWITCH_ON: return CW_SWITCH_ON;          /* transición 3  */
    case SWITCHED_ON:        return CW_ENABLE_OPERATION;   /* transición 4  */
    case OPERATION_ENABLED:  return CW_ENABLE_OPERATION;   /* quedarse      */
    case QUICK_STOP_ACTIVE:  return CW_QUICK_STOP;         /* sostener la parada    */
    case FAULT:              return CW_FAULT_RESET;        /* transición 15: un PULSO */
    default:                 return -1;                    /* NO_LISTO, reacción a falla: esperar */
    }
}
#endif

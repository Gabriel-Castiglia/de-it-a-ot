/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: subred.c - calcular red, broadcast y rango de equipos de una dirección con prefijo */
#include <stdio.h>    /* printf, sscanf                                              */
#include <stdint.h>   /* uint32_t                                                    */

/* Imprime una dirección guardada en 32 bits como cuatro números con puntos.
   'nombre' es el rótulo que se muestra adelante; 'ip' es la dirección. */
static void mostrar(const char *nombre, uint32_t ip)
{
    printf("%s: %u.%u.%u.%u\n", nombre,                /* %s: el rótulo; %u: sin signo */
           (unsigned)(ip >> 24), (unsigned)((ip >> 16) & 0xFF),  /* byte de más peso  */
           (unsigned)((ip >> 8) & 0xFF), (unsigned)(ip & 0xFF)); /* ... al de menos   */
}

int main(int argc, char *argv[])          /* argc: cuántas palabras se escribieron al
                                             ejecutar; argv: esas palabras, como texto */
{
    unsigned a, b, c, d, prefijo;         /* los cuatro bytes y el /n                   */
    if (argc != 2 ||                      /* hace falta exactamente un argumento...     */
        sscanf(argv[1], "%u.%u.%u.%u/%u", &a, &b, &c, &d, &prefijo) != 5 ||  /* ...con
                                             este formato; sscanf devuelve cuántos leyó */
        a > 255 || b > 255 || c > 255 || d > 255 || prefijo > 32) {
        printf("uso: %s a.b.c.d/n   (por ejemplo 192.0.2.77/26)\n", argv[0]);
        return 1;                         /* 1 = terminó con error                      */
    }

    uint32_t ip = (a << 24) | (b << 16) | (c << 8) | d;     /* los 4 bytes en un número  */
    uint32_t mascara = prefijo ? 0xFFFFFFFFu << (32 - prefijo) : 0;  /* 'prefijo' unos a la
                                             izquierda; con /0 la máscara es toda cero    */
    uint32_t red = ip & mascara;          /* AND: se borra la parte del equipo           */
    uint32_t broadcast = red | ~mascara;  /* OR con la máscara invertida: todo 1 al final */

    mostrar("dirección", ip);
    mostrar("máscara", mascara);
    mostrar("red", red);
    mostrar("broadcast", broadcast);
    if (prefijo <= 30) {                  /* con /31 y /32 no hay rango de equipos común */
        mostrar("primero", red + 1);      /* el primer número después del de la red      */
        mostrar("último", broadcast - 1); /* el último antes del broadcast               */
        printf("equipos: %u\n", (unsigned)(broadcast - red - 1));   /* 2^(32-n) - 2       */
    }
    return 0;
}

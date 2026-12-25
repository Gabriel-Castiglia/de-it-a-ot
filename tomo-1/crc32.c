/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: crc32.c - calcular el FCS de una trama Ethernet y verificarlo */
#include <stdint.h>   /* uint8_t, uint32_t                                     */
#include <stdio.h>    /* printf                                                */
#include <stddef.h>   /* size_t: el tipo de C para tamaños y cantidades        */
/* CRC-32 de Ethernet, calculado bit por bit para que se vea el mecanismo.
   'datos' apunta al primer byte; 'largo' es cuántos bytes hay (de tipo size_t,
   un entero sin signo pensado para contar bytes). Los dos los pasa quien llama. */
static uint32_t crc32_ethernet(const uint8_t *datos, size_t largo)
{
    uint32_t crc = 0xFFFFFFFFu;               /* la norma arranca con todos los bits en 1   */
    for (size_t i = 0; i < largo; i++) {      /* recorrer los bytes uno por uno             */
        crc ^= datos[i];                      /* meter el byte nuevo en la parte baja       */
        for (int b = 0; b < 8; b++) {         /* procesar sus 8 bits, del de menor peso     */
            if (crc & 1u)                     /* si el bit que sale vale 1...               */
                crc = (crc >> 1) ^ 0xEDB88320u; /* ...correr y "restar" el polinomio      */
            else                              /* si vale 0...                              */
                crc >>= 1;                    /* ...solo correr                             */
        }
    }
    return crc ^ 0xFFFFFFFFu;                 /* la norma invierte todos los bits al final  */
}

int main(void)
{
    /* Prueba de referencia: el CRC-32 de los 9 caracteres "123456789" es 0xCBF43926. */
    const uint8_t prueba[] = "123456789";
    printf("CRC de \"123456789\" = 0x%08X (esperado 0xCBF43926)\n",
           (unsigned)crc32_ethernet(prueba, 9));        /* 9: sin el 0 final del texto */

    /* La trama ARP del capítulo 2: 42 bytes útiles + 18 de relleno = 60 bytes. */
    uint8_t trama[64] = {
        0xff,0xff,0xff,0xff,0xff,0xff, 0x00,0x00,0x5e,0x00,0x53,0x01, 0x08,0x06,  /* Ethernet */
        0x00,0x01, 0x08,0x00, 0x06, 0x04, 0x00,0x01,                              /* ARP...   */
        0x00,0x00,0x5e,0x00,0x53,0x01, 0xc0,0x00,0x02,0x01,
        0x00,0x00,0x00,0x00,0x00,0x00, 0xc0,0x00,0x02,0x0a
    };                                        /* lo que no se escribió queda en 0: el relleno */

    uint32_t fcs = crc32_ethernet(trama, 60); /* el FCS se calcula sobre los 60 bytes        */
    trama[60] = (uint8_t)(fcs);               /* y se manda el byte de MENOR peso primero    */
    trama[61] = (uint8_t)(fcs >> 8);
    trama[62] = (uint8_t)(fcs >> 16);
    trama[63] = (uint8_t)(fcs >> 24);
    printf("FCS = 0x%08X -> en el cable: %02X %02X %02X %02X\n",
           (unsigned)fcs, trama[60], trama[61], trama[62], trama[63]);

    /* Verificación como la hace el receptor: CRC de la trama CON su FCS.
       Si nada cambió, el resultado es siempre la misma constante: 0x2144DF1C. */
    printf("verificación = 0x%08X (correcto si es 0x2144DF1C)\n",
           (unsigned)crc32_ethernet(trama, 64));
    trama[30] ^= 0x04;                        /* simular un bit dañado en el cable          */
    printf("con un bit dañado = 0x%08X\n", (unsigned)crc32_ethernet(trama, 64));
    return 0;
}

/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright (C) 2026 M. Gabriel Castiglia */
/* archivo: 11_pagemap.c - qué marcos físicos hay detrás de un búfer de 64 KiB */
/* Uso: sudo ./11_pagemap   (sin root, el kernel muestra los marcos en cero)   */
#define _GNU_SOURCE              /* para MAP_ANONYMOUS en algunos sistemas      */
#include <stdio.h>               /* printf, perror                              */
#include <stdint.h>              /* uint64_t                                    */
#include <stdlib.h>              /* exit                                        */
#include <string.h>              /* memset                                      */
#include <fcntl.h>               /* open                                        */
#include <unistd.h>              /* pread, sysconf, close                       */
#include <sys/mman.h>            /* mmap, mlock                                 */

#define PAGINAS 16

int main(void)
{
    long tp = sysconf(_SC_PAGESIZE);                       /* 4096 en x86-64              */
    size_t tam = PAGINAS * tp;

    /* 1. Pedir 64 KiB de memoria común: contigua en direcciones VIRTUALES. */
    unsigned char *buf = mmap(NULL, tam, PROT_READ | PROT_WRITE,
                              MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (buf == MAP_FAILED) { perror("mmap"); exit(1); }
    memset(buf, 0xA5, tam);                                /* 2. tocarla: ahora existe en RAM */
    mlock(buf, tam);                                       /* 3. que no vaya al disco mientras miramos */

    /* 4. /proc/self/pagemap: 8 bytes por página virtual; bits 0-54 = número de marco físico. */
    int fd = open("/proc/self/pagemap", O_RDONLY);
    if (fd < 0) { perror("open pagemap"); exit(1); }

    printf("página  dirección virtual    marco físico   ¿sigue al anterior?\n");
    uint64_t anterior = 0; int contiguas = 0;
    for (int i = 0; i < PAGINAS; i++) {
        uintptr_t v = (uintptr_t)(buf + i * tp);
        uint64_t e;
        if (pread(fd, &e, sizeof e, (v / tp) * sizeof e) != sizeof e) { perror("pread"); exit(1); }
        uint64_t marco = e & ((1ULL << 55) - 1);           /* número de marco (PFN)        */
        int sigue = (i > 0 && marco == anterior + 1);
        contiguas += sigue;
        printf("%4d    0x%016lx   0x%09llx    %s\n", i, (unsigned long)v,
               (unsigned long long)marco, i == 0 ? "-" : (sigue ? "sí" : "NO"));
        anterior = marco;
    }
    printf("%d de %d saltos entre páginas virtuales vecinas caen en marcos físicos vecinos\n",
           contiguas, PAGINAS - 1);
    close(fd);
    return 0;
}

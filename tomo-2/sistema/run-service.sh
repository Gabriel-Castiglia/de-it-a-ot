#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# Lanzador del MainDevice para systemd (ya corre como root: no hace falta sudo).
cd /opt/maindevice                          # el programa busca su configuración aquí
export LD_LIBRARY_PATH=.:$LD_LIBRARY_PATH   # sus bibliotecas .so están en la misma carpeta
exec taskset -c 3 ./maindevice              # exec: el guion se REEMPLAZA por el programa,
                                            # así systemd le manda las señales directo a él;
                                            # taskset -c 3: la CPU reservada (sección 2.13)

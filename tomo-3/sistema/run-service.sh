#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
cd /home/<usuario>/ethercat_maindevice              # el MainDevice busca sus .so en la carpeta actual
export LD_LIBRARY_PATH=.:$LD_LIBRARY_PATH          # ...y el enlazador también
exec taskset -c 3 ./maindevice                     # CPU de los hilos que el MainDevice no fija (sección 5.3)

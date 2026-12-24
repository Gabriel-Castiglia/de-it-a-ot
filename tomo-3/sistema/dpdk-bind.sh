#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# /usr/local/sbin/dpdk-bind.sh  (el #! tiene que ser la primera línea del archivo)
# OJO: le saca al kernel los puertos del bus. A mano, solo con el MainDevice parado.
set -e                                          # cualquier error corta: que se note
PUERTOS="0000:01:00.0"                           # por DIRECCIÓN, separadas por espacio
modprobe vfio-pci
for P in $PUERTOS; do /usr/local/bin/dpdk-devbind.py -b vfio-pci "$P"; done

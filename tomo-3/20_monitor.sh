#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# archivo: 20_monitor.sh - foto periódica de un proceso (el MainDevice) en CSV, para
# corridas largas (sección 5.8). Solo lee /proc: no toca el proceso ni la red.
# Uso: sudo ./20_monitor.sh <pid> [periodo_s] [muestras]   (muestras 0 = hasta que el proceso termine)
# Correrlo como root: /proc/<pid>/fd de un proceso de root no lo lee otro usuario, y
# entonces la columna fds sale "?" (no 0, que parecería un dato).
P=${1:?"falta el pid"}; T=${2:-5}; N=${3:-0}
[ -d /proc/$P ] || { echo "no existe el proceso $P" >&2; exit 1; }
echo "hora,rss_kb,vmsize_kb,hilos,hilos_rt,fds,cpu_pct,huge_libres"
i=0
while [ -d /proc/$P ]; do
  rss=$(awk '/^VmRSS/ {print $2}' /proc/$P/status)        # memoria residente: una fuga real crece aquí
  vms=$(awk '/^VmSize/ {print $2}' /proc/$P/status)       # mapeos acumulados
  hil=$(awk '/^Threads/ {print $2}' /proc/$P/status)      # hilos del proceso
  rt=$(ps -L -o cls= -p "$P" | grep -cE 'FF|RR|DLN')      # hilos con política de tiempo real
  if fd=$(ls /proc/$P/fd 2>/dev/null | wc -l) && [ -r /proc/$P/fd ]; then :; else fd="?"; fi
  cpu=$(ps -o pcpu= -p "$P" | tr -d ' ')                  # % de CPU promedio desde el arranque
  hug=$(awk '/^HugePages_Free/ {print $2}' /proc/meminfo) # páginas grandes libres (DPDK)
  echo "$(date +%T),$rss,$vms,$hil,$rt,$fd,$cpu,$hug"
  i=$((i + 1)); [ "$N" -gt 0 ] && [ $i -ge "$N" ] && break
  sleep "$T"
done

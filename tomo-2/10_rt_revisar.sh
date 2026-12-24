#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# archivo: 10_rt_revisar.sh - revisa, SIN CAMBIAR NADA, el ajuste de tiempo real de una máquina
# Uso: sudo ./10_rt_revisar.sh <cpu-de-tiempo-real>      (ej.: sudo ./10_rt_revisar.sh 3)
# Cada renglón: lo que se revisa | lo esperado | lo medido | OK o REVISAR

CPU=${1:?falta la CPU de tiempo real}            # el argumento es obligatorio
FALLAS=0

fila() {                                          # fila "qué" "esperado" "medido"
    local res=OK
    [[ "$3" == $2 ]] || { res=REVISAR; FALLAS=$((FALLAS+1)); }   # $2 puede ser un patrón
    printf '%-30s %-22s %-28s %s\n' "$1" "$2" "$3" "$res"
}

printf '%-30s %-22s %-28s %s\n' "QUÉ" "ESPERADO" "MEDIDO" ""
# 1. El kernel: el modelo de preempción en uso y el config con el que arrancó
fila "modelo de preempción" "*PREEMPT_RT*" "$(uname -v | grep -o 'PREEMPT[_A-Z]*' | head -1)"
fila "CONFIG_PREEMPT_RT" "y" "$(grep -s '^CONFIG_PREEMPT_RT=' /boot/config-$(uname -r) | cut -d= -f2)"

# 2. La línea de arranque: ¿la CPU está aislada, sin tic y sin callbacks de RCU?
lista_tiene() {                                   # ¿la lista "2-3,5" incluye a $CPU?
    local IFS=, p
    for p in $1; do                                # separa por comas
        [[ $p =~ ^([0-9]+)(-([0-9]+))?$ ]] || continue          # "N" o "N-M"; salta "domain"
        local a=${BASH_REMATCH[1]} b=${BASH_REMATCH[3]:-${BASH_REMATCH[1]}}
        (( CPU >= a && CPU <= b )) && { echo incluida; return; }
    done
    echo falta
}
fila "CPU $CPU en isolated"  "incluida" "$(lista_tiene "$(cat /sys/devices/system/cpu/isolated)")"
NOHZ=$(cat /sys/devices/system/cpu/nohz_full 2>/dev/null)
fila "CPU $CPU en nohz_full" "incluida" "$(lista_tiene "$NOHZ")"
RCU=$(grep -o 'rcu_nocbs=[^ ]*' /proc/cmdline | cut -d= -f2)
fila "CPU $CPU en rcu_nocbs" "incluida" "$(lista_tiene "${RCU:-none}")"

# 3. Frecuencia y reposo
fila "governor de la CPU $CPU" "performance" \
     "$(cat /sys/devices/system/cpu/cpu$CPU/cpufreq/scaling_governor 2>/dev/null || echo sin-cpufreq)"
SOST=$(ls -l /proc/[0-9]*/fd 2>/dev/null | grep -c cpu_dma_latency)
fila "procesos con cpu_dma_latency" "[1-9]*" "$SOST"

# 4. La hermana SMT de la CPU de tiempo real
fila "hermanas de la CPU $CPU" "$CPU" "$(cat /sys/devices/system/cpu/cpu$CPU/topology/thread_siblings_list)"

# 5. Interrupciones de dispositivos que caen en la CPU: se cuentan durante 5 s
cuenta() { awk -v c=$((CPU+2)) '$1 ~ /^[0-9]+:$/ { s += $c } END { print s+0 }' /proc/interrupts; }
A=$(cuenta); sleep 5; B=$(cuenta)
fila "IRQ de dispositivos en 5 s" "0" "$((B-A))"

# 6. Límites del planificador y de la memoria
fila "sched_rt_runtime_us" "-1" "$(cat /proc/sys/kernel/sched_rt_runtime_us)"   # antes de 6.12
FS=/sys/kernel/debug/sched/fair_server/cpu$CPU/runtime                     # desde 6.12
[ -r "$FS" ] && fila "fair server de la CPU $CPU" "0" "$(cat "$FS")"
fila "vm.swappiness" "0" "$(cat /proc/sys/vm/swappiness)"
fila "irqbalance" "inactive" "$(systemctl is-active irqbalance 2>/dev/null)"

echo "renglones para revisar: $FALLAS"
exit $FALLAS                                       # 0 = todo como se esperaba

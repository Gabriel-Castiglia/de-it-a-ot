#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# archivo: 10_rt_aplicar.sh - aplica el ajuste de tiempo real que no sobrevive a un reinicio
# OJO: mueve todas las interrupciones y toca la tarjeta del bus. A mano, solo con el MainDevice
# parado y la máquina detenida.
# Lo llama rt-ajuste.service en cada arranque. Lee qué CPU hace qué de /etc/rt-ajuste.conf:
#   CPU_GENERAL=0        la CPU que recibe las interrupciones y el trabajo del sistema
#   NIC_KERNEL=""        puerto del bus por driver de kernel (vacío si va por DPDK)
#   CPU_NIC=2            CPU para las interrupciones de ese puerto (nunca la del MainDevice
#                        ni su hermana SMT)
#   TURBO=off            off solo si la frecuencia base es razonable (medir antes y después)
#   CPU_RT=3             CPU del MainDevice: sin reserva del fair server (vacía = no tocar)
set -u                                               # una variable sin definir es un error
. /etc/rt-ajuste.conf                                # carga las variables de arriba

# 1. Frecuencia: governor performance en todas las CPUs que tengan cpufreq
for g in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    [ -w "$g" ] && echo performance > "$g"
done

# 2. Turbo: según la configuración (en algunas CPUs el archivo no existe)
T=/sys/devices/system/cpu/intel_pstate/no_turbo
[ -w $T ] && { [ "$TURBO" = off ] && echo 1 > $T || echo 0 > $T; }

MASCARA=$(printf '%x' $((1 << CPU_GENERAL)))         # CPU 0 -> 1, CPU 1 -> 2, CPU 2 -> 4

# 3. Interrupciones: todas a la CPU general. Algunas (la 0, la 2) el kernel no deja moverlas.
for f in /proc/irq/[0-9]*/smp_affinity_list; do
    echo "$CPU_GENERAL" > "$f" 2>/dev/null
done
echo "$MASCARA" > /proc/irq/default_smp_affinity     # las que se creen después

# 4. Trabajo diferido del kernel (escritura a disco) fuera de las CPUs reservadas
echo "$MASCARA" > /sys/bus/workqueue/devices/writeback/cpumask 2>/dev/null

# 5. El puerto del bus por kernel: una cola, sin retención, y sus IRQ en CPU_NIC
if [ -n "$NIC_KERNEL" ]; then
    ethtool -L "$NIC_KERNEL" combined 1 2>/dev/null  # PRIMERO: el driver recrea sus IRQ
    ethtool -C "$NIC_KERNEL" rx-usecs 0 2>/dev/null  # sin retención (capítulo 6)
    ethtool -C "$NIC_KERNEL" tx-usecs 0 2>/dev/null  # algunos drivers no lo aceptan aparte
    for i in $(grep -w "$NIC_KERNEL" /proc/interrupts | cut -d: -f1); do
        echo "$CPU_NIC" > /proc/irq/$i/smp_affinity_list   # DESPUÉS: las IRQ ya definitivas
    done
fi

# 6. Desde 6.12: sin la reserva del fair server en la CPU de tiempo real (CPU_RT vacía = no tocar).
#    Es el mismo riesgo que sched_rt_runtime_us = -1 en los kernels anteriores.
FS=/sys/kernel/debug/sched/fair_server/cpu${CPU_RT:-x}/runtime
[ -n "${CPU_RT:-}" ] && [ -w "$FS" ] && echo 0 > "$FS"    # vuelve a 50 ms en cada arranque
exit 0                                               # el verificador dice si quedó bien

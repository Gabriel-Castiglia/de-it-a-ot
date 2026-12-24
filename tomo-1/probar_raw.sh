#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# probar_raw.sh - prueba raw_enviar, raw_capturar y ecat_contar entre dos tarjetas virtuales.
# Uso: sudo bash probar_raw.sh
# Las dos tarjetas viven en un espacio de red propio (unshare --net): no se toca la red de la
# máquina, y desaparecen al terminar.
if [ "$1" != dentro ]; then exec unshare --net bash "$0" dentro; fi

cd "$(dirname "$0")" || exit 1
D=$(pwd)                                       # la carpeta de los programas
B=$(mktemp -d)                                 # todo lo que se genera va a una carpeta temporal
trap 'kill $(jobs -p) 2>/dev/null; rm -rf "$B"' EXIT
FALLAS=0
mal() { echo "FALLA    $1"; FALLAS=$((FALLAS+1)); }
c() {                                          # c <programa> <orden...>: compilar e informar
    local n=$1; shift
    if "$@"; then echo "compila  $n"; else mal "$n"; fi
}
t() { echo "== $1"; }
espera() {                                     # espera <puerto> [s]: hasta 5 s a que alguien escuche en 127.0.0.1
    local i
    for i in $(seq $((${2:-5} * 10))); do (exec 3<>"/dev/tcp/127.0.0.1/$1") 2>/dev/null && return 0; sleep 0.1; done
    mal "nadie escucha en el puerto $1"
}

for f in raw_enviar raw_capturar ecat_contar; do c "$f.c" gcc -Wall -Wextra -O2 -o "$B/$f" "$f.c"; done
cd "$B" || exit 1
ip link add v0 type veth peer name v1 && ip link set v0 up && ip link set v1 up || { mal "no se pudo crear el par veth"; exit 1; }
sleep 0.5
t "raw_enviar por v0, raw_capturar en v1"
timeout 3 stdbuf -oL ./raw_capturar v1 88b5 > cap.log & sleep 0.5
./raw_enviar v0 || mal raw_enviar
sleep 0.5; cat cap.log; grep -q "0x88b5" cap.log || mal raw_capturar
t "ecat_contar sin SubDevices"
./ecat_contar v0

echo
if [ $FALLAS -eq 0 ]; then echo "Todo bien."; else echo "Fallas: $FALLAS"; exit 1; fi

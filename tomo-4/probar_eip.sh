#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# probar_eip.sh - compila los programas de EtherNet/IP (parte I de este tomo, capítulos 1 a 3)
# y los corre en 127.0.0.1.
# Uso: bash probar_eip.sh   (en Linux, con gcc y python3; no necesita permisos)
# Los volcados para text2pcap (sección 3.6) quedan en la carpeta que se muestra al final.
cd "$(dirname "$0")" || exit 1
D=$(pwd)
B=$(mktemp -d)
F="-std=c11 -Wall -Wextra -Wpedantic -O2"
mal=0
for f in 24_epath 25_mcast 25_eip_target 25_eip_cliente; do
    if gcc $F $f.c -o "$B/$f"; then echo "compila  $f.c"; else echo "FALLA    $f.c"; mal=1; fi
done
cd "$B" || exit 1
echo "== 24_epath"
./24_epath leer 0E 03 20 01 24 01 30 19
./24_epath leer 0E 04 21 00 10 01 24 01 30 01
./24_epath leer 0E 03 21 10 01 24 01 30 01
./24_epath leer 8E 00 05 00
./24_epath leer D4 00 01 01 27 01
./24_epath armar 0x0E 0xF5 1 12
./24_epath armar 0x0E 0x110 1 1
./24_epath armar 0x0E 0x04 100 3
echo "== 25_mcast"
./25_mcast 192.0.2.10 255.255.255.0
./25_mcast 198.51.100.200 255.255.255.0
./25_mcast 172.16.0.1 255.255.0.0
./25_mcast 172.16.4.1 255.255.0.0
echo "== 25_eip: target y cliente en 127.0.0.1:44818"
./25_eip_target 127.0.0.1 44818 192.0.2.10 > target.log 2>&1 & P=$!
sleep 0.5
./25_eip_cliente 127.0.0.1 44818 "$B/eip" || mal=1
sleep 0.3; kill $P; cat target.log
echo "== 26_pila_tests"
python3 "$D/26_pila_tests.py" "$D/26_ejemplo.log" 1269 || mal=1
python3 "$D/26_pila_tests.py" "$D/26_ejemplo.log" --errores || mal=1
echo "== volcados para text2pcap (sección 3.6)"
ls -l "$B/eip_udp.txt" "$B/eip_tcp.txt" || mal=1
exit $mal

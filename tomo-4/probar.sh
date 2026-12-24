#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# probar.sh - compila los programas del tomo 4 y los corre en 127.0.0.1. No necesita permisos.
# Uso: bash probar.sh        (Linux con gcc y python3)
# Los de OPC UA necesitan la biblioteca asyncua 2.1.0 (pip install asyncua==2.1.0, en un entorno virtual);
# si no está, se saltan. Con asyncua 3.0.0 el servidor no arranca. Los de EtherNet/IP los prueba probar_eip.sh, que este guion llama.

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

S="-std=c11 -Wall -Wextra -Wpedantic -O2"
for f in 27_dcp 29_clasificar 30_modbus_rtu 30_modbus_servidor 32_ptp_cuentas 33_scan; do c "$f.c" gcc $S $f.c -o "$B/$f"; done
t "probar_eip.sh"; bash probar_eip.sh || mal probar_eip.sh

t 27_dcp
"$B/27_dcp" identify || mal 27_dcp
"$B/27_dcp" identify io-izq-01 | head -2
"$B/27_dcp" set-ip 192.0.2.10 255.255.255.0 0.0.0.0 | head -2
"$B/27_dcp" set-nombre io-izq-01 | head -2
"$B/27_dcp" respuesta io-izq-01 192.0.2.10 255.255.255.0 192.0.2.1 | head -2
for n in io-izq-01 IO-Izq-01 valvula_1 -bomba 192.0.2.10 port-001; do "$B/27_dcp" validar "$n"; done
t "23_ecat_pcap.py y 28_arranque_pcap.py"
python3 23_ecat_pcap.py "$B/ecat.pcap" || mal 23_ecat_pcap.py
python3 28_arranque_pcap.py "$B/arranque.pcap" || mal 28_arranque_pcap.py
command -v tshark > /dev/null && tshark -r "$B/arranque.pcap" -o pn_io.pnio_ps_selection:FALSE | head -5
t 29_clasificar
"$B/29_clasificar" demo || mal 29_clasificar
"$B/29_clasificar" 02 00 00 00 00 10 02 00 00 00 00 01 81 00 a0 05 88 92
t 29_slmp_leer.py;  python3 29_slmp_leer.py demo || mal 29_slmp_leer.py
t 30_modbus_rtu
"$B/30_modbus_rtu" armar 0x11 03 00 6B 00 03 || mal 30_modbus_rtu
"$B/30_modbus_rtu" verificar 01 03 00 00 00 0A C5 CD
"$B/30_modbus_rtu" tiempos
t "30_modbus_servidor y 30_modbus_cliente.py en 127.0.0.1:1502"
"$B/30_modbus_servidor" 1502 > "$B/srv.log" & espera 1502
python3 30_modbus_cliente.py 127.0.0.1 1502 "$B/mb.txt" || mal 30_modbus_cliente.py
t 32_ptp_cuentas;   "$B/32_ptp_cuentas" || mal 32_ptp_cuentas
t 33_scan;          "$B/33_scan" || mal 33_scan
if python3 -c "import asyncua" 2>/dev/null; then
    echo "asyncua $(python3 -c 'from importlib.metadata import version; print(version("asyncua"))')"
    t "31_opcua: servidor en 127.0.0.1:4841, cliente y carga"
    U=opc.tcp://127.0.0.1:4841/produccion/; N="ns=2;s=Linea1.Temperatura"
    python3 31_opcua_servidor.py 4841 > "$B/ua.log" 2>&1 & espera 4841 40    # la primera vez puede tardar
    python3 31_opcua_cliente.py $U 2> "$B/ua_cli.log" || { mal 31_opcua_cliente.py; tail -5 "$B/ua_cli.log"; }
    for m in "conexiones 20 2" "lecturas 1 2" "lecturas 10 2" "items 100 3"; do
        python3 31_opcua_carga.py $U "$N" $m 2> "$B/ua_car.log" || { mal "31_opcua_carga.py $m"; tail -5 "$B/ua_car.log"; }
    done
else
    echo "salteado 31_opcua_*.py (no está asyncua)"
fi
python3 -c 'import ast,sys; ast.parse(open("leer_tag.py",encoding="utf-8").read())' && echo "sintaxis leer_tag.py (necesita pycomm3 y un PLC)" || mal leer_tag.py

echo
if [ $FALLAS -eq 0 ]; then echo "Todo bien."; else echo "Fallas: $FALLAS"; exit 1; fi

#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# probar.sh - compila los programas del tomo 3 y corre los que no necesitan una red EtherCAT.
# Uso: bash probar.sh        (Linux con gcc y python3; con tshark instalado también lee las capturas)
# Para compilar 20_soem_maindevice.c hace falta SOEM 2.x:  SOEM=~/SOEM SOEM_BUILD=~/build bash probar.sh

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

S="-std=c11 -Wall -Wextra -O2"; F="-std=c11 -Wall -Wextra -Wpedantic -O2"
for f in 16_datagramas 16_contadores 17_pdo_mapeo 18_dc_retardos 19_sii 19_presupuesto_trama \
         21_estados 21_unidades 22_grilla 22_leer_blob 35_acumulador; do c "$f.c" gcc $S $f.c -o "$B/$f"; done
for f in 19_subdevice_eventos 13_ciclico; do c "$f.c" gcc $S -pthread $f.c -o "$B/$f"; done
for f in 21_pp_1eje 21_csp_1eje 21_pp_2ejes; do c "$f.c" gcc $S $f.c -o "$B/$f" -lm; done
for v in 1 2; do c "20_maindevice_sim.c (versión $v)" gcc $F -rdynamic -DVERSION_MD=$v 20_maindevice_sim.c -o "$B/md_v$v" -ldl; done
c 20_app_vieja.c gcc $F -shared -fPIC 20_app_vieja.c -o "$B/libapp_vieja.so"
c 20_app_nueva.c gcc $F -shared -fPIC -pthread 20_app_nueva.c -o "$B/libapp_nueva.so"
if [ -n "${SOEM:-}" ]; then
    b=${SOEM_BUILD:-$SOEM/build}
    c 20_soem_maindevice.c gcc -Wall -Wextra -O2 -I"$b/include" -I"$SOEM/include" -I"$SOEM/osal" -I"$SOEM/osal/linux" \
        -I"$SOEM/oshw/linux" 20_soem_maindevice.c -o "$B/md_soem" -L"$b" -lsoem -lpthread -lrt
else echo "salteado 20_soem_maindevice.c (falta la variable SOEM)"; fi
for f in *.sh sistema/*.sh; do bash -n "$f" && echo "sintaxis $f" || mal "$f"; done

for p in 16_datagramas 17_pdo_mapeo 18_dc_retardos 19_sii 19_subdevice_eventos "19_subdevice_eventos -l" \
         "19_presupuesto_trama 9:23 4:728" "19_presupuesto_trama 9:23 4:728 4:728" "19_presupuesto_trama 9:23 4:704 4:704" \
         21_estados 21_unidades 21_pp_1eje "21_pp_1eje ingenua" "21_pp_1eje no-llega" "21_pp_1eje sin-datos" 21_csp_1eje "21_csp_1eje salto" "21_csp_1eje sin-copiar" \
         21_pp_2ejes "21_pp_2ejes perfil-distinto" 22_grilla "22_grilla 500 240000 30 700" 35_acumulador; do
    t "$p"; timeout 20 "$B"/$p; r=$?; [ $r -eq 0 ] || echo "(código de salida $r)"; [ $r -lt 124 ] || mal "$p"
done
for v in falla falla-6 sin-datos; do             # el eje 2 falla o deja de informar: el otro frena con su rampa y sale con 1
    t "21_pp_2ejes $v"
    timeout 20 "$B/21_pp_2ejes" $v > "$B/pp2.txt"; [ $? -eq 1 ] || mal "21_pp_2ejes $v tenía que salir con 1"
    cat "$B/pp2.txt"
    if [ $v = sin-datos ]; then e2="eje 2: sin datos, puede seguir moviéndose"; else e2="eje 2: sin torque, pos -1893"; fi
    for r in "eje 1: sin torque, pos -1484" "$e2"; do        # la posición final muestra que el eje 1 frenó con torque
        grep -qF -- "$r" "$B/pp2.txt" || mal "21_pp_2ejes $v: falta el renglón «$r»"
    done
done
t "19_sii con un volcado dañado"                # una categoría que declara más palabras de las que hay
{ head -c 128 /dev/zero; printf '\x29\x00\xff\xff'; } > "$B/danado.bin"
"$B/19_sii" "$B/danado.bin" | tail -2; [ ${PIPESTATUS[0]} -lt 124 ] || mal "19_sii con un volcado dañado"
t "13_ciclico"; taskset -c 0-1 "$B/13_ciclico" 1000 1000 1 0 || mal 13_ciclico
t "17_leer_esi.py"; python3 17_leer_esi.py 17_esi_ejemplo.xml || mal 17_leer_esi.py

t "20: las cuatro combinaciones de MainDevice y aplicación"
for m in md_v1 md_v2; do for a in vieja nueva; do "$B/$m" "$B/libapp_$a.so" 1000 || mal "$m con $a"; done; done
t "20_verificar_app.sh"
bash 20_verificar_app.sh "$B/md_v2" "$B/libapp_nueva.so" || mal "20_verificar_app.sh con md_v2"
bash 20_verificar_app.sh "$B/md_v1" "$B/libapp_nueva.so" && mal "20_verificar_app.sh tenía que avisar con md_v1"
t "20_monitor.sh"
"$B/md_v2" "$B/libapp_nueva.so" 3000 > /dev/null & P=$!
bash 20_monitor.sh $P 1 2 || mal 20_monitor.sh
wait $P

t "22_eni_a_blob.py y 22_leer_blob"
python3 22_eni_a_blob.py 22_eni_ejemplo.xml "$B/eni" && "$B/22_leer_blob" "$B/eni.bin" || mal "22_leer_blob"
python3 22_eni_a_blob.py 22_eni_ejemplo.xml "$B/eni_sin_dc" --sin-dc && "$B/22_leer_blob" "$B/eni_sin_dc.bin"
head -c 60 "$B/eni.bin" > "$B/corto.bin"
"$B/22_leer_blob" "$B/corto.bin" && mal "22_leer_blob tenía que rechazar el archivo cortado"

t "23_ecat_pcap.py y 23_ecat_arranque.py"
python3 -B 23_ecat_pcap.py "$B/ecat.pcap" || mal 23_ecat_pcap.py
python3 -B 23_ecat_arranque.py "$B/arranque.pcap" || mal 23_ecat_arranque.py
if command -v tshark > /dev/null; then
    tshark -r "$B/ecat.pcap" | head -4
    tshark -r "$B/ecat.pcap" -Y 'ecat.cmd == 12 && ecat.cnt != 0 && ecat.cnt != 7'
fi
echo
echo "16_contadores y md_soem piden permiso de socket crudo y una red EtherCAT: aquí solo se compilan."

echo
if [ $FALLAS -eq 0 ]; then echo "Todo bien."; else echo "Fallas: $FALLAS"; exit 1; fi

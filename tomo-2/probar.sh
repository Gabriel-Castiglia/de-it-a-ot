#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# probar.sh - compila los programas del tomo 2 y corre los que no cambian nada en la máquina.
# Uso: bash probar.sh        (Linux con gcc y make; 2 CPUs o más)
# Como root, además, corre 09_inversion, que usa prioridades de tiempo real, y 11_pagemap ve los marcos.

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

cp -r ./* "$B" && cd "$B" || exit 1
W="-Wall -Wextra -O2"; S="-std=c11 -Wall -Wextra -O2"
c hola.c                 gcc $W -o hola hola.c
c "hola.c (-static)"     gcc $W -static -o hola_estatico hola.c
for f in costos lazo 10_sostener_latencia 11_pagemap ecat_contar; do c "$f.c" gcc $W -o $f $f.c; done
for f in 09_cola 09_inversion; do c "$f.c" gcc $W -pthread -o $f $f.c; done
c 12_trama.c             gcc $S -o trama 12_trama.c
c 12_registros.c         gcc $S -o reg 12_registros.c
c "12_ub.c (-O0)"        gcc -O0 -Wall -Wextra 12_ub.c -o ub0
c "12_ub.c (UBSan)"      gcc -O1 -g -fsanitize=undefined 12_ub.c -o ubs
c "12_asan.c (con dos avisos, los del libro)" gcc $S 12_asan.c -o asan0
c "12_asan.c (ASan)"     gcc -std=c11 -g -O1 -fsanitize=address -fno-omit-frame-pointer 12_asan.c -o asan1
c "12_espera.c (-O0)"    gcc -O0 -pthread 12_espera.c -o e00
c "12_espera.c (-O2)"    gcc -O2 -pthread 12_espera.c -o e02
c "12_espera.c (volatile)" gcc -O2 -DCON_VOLATILE -pthread 12_espera.c -o e02v
c 12_analizador.c        gcc -std=c11 -Wall -Wextra -O0 -c 12_analizador.c
for f in 13_carrera 13_ciclico 13_doble_bufer; do c "$f.c" gcc $S -pthread $f.c -o $f; done
c "13_carrera.c (TSan)"  gcc -g -O1 -fsanitize=thread -pthread 13_carrera.c -o tsan
c 14_memoria.c           gcc -O2 14_memoria.c -o app14 -Wl,-Map=app14.map
c "14_c_viejo.c (gnu17)" gcc -std=gnu17 -Wall -c 14_c_viejo.c
c 14_fecha.c             gcc -O2 14_fecha.c -o fecha
c 35_macro_extern.c      gcc $S 35_macro_extern.c -o macro
if gcc $S -DMAL 35_macro_extern.c -o macro_mal 2> mal.log; then mal "35_macro_extern.c con -DMAL tenía que fallar"
else echo "no compila, como dice el libro: 35_macro_extern.c con -DMAL"; fi
if command -v make > /dev/null; then c "12_modulos (make)" make -s -C 12_modulos
else c "12_modulos (sin make en esta máquina)" gcc -std=c11 -Wall -Wextra -Wpedantic -Wconversion 12_modulos/main.c 12_modulos/sensor.c -o 12_modulos/app; fi
c 12_plugin/plugin.c     gcc -O2 -fPIC -fvisibility=hidden -shared 12_plugin/plugin.c -o 12_plugin/libplugin.so
c 12_plugin/anfitrion.c  gcc -O2 12_plugin/anfitrion.c -o 12_plugin/anfitrion -ldl
c app_api.h              gcc -std=c11 -Wall -Wextra -fsyntax-only -x c app_api.h
for f in *.sh sistema/*.sh; do bash -n "$f" && echo "sintaxis $f" || mal "$f"; done

t hola;              echo "hola, kernel" > saludo.txt; ./hola || mal hola
t costos;            taskset -c 1 ./costos || mal costos
t "lazo: 2000 ciclos de 1 ms, política normal"; taskset -c 1 ./lazo 1000 2000 0 | head -2
t 09_cola;           ./09_cola copia || mal 09_cola; ./09_cola referencia
t 12_trama;          ./trama || mal trama
t 12_registros;      ./reg || mal reg
t 12_ub;             ./ub0; ./ubs
t 12_asan;           ./asan0; ./asan1 2>&1 | grep SUMMARY || mal "ASan no vio el error de 12_asan.c"
t 12_espera;         timeout 4 ./e00 || mal "12_espera -O0"; timeout 4 ./e02v || mal "12_espera con volatile"
timeout 2 ./e02; [ $? -eq 124 ] && echo "sin volatile y con -O2 no termina, como dice el libro"
t 12_modulos;        12_modulos/app || mal 12_modulos
t 12_plugin;         (cd 12_plugin && ./anfitrion) || mal 12_plugin
t 13_carrera;        ./13_carrera; ./13_carrera mutex || mal mutex; ./13_carrera atomico || mal atomico
t 13_ciclico;        taskset -c 0-1 ./13_ciclico 1000 1000 1 0 || mal 13_ciclico
t 13_doble_bufer;    for m in sinlock intermedio locklargo; do taskset -c 0-1 ./13_doble_bufer $m 0 1 1000 200 || mal "$m"; done
t 14_memoria;        size app14
t 14_fecha;          ./fecha || mal fecha
t 35_macro_extern;   ./macro || mal macro
t 11_pagemap;        ./11_pagemap | tail -1
t 11_ver_nic;        bash 11_ver_nic.sh || mal 11_ver_nic.sh
if [ "$(id -u)" = 0 ]; then
    t "09_inversion (root)"; ./09_inversion ninguno 1 | tail -1; ./09_inversion herencia 1 | tail -1
fi
echo
echo "No se corren aquí: 10_rt_aplicar.sh y los archivos de sistema/ (cambian la máquina), 10_rt_revisar.sh"
echo "(dura 5 s y pide la CPU de tiempo real), 10_sostener_latencia (queda en espera) y 14_compilar_y_desplegar.sh"
echo "(necesita un equipo de destino)."

echo
if [ $FALLAS -eq 0 ]; then echo "Todo bien."; else echo "Fallas: $FALLAS"; exit 1; fi

#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# probar.sh - compila los programas del tomo 1 y corre en 127.0.0.1 los que no necesitan permisos.
# Uso: bash probar.sh        (Linux con gcc y python3)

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

for f in *.c; do c "$f" gcc -Wall -Wextra -O2 -o "$B/${f%.c}" "$f"; done
cd "$B" || exit 1

t "endian, crc32, ipsum y subred"
./endian || mal endian; ./crc32 || mal crc32; ./ipsum || mal ipsum
./subred 192.0.2.77/26 || mal subred

t "tcp_servidor con tcp_cliente y cliente_portable"
stdbuf -oL ./tcp_servidor 5000 > tcp.log & espera 5000
./tcp_cliente 127.0.0.1 5000 "prueba de eco" || mal tcp_cliente
./cliente_portable 127.0.0.1 5000 || mal cliente_portable
./tcp_cliente 127.0.0.1 5999 "nadie escucha" && mal "tcp_cliente: el puerto 5999 tenía que rechazar"

t "mensajes"
./mensajes servidor 5002 & P=$!
sleep 0.5; ./mensajes cliente 127.0.0.1 5002 || mal mensajes
wait $P

t "udp_servidor y udp_ping"
./udp_servidor 5001 > /dev/null & sleep 0.3
timeout 20 ./udp_ping 127.0.0.1 5001 200 || mal udp_ping

t "mc_recibir: un datagrama al grupo 239.192.1.10 por la interfaz local"
stdbuf -oL ./mc_recibir 239.192.1.10 5003 127.0.0.1 > mc.log & sleep 0.3
python3 -c 'import socket
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF, socket.inet_aton("127.0.0.1"))
s.sendto(b"hola\n", ("239.192.1.10", 5003))'
sleep 0.3; cat mc.log; grep -q "5 bytes" mc.log || mal mc_recibir

t "poll_servidor con dos clientes a la vez"
stdbuf -oL ./poll_servidor 5004 > poll.log & espera 5004
python3 -c 'import socket
a, b = [socket.create_connection(("127.0.0.1", 5004)) for _ in range(2)]
a.sendall(b"uno"); b.sendall(b"dos")
print("eco:", a.recv(10), b.recv(10))' || mal poll_servidor
sleep 0.2; cat poll.log

t "34_scan_puertos contra 127.0.0.1"
python3 "$D/34_scan_puertos.py" 127.0.0.1 4998-5004 || mal 34_scan_puertos.py
echo
echo "raw_enviar, raw_capturar y ecat_contar se prueban con probar_raw.sh (necesita root)."

echo
if [ $FALLAS -eq 0 ]; then echo "Todo bien."; else echo "Fallas: $FALLAS"; exit 1; fi

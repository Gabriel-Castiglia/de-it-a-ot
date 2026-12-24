#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# archivo: 14_compilar_y_desplegar.sh - compilar en la WSL y copiar el .so al equipo Linux-RT.
# Se ejecuta dentro de la WSL; Eclipse lo llama a través de un .bat (sección 9.3).
# Guardarlo con finales de línea LF: con CRLF, bash falla
# con "cannot execute" o "bad interpreter", según la versión.
# OJO: pisa la biblioteca del equipo. Solo con el MainDevice parado y la máquina sin potencia.
set -euo pipefail                 # -e: cortar ante el primer error; -u: variable sin
                                  # definir = error; pipefail: un error en un | cuenta

# ---- parámetros (los de cada instalación) -------------------------------------------
EQUIPO_HOST="${EQUIPO_HOST:?falta EQUIPO_HOST (la dirección del equipo)}"
EQUIPO_USUARIO="operador"                      # usuario SSH del equipo
EQUIPO_DIR="/home/operador/pruebas"            # carpeta de destino del .so
CLAVE="$HOME/.ssh/id_ed25519_equipo"           # clave sin frase, solo para esto
GCC_ESPERADO="${GCC_ESPERADO:-}"               # "paquete versión": dpkg-query -W gcc-NN, en el equipo
GLIBC_EQUIPO="${GLIBC_EQUIPO:-2.35}"           # "ldd --version" en el equipo
ARTEFACTO="bin/libapp.so"                      # lo que produce el make
OBJETIVO="${1:-all}"                           # Eclipse pasa all o clean

# ---- 1. el compilador es el esperado ------------------------------------------------
if [ -n "$GCC_ESPERADO" ]; then
    PAQUETE=$(echo "$GCC_ESPERADO" | awk '{print $1}')      # awk separa por espacios o tabuladores
    VERSION=$(echo "$GCC_ESPERADO" | awk '{print $2}')
    ACTUAL=$(dpkg-query -W -f='${Version}' "$PAQUETE")      # solo la versión, sin el nombre
    [ "$ACTUAL" = "$VERSION" ] ||
        { echo "ERROR: $PAQUETE es '$ACTUAL', se esperaba '$VERSION'"; exit 1; }
fi

# ---- 2. compilar ----------------------------------------------------------------------
make "$OBJETIVO"
[ "$OBJETIVO" = "clean" ] && exit 0            # limpiar no despliega nada
[ -f "$ARTEFACTO" ] || { echo "ERROR: no se generó $ARTEFACTO"; exit 1; }

# ---- 3. no pedir una glibc más nueva que la del equipo --------------------------------
# || true: si el binario no pide ninguna, grep falla y pipefail cortaría el script sin mensaje
NECESITA=$(objdump -T "$ARTEFACTO" | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -1 | cut -d_ -f2 || true)
MAYOR=$(printf '%s\n%s\n' "$NECESITA" "$GLIBC_EQUIPO" | sort -V | tail -1)   # la más nueva de las dos
if [ -n "$NECESITA" ] && [ "$MAYOR" != "$GLIBC_EQUIPO" ]; then
    echo "ERROR: el binario pide glibc $NECESITA y el equipo tiene $GLIBC_EQUIPO"; exit 1
fi
echo "=== glibc OK: pide hasta ${NECESITA:-ninguna}, el equipo tiene $GLIBC_EQUIPO ==="

# ---- 4. los puntos de entrada están exportados (capítulo 7) ---------------------------
# sin -q: grep -q sale al primer acierto, nm muere por SIGPIPE y pipefail lo cuenta como error
for f in app_iniciar app_ciclo; do
    nm -D --defined-only "$ARTEFACTO" | grep " T $f\$" >/dev/null ||
        { echo "ERROR: $f no exportada"; exit 1; }
done

# ---- 5. copiar y comprobar que llegó lo mismo -----------------------------------------
SSH_OPC=(-i "$CLAVE" -o BatchMode=yes -o StrictHostKeyChecking=accept-new)
scp "${SSH_OPC[@]}" "$ARTEFACTO" "$EQUIPO_USUARIO@$EQUIPO_HOST:$EQUIPO_DIR/"
LOCAL=$(sha256sum "$ARTEFACTO" | cut -d' ' -f1)
DESTINO="$EQUIPO_DIR/$(basename "$ARTEFACTO")"
REMOTO=$(ssh "${SSH_OPC[@]}" "$EQUIPO_USUARIO@$EQUIPO_HOST" "sha256sum $DESTINO" | cut -d' ' -f1)
echo "    local : $LOCAL"
echo "    remoto: $REMOTO"
[ "$LOCAL" = "$REMOTO" ] || { echo "ERROR: el archivo del equipo no es el compilado"; exit 1; }
echo "=== DESPLIEGUE OK ==="

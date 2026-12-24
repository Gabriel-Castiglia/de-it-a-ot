#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# archivo: 20_verificar_app.sh - ¿esta aplicación (.so) va con este MainDevice?
# Verificación en seco (sección 5.7): no arranca ni el MainDevice ni la aplicación.
# Uso: ./20_verificar_app.sh <ejecutable-del-maindevice> <aplicacion.so> [biblioteca-del-stack.so ...]
MD=$1; APP=$2; shift 2
for f in "$MD" "$APP"; do
  nm -D "$f" >/dev/null 2>&1 || { echo "ERROR     nm no puede leer $f" >&2; exit 2; }
done
mal=0
# 1. Lo que la aplicación PIDE: cada símbolo indefinido tiene que estar definido en el
#    ejecutable o en las bibliotecas del stack. Se filtran los versionados (@, de la libc)
#    y los débiles que pone gcc, que nadie resuelve y no hacen falta.
nm -D --defined-only "$MD" "$@" 2>/dev/null | awk '$2 ~ /^[TWBDRi]$/ {print $3}' | sort -u > /tmp/def.$$
nm -D --undefined-only "$APP" | awk '{print $2}' | grep -v '@' \
  | grep -vE '^(__gmon_start__|_ITM_(de)?registerTMCloneTable|__cxa_finalize)$' | sort -u > /tmp/und.$$
while read -r s; do
  grep -qx "$s" /tmp/def.$$ ||
    { echo "FALTA     $s (la aplicación lo usa y el MainDevice no lo tiene)"; mal=1; }
done < /tmp/und.$$
# 2. Lo que la aplicación OFRECE: cada punto de entrada app_* que define tiene que figurar
#    como texto en el ejecutable (es el nombre que le pasa a dlsym). Si no figura, nadie
#    lo va a llamar, y eso no da ningún error al cargar.
for s in $(nm -D --defined-only "$APP" | awk '$2 == "T" && $3 ~ /^app_/ {print $3}'); do
  strings "$MD" | grep -qx "$s" ||
    { echo "SIN LLAMAR $s (la aplicación lo ofrece y el MainDevice no lo conoce)"; mal=1; }
done
# 3. Las bibliotecas que la aplicación necesita, resueltas.
n=$(ldd "$APP" | grep -c 'not found')
[ "$n" -eq 0 ] || { echo "LDD       $n bibliotecas sin resolver"; mal=1; }
rm -f /tmp/def.$$ /tmp/und.$$
[ $mal -eq 0 ] && echo "OK        $(basename "$APP") con $(basename "$MD")"
exit $mal

#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# archivo: 11_ver_nic.sh - recorre el camino BIOS -> DMAR -> grupos -> driver de cada tarjeta de red
# Uso: sudo ./11_ver_nic.sh        (sólo lee; no cambia nada)

echo "== 1. ¿El firmware publicó la tabla DMAR? ¿El kernel activó el IOMMU?"
ls /sys/firmware/acpi/tables/DMAR >/dev/null 2>&1 && echo "DMAR: presente" ||
    echo "DMAR: AUSENTE (en AMD la tabla es IVRS)"
echo "unidades de remapeo: $(ls /sys/class/iommu/ 2>/dev/null | tr '\n' ' ')"
echo "grupos IOMMU: $(ls /sys/kernel/iommu_groups/ 2>/dev/null | wc -l)"
grep -o 'intel_iommu=[^ ]*\|amd_iommu=[^ ]*\|iommu=[^ ]*' /proc/cmdline | tr '\n' ' '; echo

echo "== 2. Cada tarjeta de red PCI: dirección, driver, grupo IOMMU y vecinos de grupo"
for d in /sys/bus/pci/devices/*; do
    [ "$(cat $d/class)" = "0x020000" ] || continue          # 0x020000 = controlador Ethernet
    pci=$(basename $d)
    drv=$(basename "$(readlink $d/driver 2>/dev/null)" 2>/dev/null)
    grp=$(basename "$(readlink $d/iommu_group 2>/dev/null)" 2>/dev/null)
    vec=$(ls $d/iommu_group/devices 2>/dev/null | grep -v "^$pci$" | tr '\n' ' ')
    nic=$(ls $d/net 2>/dev/null)                            # vacío si el kernel no la maneja
    printf '%s  driver=%-9s grupo=%-3s interfaz=%-8s vecinos=[%s]\n' \
           "$pci" "${drv:-ninguno}" "${grp:--}" "${nic:--}" "$vec"
done

echo "== 3. ¿VFIO con IOMMU real o en modo inseguro?"
ls /dev/vfio/ 2>/dev/null | tr '\n' ' '; echo
MODO=/sys/module/vfio/parameters/enable_unsafe_noiommu_mode
echo "enable_unsafe_noiommu_mode=$(cat $MODO 2>/dev/null || echo 'vfio sin cargar, o kernel sin esa opción')"

echo "== 4. Páginas enormes"
grep -E '^HugePages_(Total|Free)|^Hugepagesize' /proc/meminfo

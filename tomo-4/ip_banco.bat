REM SPDX-License-Identifier: GPL-2.0-only
REM Copyright (C) 2026 M. Gabriel Castiglia
REM ip_banco.bat - pone la IP fija de la PC de pruebas. Solo ASCII (capitulo 9 del tomo 2).
REM "Ethernet 2" es el nombre de la tarjeta de la red de prueba: ver con  netsh interface show interface
REM Reemplaza la IP de esa tarjeta. Si antes era automatica, se vuelve con:
REM   netsh interface ipv4 set address name="Ethernet 2" source=dhcp
netsh interface ipv4 set address name="Ethernet 2" static 192.0.2.1 255.255.255.0
REM verificar: la IP tiene que aparecer en la tarjeta correcta, y el DUT responder
netsh interface ipv4 show addresses name="Ethernet 2"
ping -n 2 192.0.2.10

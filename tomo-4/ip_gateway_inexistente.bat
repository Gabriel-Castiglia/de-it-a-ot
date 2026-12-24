REM SPDX-License-Identifier: GPL-2.0-only
REM Copyright (C) 2026 M. Gabriel Castiglia
REM ip_gateway_inexistente.bat - la PC con una puerta de enlace que no existe (192.0.2.2)
REM Reemplaza la IP de esa tarjeta: al terminar, correr ip_banco.bat
netsh interface ipv4 set address name="Ethernet 2" static 192.0.2.100 255.255.255.0 192.0.2.2

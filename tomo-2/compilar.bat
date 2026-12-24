@rem SPDX-License-Identifier: GPL-2.0-only
@rem Copyright (C) 2026 M. Gabriel Castiglia
@echo off
rem compilar.bat - puente de Eclipse a la WSL. Solo caracteres ASCII en este archivo.
setlocal
set EQUIPO_HOST=192.0.2.10
rem WSLENV: lista de variables de Windows que se pasan a la WSL
if defined WSLENV (set WSLENV=%WSLENV%:EQUIPO_HOST) else (set WSLENV=EQUIPO_HOST)
wsl -d <DISTRO_WSL> -u root ./14_compilar_y_desplegar.sh %*
exit /b %ERRORLEVEL%

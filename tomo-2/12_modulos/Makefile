# SPDX-License-Identifier: GPL-2.0-only
# Copyright (C) 2026 M. Gabriel Castiglia
# Makefile - compila solo lo que cambió. Las recetas empiezan con TABULADOR.
# CC con = y no con ?=: make ya trae CC=cc de fábrica, y ?= no lo pisaría.
CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Wpedantic -Wconversion -MMD -MP
LDFLAGS =

# los fuentes; de ahí salen los objetos (main.o sensor.o) y las dependencias
# de headers que escribe -MMD (main.d sensor.d)
SRC := main.c sensor.c
OBJ := $(SRC:.c=.o)
DEP := $(OBJ:.o=.d)
BIN := app

all: $(BIN)

# enlazar: hace falta si cambió algún .o
$(BIN): $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDFLAGS)

# compilar cada .c por separado
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# debug y release se piden sin -j: clean tiene que terminar antes de compilar
debug: CFLAGS += -g -O0 -fsanitize=address,undefined -fno-omit-frame-pointer
debug: LDFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer
debug: clean $(BIN)

release: CFLAGS += -O2 -DNDEBUG
release: clean $(BIN)

clean:
	rm -f $(OBJ) $(DEP) $(BIN)

# si sensor.h cambia, se recompila todo .c que lo incluya
-include $(DEP)

.PHONY: all clean debug release

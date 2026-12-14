# ============================================================================
# KLUTECH EDITOR - Makefile (Open Watcom Toolchain)
# Zieldatei: bin\KHEDIT.EXE (16-Bit MS-DOS)
#
# Hinweis: Die installierte Open Watcom wcc unterstuetzt kein Tiny-
# Speichermodell (Flag -mt existiert nicht). Deshalb wird im Small-
# Modell eine 16-Bit DOS .EXE erzeugt (keine .COM).
# ============================================================================

WATCOM  = d:\\watcom
CC      = $(WATCOM)\\binnt\\wcc.exe
AS      = $(WATCOM)\\binnt\\wasm.exe
LINK    = $(WATCOM)\\binnt\\wlink.exe

SRC_DIR = src\\KHEdit
BIN_DIR = bin
OBJ_DIR = obj

TARGET  = $(BIN_DIR)\\KHEDIT.EXE
MAP     = $(OBJ_DIR)\\khedit.map

CFLAGS  = -ecc -0 -os -wx -zq -I=$(SRC_DIR) -I=$(WATCOM)\\h -I=$(WATCOM)\\h\\nt
AFLAGS  = -0 -mt -zq

all: $(TARGET)

$(OBJ_DIR)\\ui.obj: $(SRC_DIR)\\ui.asm
	@if not exist $(OBJ_DIR) mkdir $(OBJ_DIR)
	$(AS) $(AFLAGS) -fo=$@ $(SRC_DIR)\\ui.asm

$(OBJ_DIR)\\khedit.obj: $(SRC_DIR)\\khedit.c $(SRC_DIR)\\ui.h
	@if not exist $(OBJ_DIR) mkdir $(OBJ_DIR)
	$(CC) $(CFLAGS) -fo=$(OBJ_DIR)\\khedit.obj $(SRC_DIR)\\khedit.c

$(TARGET): $(OBJ_DIR)\\khedit.obj $(OBJ_DIR)\\ui.obj
	@cmd /c "set LIB=$(WATCOM)\\lib286 & $(LINK) system dos name $(TARGET) option quiet option map=$(MAP) file $(OBJ_DIR)\\khedit.obj,$(OBJ_DIR)\\ui.obj"

clean:
	-@if exist $(OBJ_DIR)\\khedit.obj del $(OBJ_DIR)\\khedit.obj
	-@if exist $(OBJ_DIR)\\ui.obj del $(OBJ_DIR)\\ui.obj
	-@if exist $(OBJ_DIR)\\khedit.map del $(OBJ_DIR)\\khedit.map
	-@if exist $(TARGET) del $(TARGET)
	-@if exist $(OBJ_DIR) rmdir $(OBJ_DIR)
	@echo [OK] Bereinigung abgeschlossen.
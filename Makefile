CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic
SOURCES := $(wildcard src/*.c)

ifeq ($(OS),Windows_NT)
TARGET := assembler.exe
ENTRY_FLAGS := -municode
else
TARGET := assembler
endif

.PHONY: all
all: $(TARGET)

$(TARGET): $(SOURCES) src/assembler.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(ENTRY_FLAGS) $(SOURCES) $(LDFLAGS) -o $@

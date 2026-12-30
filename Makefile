CC ?= cc

ifeq ($(OS),Windows_NT)
    EXEEXT := .exe
else
    EXEEXT :=
endif

TARGET := build/entropy_analyzer$(EXEEXT)
SOURCES := main.c $(wildcard source/*.c)
HEADERS := $(wildcard include/*.h) third_party/stb_image.h

CPPFLAGS ?=
CPPFLAGS += -Iinclude

CFLAGS ?= -O2
CFLAGS += -std=c17 -Wall -Wextra

LDLIBS += -lz -lm

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(SOURCES) $(HEADERS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $(LDFLAGS) $(LDLIBS) -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -rf build

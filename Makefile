UNAME_S := $(shell uname -s 2>/dev/null || echo Windows)

ifeq ($(OS),Windows_NT)
  CC       ?= gcc
  CFLAGS   ?= -O2 -Wall -Wextra -Wpedantic -std=c11
  LDFLAGS  ?= -lwlanapi -liphlpapi -lws2_32 -lm
  TARGET   := wifimeter.exe
  SRCS     := wifimeter.c
else ifeq ($(UNAME_S),Darwin)
  CC       ?= clang
  CFLAGS   ?= -O2 -Wall -Wextra -Wpedantic -std=c11
  OBJCFLAGS ?= -O2 -Wall -Wextra -fobjc-arc
  LDFLAGS  ?= -framework CoreWLAN -framework Foundation -lm
  TARGET   := wifimeter
  SRCS     := wifimeter.c platform_macos.m
else
  CC       ?= gcc
  CFLAGS   ?= -O2 -Wall -Wextra -Wpedantic -std=c11
  LDFLAGS  ?= -lm
  TARGET   := wifimeter
  SRCS     := wifimeter.c
endif

PREFIX ?= $(HOME)/.local

.PHONY: all clean install uninstall

all: $(TARGET)

ifeq ($(UNAME_S),Darwin)
wifimeter.o: wifimeter.c wifimeter_types.h
	$(CC) $(CFLAGS) -c -o $@ wifimeter.c

platform_macos.o: platform_macos.m wifimeter_types.h
	$(CC) $(OBJCFLAGS) -c -o $@ platform_macos.m

$(TARGET): wifimeter.o platform_macos.o
	$(CC) -o $@ wifimeter.o platform_macos.o $(LDFLAGS)
else
$(TARGET): wifimeter.c wifimeter_types.h
	$(CC) $(CFLAGS) -o $@ wifimeter.c $(LDFLAGS)
endif

install: $(TARGET)
	install -d $(PREFIX)/bin
	install -m 755 $(TARGET) $(PREFIX)/bin/$(TARGET)

uninstall:
	rm -f $(PREFIX)/bin/$(TARGET)

clean:
	rm -f wifimeter wifimeter.exe wifimeter.o platform_macos.o

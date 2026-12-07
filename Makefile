UNAME_S := $(shell uname -s 2>/dev/null || echo Windows)

ifeq ($(OS),Windows_NT)
  CC       ?= gcc
  WINDRES  ?= windres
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

ifeq ($(OS),Windows_NT)
wifimeter_res.o: wifimeter.rc assets/wifimeter.ico
	$(WINDRES) wifimeter.rc -O coff -o $@

$(TARGET): wifimeter.c wifimeter_types.h wifimeter_res.o
	$(CC) $(CFLAGS) -o $@ wifimeter.c wifimeter_res.o $(LDFLAGS)
else ifeq ($(UNAME_S),Darwin)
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
	install -d $(PREFIX)/share/icons/hicolor/scalable/apps
	install -m 644 assets/wifimeter.svg $(PREFIX)/share/icons/hicolor/scalable/apps/wifimeter.svg
	install -d $(PREFIX)/share/icons/hicolor/512x512/apps
	install -m 644 assets/wifimeter-icon.png $(PREFIX)/share/icons/hicolor/512x512/apps/wifimeter.png

uninstall:
	rm -f $(PREFIX)/bin/$(TARGET)
	rm -f $(PREFIX)/share/icons/hicolor/scalable/apps/wifimeter.svg
	rm -f $(PREFIX)/share/icons/hicolor/512x512/apps/wifimeter.png

clean:
	rm -f wifimeter wifimeter.exe wifimeter.o platform_macos.o wifimeter_res.o wifimeter.res

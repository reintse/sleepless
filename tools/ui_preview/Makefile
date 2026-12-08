# Desktop preview of the sleepless screens (Linux or macOS).
# Needs a C compiler and FreeType (Debian/Ubuntu: libfreetype-dev; macOS: brew install freetype).

UI      := ../../app/source/ui
FONTS   := $(abspath ../../app/assets/fonts)
CC      ?= cc
CFLAGS  += -O2 -Wall -Wextra -Wno-missing-field-initializers -std=c99 -D_DEFAULT_SOURCE \
           -DFONT_DIR=\"$(FONTS)\" $(shell pkg-config --cflags freetype2)
LDLIBS  += $(shell pkg-config --libs freetype2) -lm

SRCS    := preview.c $(wildcard $(UI)/*.c)

preview: $(SRCS) $(wildcard $(UI)/*.h)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDLIBS)

clean:
	rm -f preview *.ppm *.png

.PHONY: clean

# Desktop preview of the sleepless screens (Linux or macOS).
# Needs a C compiler and FreeType (Debian/Ubuntu: libfreetype-dev; macOS: brew install freetype).

UI      := ../../app/source/ui
FONTS   := $(abspath ../../app/assets/fonts)
CC      ?= cc
CFLAGS  += -O2 -Wall -Wextra -Wno-missing-field-initializers -std=c99 -D_DEFAULT_SOURCE \
           -DFONT_DIR=\"$(FONTS)\" $(shell pkg-config --cflags freetype2)
LDLIBS  += $(shell pkg-config --libs freetype2) -lm -lpthread

SRCS    := preview.c $(wildcard $(UI)/*.c) ../../app/source/third_party/qrcodegen/qrcodegen.c
SQLITE  := ../../app/source/third_party/sqlite3.c
SQLITE_FLAGS := -DSQLITE_OS_OTHER=1 -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_OMIT_WAL \
                -DSQLITE_TEMP_STORE=3 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_OMIT_DEPRECATED -DSQLITE_OMIT_LOCALTIME \
                -DSQLITE_OMIT_SHARED_CACHE -DSQLITE_DQS=0 -O2 -w

preview: $(SRCS) $(wildcard $(UI)/*.h) sqlite3.o
	$(CC) $(CFLAGS) -o $@ $(SRCS) sqlite3.o $(LDLIBS)

# Built once: it is large and never changes.
sqlite3.o: $(SQLITE)
	$(CC) $(SQLITE_FLAGS) -c -o $@ $<

clean:
	rm -f preview sqlite3.o *.ppm *.png

.PHONY: clean

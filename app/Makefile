# Builds the sleepless app package (.pkg).
# Based on the OpenOrbis hello_world sample and Apollo Save Tool's Makefile.
# Needs: OO_PS4_TOOLCHAIN. Before building, CI also places:
#   assets/misc/sleepless_tracker.prx    (built from ../plugin; create-gp4 only knows audio, fonts, images, misc and videos)
#   sce_sys/icon0.png                    (made by ../tools/make_icon.py)
#   sce_sys/about/right.sprx             (standard homebrew file)
#   sce_module/libc.prx, libSceFios2.prx  (startup libraries every OpenOrbis app needs)

TITLE      := sleepless
VERSION    := 01.02
TITLE_ID   := SLPL00001
CONTENT_ID := IV0000-SLPL00001_00-SLEEPLESS0000000

LIBS       := -lc -lkernel -lSceUserService -lSceSystemService -lSceVideoOut -lSceAudioOut -lScePad -lSceSysmodule -lSceNet -lSceNetCtl -lSceFreeType -lSDL2

EXTRAFLAGS := -fcolor-diagnostics -Wall -D__PS4__ -DSL_GWM_VERSION=\"$(VERSION)\"

ASSETS     := $(wildcard assets/**/*)
LIBMODULES := $(wildcard sce_module/*)

TOOLCHAIN  := $(OO_PS4_TOOLCHAIN)
PROJDIR    := source
INTDIR     := build

CFILES     := $(wildcard $(PROJDIR)/*.c) $(wildcard $(PROJDIR)/ui/*.c)
OBJS       := $(patsubst $(PROJDIR)/%.c, $(INTDIR)/%.o, $(CFILES)) $(INTDIR)/third_party/sqlite3.o \
              $(INTDIR)/third_party/qrcodegen/qrcodegen.o

# SQLite (public domain) reads the console's databases. It has no file code of
# its own here: ui/sqlvfs.c gives it read-only access to files.
SQLITE_FLAGS := -DSQLITE_OS_OTHER=1 -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_OMIT_WAL \
                -DSQLITE_TEMP_STORE=3 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_OMIT_DEPRECATED -DSQLITE_OMIT_LOCALTIME \
                -DSQLITE_OMIT_SHARED_CACHE -DSQLITE_DQS=0 -O2 -w

CFLAGS     := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -c $(EXTRAFLAGS) -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include
LDFLAGS    := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr -L$(TOOLCHAIN)/lib $(LIBS) $(TOOLCHAIN)/lib/crt1.o

_unused    := $(shell mkdir -p $(INTDIR)/ui $(INTDIR)/third_party/qrcodegen)

UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
	CC   := clang
	LD   := ld.lld
	CDIR := linux
endif
ifeq ($(UNAME_S),Darwin)
	CC   := /usr/local/opt/llvm/bin/clang
	LD   := /usr/local/opt/llvm/bin/ld.lld
	CDIR := macos
endif

.PHONY: all clean
.DEFAULT_GOAL := all

all: $(CONTENT_ID).pkg

$(CONTENT_ID).pkg: pkg.gp4
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core pkg_build $< .

pkg.gp4: eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png $(LIBMODULES) $(ASSETS)
	$(TOOLCHAIN)/bin/$(CDIR)/create-gp4 -out $@ --content-id=$(CONTENT_ID) --files "$^"

sce_sys/param.sfo: Makefile
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_new $@
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ APP_TYPE --type Integer --maxsize 4 --value 1
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ ATTRIBUTE --type Integer --maxsize 4 --value 0
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ CATEGORY --type Utf8 --maxsize 4 --value 'gd'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ SYSTEM_VER --type Integer --maxsize 4 --value 0
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(TOOLCHAIN)/bin/$(CDIR)/PkgTool.Core sfo_setentry $@ VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'

eboot.bin: $(OBJS)
	$(LD) $(OBJS) -o $(INTDIR)/sleepless.elf $(LDFLAGS)
	$(TOOLCHAIN)/bin/$(CDIR)/create-fself -in=$(INTDIR)/sleepless.elf -out=$(INTDIR)/sleepless.oelf --eboot "eboot.bin" --paid 0x3800000000000011

$(INTDIR)/third_party/sqlite3.o: $(PROJDIR)/third_party/sqlite3.c
	$(CC) $(CFLAGS) $(SQLITE_FLAGS) -o $@ $<

# QR codes for linking gowithme.club (MIT, Project Nayuki).
$(INTDIR)/third_party/qrcodegen/qrcodegen.o: $(PROJDIR)/third_party/qrcodegen/qrcodegen.c
	$(CC) $(CFLAGS) -O2 -w -o $@ $<

$(INTDIR)/%.o: $(PROJDIR)/%.c
	$(CC) $(CFLAGS) -MMD -MP -o $@ $<

# Rebuild a file when a header it includes changes.
-include $(OBJS:.o=.d)

clean:
	rm -f $(CONTENT_ID).pkg pkg.gp4 sce_sys/param.sfo eboot.bin
	rm -rf $(INTDIR)

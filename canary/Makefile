# Builds the sleepless canary (sleepless_canary.prx): a tiny module that only writes one file,
# used to check that the PS4 home screen can load our code and write to /data.
# Based on GoldHEN's plugin_template Makefile.
# Needs: OO_PS4_TOOLCHAIN (OpenOrbis toolchain) and GOLDHEN_SDK (built GoldHEN Plugin SDK).

OUTPUT_PRX := sleepless_canary
BIN_DIR    := bin
TARGET     := $(BIN_DIR)/$(OUTPUT_PRX)

# Set TEST_NOTIFY=0 to build without the "tracking started" notification.
TEST_NOTIFY ?= 1

LIBS := -lkernel

EXTRAFLAGS := -DSL_TEST_NOTIFY=$(TEST_NOTIFY) -fcolor-diagnostics -Wall

TOOLCHAIN := $(OO_PS4_TOOLCHAIN)
GH_SDK    := $(GOLDHEN_SDK)
PROJDIR   := source
INTDIR    := build

CFILES := $(wildcard $(PROJDIR)/*.c)
OBJS   := $(patsubst $(PROJDIR)/%.c, $(INTDIR)/%.o, $(CFILES))

CFLAGS  := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -c $(EXTRAFLAGS) -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include -I$(GH_SDK)/include
LDFLAGS := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x -e _init --eh-frame-hdr -L$(TOOLCHAIN)/lib -L$(GH_SDK) $(LIBS)

_unused := $(shell mkdir -p $(INTDIR) $(BIN_DIR))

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

all: $(TARGET).prx

$(TARGET).prx: $(OBJS)
	$(LD) $(GH_SDK)/build/crtprx.o $(INTDIR)/*.o -o $(TARGET).elf $(LDFLAGS)
	$(TOOLCHAIN)/bin/$(CDIR)/create-fself -in=$(TARGET).elf -out=$(TARGET).oelf --lib=$(TARGET).prx --paid 0x3800000000000011

$(INTDIR)/%.o: $(PROJDIR)/%.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -rf $(INTDIR) $(BIN_DIR)

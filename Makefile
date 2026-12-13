# PS5-mDNS
# Requires the PS5 Payload SDK: https://github.com/ps5-payload-dev/sdk

.DEFAULT_GOAL := all

CC_HOST ?= cc
SRC := src/ps5-mDNS.c
ELF := dist/ps5-mDNS.elf
HOST_BIN := ps5-mDNS-linux

ifeq ($(strip $(MAKECMDGOALS)),)
NEED_PS5_SDK := yes
else
NEED_PS5_SDK := $(filter-out clean host,$(MAKECMDGOALS))
endif

ifneq ($(strip $(NEED_PS5_SDK)),)
ifndef PS5_PAYLOAD_SDK
$(error PS5_PAYLOAD_SDK is not set. Install the PS5 Payload SDK and set this environment variable to its installation directory)
endif

ifeq ($(wildcard $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk),)
$(error No toolchain/prospero.mk found under '$(PS5_PAYLOAD_SDK)'. Check the PS5_PAYLOAD_SDK path)
endif

include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
endif

CFLAGS += -Wall -Wextra -O2 -g

.PHONY: all clean host

all: $(ELF)

$(ELF): $(SRC) | dist
	$(CC) $(CFLAGS) -o $@ $^

dist:
	mkdir -p $@

host:
	$(CC_HOST) -Wall -Wextra -O2 -o $(HOST_BIN) $(SRC)

clean:
	rm -f $(ELF) $(HOST_BIN)

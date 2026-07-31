ROMNAME := n64_ambient_granulator
BUILD_DIR := build

ifeq ($(N64_INST),)
$(error N64_INST is not set; run scripts/build.sh through the project toolchain)
endif

include $(N64_INST)/include/n64.mk

C_FILES := $(shell find src -name '*.c')
OBJS := $(addprefix $(BUILD_DIR)/,$(C_FILES:.c=.o))

CFLAGS += -Iinclude -Wall -Wextra -Wshadow -Wconversion

all: $(ROMNAME).z64

filesystem/sample_bank.bin: tools/build-sample-bank.mjs
	node tools/build-sample-bank.mjs

$(BUILD_DIR)/$(ROMNAME).dfs: filesystem/sample_bank.bin
$(BUILD_DIR)/$(ROMNAME).dfs: $(wildcard filesystem/*)

$(BUILD_DIR)/$(ROMNAME).elf: $(OBJS)

$(ROMNAME).z64: N64_ROM_TITLE = "Ambient Granulator"
$(ROMNAME).z64: N64_ROM_SAVETYPE = eeprom4k
$(ROMNAME).z64: $(BUILD_DIR)/$(ROMNAME).dfs

clean:
	$(RM) -r $(BUILD_DIR) $(ROMNAME).z64 filesystem/sample_bank.bin

.PHONY: all clean

ifneq ($(wildcard $(BUILD_DIR)),)
-include $(shell find $(BUILD_DIR) -name '*.d')
endif

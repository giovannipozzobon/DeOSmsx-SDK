# DeOSmsx SDK -- build DeOSmsx applications (.DXA) with SDCC and Python 3
#
#   make              build/<NAME>.DXA for every folder in apps/ and examples/
#                     (NAME = the folder's name in capitals, at most 8 letters)
#   make disk         build/disk/: DeOSmsx (bin/), the applications and the
#                     MSX-DOS 2 or Nextor system files from $(DOS) -- a folder
#                     openMSX mounts as drive A
#   make run          openMSX with build/disk (tools/run.sh)
#   make clean
#
# Your application: make a folder apps/<name>/ with its .c files (see
# examples/ and docs/API.md) and run make. In the same folder, optional:
#   <NAME>.DXI   its icon, put into the .DXA (docs/API.md, 5b)
#   TYPES        the files it opens, one line such as  TXT:TEXT LOG:TEXT
#                (docs/API.md, 5)
#   <NAME>.DXH   its help, copied next to the .DXA by make disk

DOS     ?= dos

CC      = sdcc
AS      = sdasz80
PY      = python3
BUILD   = build
OBJ     = $(BUILD)/obj

CFLAGS  = -mz80 --std-c11 --opt-code-size -Iinclude -Isrc
LDFLAGS = -mz80 --no-std-crt0 --code-loc 0x8010 --data-loc 0xB000
CRT0    = $(OBJ)/dxa_crt0.rel

APPS    = $(notdir $(patsubst %/,%,$(wildcard apps/*/ examples/*/)))
upper   = $(shell echo $(1) | tr a-z A-Z)
DXAS    = $(foreach a,$(APPS),$(BUILD)/$(call upper,$(a)).DXA)

all: $(DXAS)

$(CRT0): src/dxa_crt0.s
	mkdir -p $(OBJ)
	$(AS) -o $@ $<

# APP_RULES(folder, name, NAME)
define APP_RULES
$(2)_SRC = $$(wildcard $(1)/*.c)
$(2)_REL = $$(patsubst $(1)/%.c,$(OBJ)/$(2)/%.rel,$$($(2)_SRC))

$(OBJ)/$(2)/%.rel: $(1)/%.c include/deos.h include/deosapi.h include/fpick.h src/fpick.c
	mkdir -p $(OBJ)/$(2)
	$(CC) $(CFLAGS) -c $$< -o $$@

$(OBJ)/$(2).ihx: $(CRT0) $$($(2)_REL)
	$(CC) $(LDFLAGS) -o $$@ $(CRT0) $$($(2)_REL)

$(BUILD)/$(3).DXA: $(OBJ)/$(2).ihx tools/ihx2com.py $$(wildcard $(1)/$(3).DXI $(1)/TYPES)
	$(PY) tools/ihx2com.py $$< $$@ --base 0x8000 --top 0xB000 --data 0xB000 \
	    --map $(OBJ)/$(2).map --dataend 0xC000 --info \
	    $$(if $$(wildcard $(1)/$(3).DXI),--icon $(1)/$(3).DXI) \
	    $$(if $$(wildcard $(1)/TYPES),--types "$$(shell grep -v '^#' $(1)/TYPES)")
endef
$(foreach a,$(APPS),$(eval $(call APP_RULES,$(firstword $(wildcard apps/$(a) examples/$(a))),$(a),$(call upper,$(a)))))

# openMSX writes the changes back into build/disk: it starts again each time
disk: all
	@[ -f "$(DOS)/COMMAND2.COM" ] || { echo "put COMMAND2.COM and NEXTOR.SYS (or MSXDOS2.SYS) in $(DOS)/ (see README.md)"; exit 1; }
	rm -rf $(BUILD)/disk
	mkdir -p $(BUILD)/disk
	cp $(DOS)/COMMAND2.COM $(BUILD)/disk/
	for f in NEXTOR.SYS MSXDOS2.SYS; do [ -f "$(DOS)/$$f" ] && cp "$(DOS)/$$f" $(BUILD)/disk/ || true; done
	cp bin/DEOS.COM bin/DEOS.SYS bin/*.DXA bin/TYPES.CFG $(BUILD)/disk/
	cp $(DXAS) $(BUILD)/disk/
	cp bin/*.DXH $(BUILD)/disk/
	for f in apps/*/*.DXH examples/*/*.DXH; do [ -f "$$f" ] && cp "$$f" $(BUILD)/disk/ || true; done

run: disk
	tools/run.sh

clean:
	rm -rf $(BUILD)

.PHONY: all disk run clean

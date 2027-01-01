# The ROM. Needs build/pack.bin from tools/bake, see build.sh.
DEVKITPRO ?= /opt/devkitpro
P := $(DEVKITPRO)/devkitARM/bin/arm-none-eabi-
B := build/rom
ARCH := -mcpu=arm7tdmi -mthumb-interwork
FLAGS := $(ARCH) -O2 -std=gnu++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics \
	-ffp-contract=off -fno-strict-aliasing -fwrapv -fsigned-char -ffunction-sections \
	-fdata-sections -w -DELMA_GBA -MMD
# Shown in the help and written to the header of the ROM, 1.00 as 100:
VERSION := $(shell sed -n 's/.*define PORT_VERSION "\(.*\)"/\1/p' ../../port/version.h)
ifdef PROFILE
B := build/profile
FLAGS += -DPROFILE
endif
# Saves in the flash chip of the ROM, see README.md:
ifdef BATTERYLESS
B := build/batteryless
FLAGS += -DBATTERYLESS
endif
# The arithmetic of doubles and the divisions are from libgcc, moved to the fast memory:
LIBGCC := $(shell $(P)gcc $(ARCH) -marm -print-libgcc-file-name)
SOFT := $(addprefix $(B)/soft/,_arm_addsubdf3.o _arm_muldivdf3.o _arm_muldf3.o _arm_cmpdf2.o _arm_fixdfsi.o _divsi3.o _udivsi3.o)
PHYS := $(B)/phys.o $(B)/trig.o $(B)/softfp.o $(SOFT)
GAME := $(addprefix $(B)/,main.o video.o sound.o menu.o save.o) $(if $(BATTERYLESS),$(B)/flash.o)

all: $(if $(BATTERYLESS),build/elma-batteryless.gba,$(if $(PROFILE),build/elma-profile.gba,build/elma.gba))
test: build/phystest.gba

build/elma.elf build/elma-profile.elf build/elma-batteryless.elf: $(GAME)
build/phystest.elf: $(B)/testmain.o
build/%.elf: $(PHYS) $(B)/pack.o
	$(P)g++ $(ARCH) -specs=gba.specs -Wl,--gc-sections,-Map,$(@:.elf=.map) $^ -o $@

build/%.gba: build/%.elf
	$(P)objcopy -O binary $< $@
	$(DEVKITPRO)/tools/bin/gbafix $@ -tELASTOMANIA -cELMA -r$(subst .,,$(VERSION)) >/dev/null
	@$(P)size $<
	@if [ -n "$(BATTERYLESS)" ] && [ $$(wc -c < $@) -gt 16515072 ]; then \
		rm $@; echo "The ROM is too big, its end is the place of the save"; exit 1; fi

$(B)/soft/%.o: | $(B)/soft
	@cd $(B)/soft && $(P)ar x $(LIBGCC) $*.o && \
		$(P)objcopy --rename-section .text=.iwram.text --redefine-sym __aeabi_dadd=lib_dadd \
			--redefine-sym __aeabi_dsub=lib_dsub $*.o

# The physics is ARM code, the rest Thumb unless it says IWRAMCODE:
$(B)/phys.o: src/phys.cpp | $(B)/soft
	$(P)g++ $(FLAGS) -marm -c $< -o $@
$(B)/trig.o: src/trig.cpp | $(B)/soft
	$(P)g++ $(FLAGS) -fno-function-sections -marm -c $< -o $@
	$(P)objcopy --rename-section .text=.iwram.text $@
# Runs while the ROM can not be read, so all of it has to be in EWRAM:
$(B)/flash.o: src/flash.cpp | $(B)/soft
	$(P)g++ $(FLAGS) -fno-function-sections -fno-jump-tables -fno-tree-loop-distribute-patterns -mthumb -c $< -o $@
	@if $(P)nm -u $@ | grep .; then rm $@; echo "flash.cpp must not call other code"; exit 1; fi
	@if $(P)size -A $@ | grep '^\.rodata'; then rm $@; echo "flash.cpp must not have constants in the ROM"; exit 1; fi
	$(P)objcopy --rename-section .text=.ewram.text $@
$(B)/softfp.o: src/softfp.s | $(B)/soft
	$(P)gcc $(ARCH) -c $< -o $@
$(B)/pack.o: src/pack.s build/pack.bin | $(B)/soft
	$(P)gcc $(ARCH) -Wa,-Ibuild -c $< -o $@
$(B)/%.o: src/%.cpp | $(B)/soft
	$(P)g++ $(FLAGS) -mthumb -c $< -o $@
$(B)/soft:
	mkdir -p $@

.PRECIOUS: build/%.elf $(B)/soft/%.o
.PHONY: all test
-include $(wildcard $(B)/*.d)

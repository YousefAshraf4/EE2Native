# Needs the PS2DEV toolchain: https://github.com/ps2dev/ps2dev
# The finished programs are in the folder disc, so the tests do not need it.
CC = mips64r5900el-ps2-elf-gcc
CFLAGS = -O2 -G0 -Wall -D_EE -I$(PS2SDK)/ee/include -I$(PS2SDK)/common/include
LINK = -T$(PS2SDK)/ee/startup/linkfile -L$(PS2SDK)/ee/lib -Wl,-zmax-page-size=128
DISC = disc

all: $(DISC)/LOADER.ELF $(DISC)/SECOND.ELF $(DISC)/STAGE1.BIN $(DISC)/STAGE2.BIN

$(DISC)/LOADER.ELF: main.c stage.h
	$(CC) $(CFLAGS) $(LINK) -o loader.elf main.c -ldebug
	mips64r5900el-ps2-elf-strip -s -o $@ loader.elf

$(DISC)/SECOND.ELF: second.c
	$(CC) $(CFLAGS) $(LINK) -o second.elf second.c -ldebug
	mips64r5900el-ps2-elf-strip -s -o $@ second.elf

$(DISC)/STAGE%.BIN: stage.c stage.ld $(DISC)/LOADER.ELF
	$(CC) $(CFLAGS) -DSTAGE=$* -nostdlib -Tstage.ld -Wl,-R,loader.elf -o stage$*.elf stage.c
	mips64r5900el-ps2-elf-objcopy -O binary stage$*.elf $@

clean:
	rm -f *.elf $(DISC)/*.ELF $(DISC)/*.BIN

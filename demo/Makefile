# Needs the PS2DEV toolchain: https://github.com/ps2dev/ps2dev
EE_BIN = demo.elf
EE_OBJS = demo.o
EE_LIBS = -ldraw -lgraph -lmath3d -lpacket -ldma

all: $(EE_BIN)
	$(EE_STRIP) --strip-debug $(EE_BIN)

clean:
	rm -f $(EE_BIN) $(EE_OBJS)

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal

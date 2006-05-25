# MM (mighty micro), svn r977: a kernel of its own. What depends on the machine
# is in arch: so far that's Linux, where the kernel is an ordinary (32-bit)
# program. GPREFIX is the prefix of the compiler for that machine
C_CODE = main.c system.c arch/main.c cap/main.c ip/main.c mm/main.c mm/virt.c \
	task/main.c
CLEAN = mm-linux

all: mm-linux

INSTALL_BINS = mm-linux
INSTALL_LIBS =
INSTALL_HEADERS =

CFLAGS += -Iinclude -m32

include $(BUILD_HELPERS)/Makefile.common

# (it uses the C library)
CFLAGS := $(filter-out -ffreestanding -nostdinc -nostdlib,$(CFLAGS)) -D_GNU_SOURCE

mm-linux: $(ALL_OBJS)
	@echo Linking $(@)...
	$(Q)$(GCC) -m32 -no-pie -o $(@) $(OBJECTS) -lpthread

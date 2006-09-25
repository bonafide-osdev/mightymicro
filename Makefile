# MM (mighty micro), svn r977: a kernel of its own. What depends on the machine
# is in arch-$(ARCH):
# - linux: the kernel is an ordinary (32-bit) program
# - x86 (svn r1038): it's started by GRUB
# GPREFIX is the prefix of the compiler for that machine
ARCH ?= linux
C_CODE = main.c system.c \
	cap/main.c \
	ip/ipc.c ip/ipmm.c ip/main.c \
	mm/main.c mm/user.c mm/virt.c \
	task/main.c task/process.c task/queue.c task/scheduler.c task/sleep.c \
	task/thread.c

INSTALL_LIBS =
INSTALL_HEADERS =
CFLAGS += -Iinclude -DARCH_$(ARCH)

ifeq ($(ARCH),linux)
# ---- Linux ----
C_CODE += arch-linux/main.c arch-linux/paging.c
# Tests, each a program of its own
TEST_CODE = mm/test.cc task/test.cc
MM_TEST_OBJS = mm/main.o mm/virt.o arch-linux/paging.o mm/test.o
TASK_TEST_OBJS = task/queue.o task/test.o
PROGRAMS = mm-linux mm-test task-test
CLEAN = $(PROGRAMS) $(TEST_CODE:.cc=.o) $(TEST_CODE:.cc=.deps)

all: $(PROGRAMS)

INSTALL_BINS = $(PROGRAMS)

CFLAGS += -m32
CXXFLAGS += -Iinclude -DARCH_$(ARCH) -m32

include $(BUILD_HELPERS)/Makefile.common

# (it uses the C library, and the tests the C++ one)
CFLAGS := $(filter-out -ffreestanding -nostdinc -nostdlib,$(CFLAGS)) -D_GNU_SOURCE
CXXFLAGS := $(filter-out -ffreestanding -nostdinc -nostdlib -fno-rtti -fno-exceptions,$(CXXFLAGS)) \
	-D_GNU_SOURCE
-include $(TEST_CODE:.cc=.deps)

mm-linux: $(ALL_OBJS)
	@echo Linking $(@)...
	$(Q)$(GCC) -m32 -no-pie -o $(@) $(OBJECTS) -lpthread

mm-test: $(MM_TEST_OBJS)
	@echo Linking $(@)...
	$(Q)$(GPP) -m32 -no-pie -o $(@) $(MM_TEST_OBJS) -lpthread

task-test: $(TASK_TEST_OBJS)
	@echo Linking $(@)...
	$(Q)$(GPP) -m32 -no-pie -o $(@) $(TASK_TEST_OBJS) -lpthread

else
# ---- x86 ----
C_CODE += lib/main.c $(addprefix arch-x86/, apic.c int.c ioapic.c main.c memfunc.c \
	multiboot.c paging.c phys.c pic.c tasks.c)
ASM_CODE = $(addprefix arch-x86/, start.s helpers.s interrupts.s thread_start.s)
CFLAGS += -Iarch-x86/include
KERNELS = kernel kernel-initldr
CLEAN = $(foreach k,$(KERNELS),$(k).bin $(k).elf $(k).elf.map)

all: $(KERNELS:=.bin)

INSTALL_BINS = $(KERNELS:=.bin)

include $(BUILD_HELPERS)/Makefile.common

# Flat images, which only differ in where they are in memory:
# - kernel: the multiboot header says where GRUB is to load it
# - kernel-initldr (svn r1112): GRUB loads it for initldr, which maps it there
kernel.elf: BASE = 0x100000
kernel-initldr.elf: BASE = 0xFE000000
$(KERNELS:=.elf): $(ALL_OBJS) arch-x86/link.ld
	@echo Linking $(@)...
	$(Q)$(LD) --oformat elf32-i386 --no-warn-rwx-segments --defsym kernel_base=$(BASE) -o $(@) \
		-T arch-x86/link.ld -Map $(@).map $(OBJECTS)

$(KERNELS:=.bin): %.bin: %.elf
	@echo Making $(@)...
	$(Q)$(OBJCOPY) -O binary $(<) $(@)
endif

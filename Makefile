# MM (mighty micro), svn r977: a kernel of its own. What depends on the machine
# is in arch-$(ARCH):
# - linux: the kernel is an ordinary program
# - x86 (svn r1038): it's started by initldr (since svn r1119)
# - AMD64 (svn r1344): the same, and most of that is in arch-x86
# (user/ is the system calls: there's nothing to run programs in on Linux)
# (BITS=64 makes that a 64-bit one, to test what isn't for a machine with)
# GPREFIX is the prefix of the compiler for that machine
ARCH ?= linux
C_CODE = main.c system.c random/main.c \
	cap/main.c \
	ip/ipc.c ip/ipmm.c ip/main.c \
	mm/main.c mm/user.c mm/virt.c \
	regions/main.c \
	task/main.c task/print.c task/process.c task/queue.c task/scheduler.c task/sleep.c \
	task/thread.c task/loader.c task/collector.c

INSTALL_LIBS =
INSTALL_HEADERS =
CFLAGS += -Iinclude -DARCH_$(ARCH)

ifeq ($(ARCH),linux)
# ---- Linux ----
C_CODE += arch-linux/main.c arch-linux/paging.c
# Tests, each a program of its own
TEST_CODE = mm/test.cc regions/test.cc task/test.cc random/test.cc
MM_TEST_OBJS = mm/main.o mm/virt.o regions/main.o arch-linux/paging.o mm/test.o
REGION_TEST_OBJS = mm/main.o mm/virt.o regions/main.o arch-linux/paging.o regions/test.o
TASK_TEST_OBJS = task/queue.o task/test.o
RANDOM_TEST_OBJS = random/test.o # (main.c's in it)
PROGRAMS = mm-linux mm-test region-test task-test random-test
CLEAN = $(PROGRAMS) $(TEST_CODE:.cc=.o) $(TEST_CODE:.cc=.deps)

all: $(PROGRAMS)

INSTALL_BINS = $(PROGRAMS)

BITS ?= 32
CFLAGS += -m$(BITS)
CXXFLAGS += -Iinclude -DARCH_$(ARCH) -m$(BITS)

include $(BUILD_HELPERS)/Makefile.common

# (it uses the C library, and the tests the C++ one)
CFLAGS := $(filter-out -ffreestanding -nostdinc -nostdlib,$(CFLAGS)) -D_GNU_SOURCE
CXXFLAGS := $(filter-out -ffreestanding -nostdinc -nostdlib -fno-rtti -fno-exceptions,$(CXXFLAGS)) \
	-D_GNU_SOURCE
-include $(TEST_CODE:.cc=.deps)

mm-linux: $(ALL_OBJS)
	@echo Linking $(@)...
	$(Q)$(GCC) -m$(BITS) -no-pie -o $(@) $(OBJECTS) -lpthread

mm-test: $(MM_TEST_OBJS)
	@echo Linking $(@)...
	$(Q)$(GPP) -m$(BITS) -no-pie -o $(@) $(MM_TEST_OBJS) -lpthread

region-test: $(REGION_TEST_OBJS)
	@echo Linking $(@)...
	$(Q)$(GPP) -m$(BITS) -no-pie -o $(@) $(REGION_TEST_OBJS) -lpthread

task-test: $(TASK_TEST_OBJS)
	@echo Linking $(@)...
	$(Q)$(GPP) -m$(BITS) -no-pie -o $(@) $(TASK_TEST_OBJS) -lpthread

random-test: $(RANDOM_TEST_OBJS)
	@echo Linking $(@)...
	$(Q)$(GPP) -m$(BITS) -no-pie -o $(@) $(RANDOM_TEST_OBJS) -lpthread

else
# ---- x86, AMD64 ----
C_CODE += lib/main.c $(addprefix arch-x86/, apic.c cmos.c cpuid.c debug.c fpu.c int.c ioapic.c main.c memfunc.c \
	multiboot.c paging.c phys.c pic.c screen.c smp.c tasks.c tss.c) arch-$(ARCH)/regs.c \
	$(addprefix user/, modules.c support.c syscalls.c)
ASM_CODE = $(addprefix arch-$(ARCH)/, start.s interrupts.s thread_start.s)
CFLAGS += -Iarch-x86/include
ifeq ($(ARCH),AMD64)
# (it's in the last 2 gig. Interrupts use the stack that's running, and the only thing that
# uses the FPU and SSE is programs)
CFLAGS += -mcmodel=kernel -mno-red-zone -mgeneral-regs-only
LDFLAGS = --oformat elf64-x86-64 -z max-page-size=4096
WORD = dq
else
LDFLAGS = --oformat elf32-i386
WORD = dd
endif
CLEAN = kernel.bin kernel.elf kernel.elf.map ksyms.elf ksyms.elf.map ksyms.s ksyms.o

all: kernel.bin

INSTALL_BINS = kernel.bin

include $(BUILD_HELPERS)/Makefile.common

# (backtraces follow the frame pointers, which the helpers leave out)
CFLAGS += -fno-omit-frame-pointer

# It's linked twice: ksyms.elf has an empty table of the kernel's functions
# (.ksyms, for backtraces), which can only be made once it's linked, and
# kernel.elf has the real one. The table goes after the code, so that no
# function moves.
LINK = $(LD) $(LDFLAGS) --no-warn-rwx-segments -T arch-$(ARCH)/link.ld

ksyms.elf: $(ALL_OBJS) arch-$(ARCH)/link.ld
	@echo Linking $(@)...
	$(Q)$(LINK) -o $(@) -Map $(@).map $(OBJECTS)

ksyms.s: ksyms.elf ksyms.awk
	@echo Making $(@)...
	$(Q)$(GPREFIX)nm -n $(<) | awk -v word=$(WORD) -f ksyms.awk > $(@).tmp
	$(Q)mv $(@).tmp $(@)

kernel.elf: ksyms.elf ksyms.o
	@echo Linking $(@)...
	$(Q)$(LINK) -o $(@) -Map $(@).map $(OBJECTS) ksyms.o

# A flat image: its header (see start.s) tells initldr where to map it
kernel.bin: kernel.elf
	@echo Making $(@)...
	$(Q)$(OBJCOPY) -O binary $(<) $(@)
endif

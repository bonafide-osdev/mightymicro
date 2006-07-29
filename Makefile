# MM (mighty micro), svn r977: a kernel of its own. What depends on the machine
# is in arch-*: so far that's Linux, where the kernel is an ordinary (32-bit)
# program. GPREFIX is the prefix of the compiler for that machine
C_CODE = main.c system.c \
	arch-linux/main.c \
	cap/main.c \
	ip/ipc.c ip/ipmm.c ip/main.c \
	mm/main.c mm/user.c mm/virt.c \
	task/main.c task/process.c task/queue.c task/scheduler.c task/sleep.c \
	task/thread.c
# Tests, each a program of its own
TEST_CODE = mm/test.cc task/test.cc
MM_TEST_OBJS = mm/main.o mm/virt.o mm/test.o
TASK_TEST_OBJS = task/queue.o task/test.o
PROGRAMS = mm-linux mm-test task-test
CLEAN = $(PROGRAMS) $(TEST_CODE:.cc=.o) $(TEST_CODE:.cc=.deps)

all: $(PROGRAMS)

INSTALL_BINS = $(PROGRAMS)
INSTALL_LIBS =
INSTALL_HEADERS =

CFLAGS += -Iinclude -m32
CXXFLAGS += -Iinclude -m32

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

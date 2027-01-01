//              ---- bfos-int.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// Have the kernel do something each time there's an IRQ
typedef void (*kernel_irq_handler)(u8 irq);
__C bool set_kernel_irq(u8 irq, kernel_irq_handler handler);
// Wait for the next IRQ, or return at once if there's been one that nothing was
// waiting for. false: it isn't one that can be waited for
__C bool wait_irq(pointer irq);

// What a device has to write, and where, to cause an IRQ without a wire for it. (The C library has this too)
#define WIRED_IRQS 16 // those from here on are only for this
#define MESSAGE_IRQS 64
struct irq_msg {
	u64 address;
	u32 data;
	u32 zero;
};
// false: it isn't one of those, or this machine can't do it
__C bool irq_message(pointer irq, struct irq_msg *message);

// Random numbers (random/main.c)
__C void random_init(void);
// Something has happened at a time that's hard to guess, by a counter that's as fast as possible
__C void random_event(u8 source, u64 time);
// The clock has ticked. (That's easy to guess, and so is what always comes just after it)
__C void random_tick(u64 time);
// Some that came from elsewhere, and how many bits of it couldn't be guessed
__C void random_add(const void *data, size_t size, u32 bits);
// false: there hasn't been enough to make them from yet
#define RANDOM_MAX 256 // the most at once
__C bool random_bytes(u8 *to, size_t size);

//              ---- bfos-int.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

struct thread_s;

// Have the kernel do something each time there's an IRQ
typedef void (*kernel_irq_handler)(u8 irq);
__C bool set_kernel_irq(u8 irq, kernel_irq_handler handler);
// Make a thread (which isn't in a queue) runnable the next time there's an IRQ.
// false: another one's waiting for it already
__C bool set_irq(u8 irq, struct thread_s *t);

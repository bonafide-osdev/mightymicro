//              ---- bfos-int.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// Have the kernel do something each time there's an IRQ
typedef void (*kernel_irq_handler)(u8 irq);
__C bool set_kernel_irq(u8 irq, kernel_irq_handler handler);
// Wait for the next IRQ, or return at once if there's been one that nothing was
// waiting for. false: it isn't one that can be waited for
__C bool wait_irq(pointer irq);

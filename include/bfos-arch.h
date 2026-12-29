//              ---- bfos-arch.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// The machine that this is for (svn made this file a link to one of these)
#if defined(ARCH_linux)
#include "bfos-arch-linux.h"
#elif defined(ARCH_x86)
#include "bfos-arch-x86.h"
#elif defined(ARCH_AMD64)
#include "bfos-arch-AMD64.h"
#else
#error "which machine is it for?"
#endif

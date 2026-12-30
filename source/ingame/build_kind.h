/* build_kind.h - test build or production build.
 *
 * One byte in the ROM decides it (written by the build script, see --production), so both kinds contain the same code.
 *   test build        the debug menus of all games are always open
 *   production build  a debug menu opens when its game has been finished once, together with New Game Plus */
#ifndef BUILD_KIND_H
#define BUILD_KIND_H

#include "clear.h"

enum { BUILD_TEST = 'T', BUILD_PRODUCTION = 'P' };

extern const volatile unsigned char psc_build_kind[4];

#ifdef PORTABLE
void psc_portable_set_build_kind(const unsigned char *rom);
int psc_portable_build_kind(void);
#endif

/* may the debug menu of a game be shown?  game: one of the CLR_ bits of clear.h */
static inline int debug_is_open(int game)
{
    #ifdef PORTABLE
    return psc_portable_build_kind() != BUILD_PRODUCTION || (clear_get() & game) != 0;
#else
    return psc_build_kind[0] != BUILD_PRODUCTION || (clear_get() & game) != 0;
#endif
}

#endif

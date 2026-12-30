/* The build script overwrites the first letter: 'T' test build, 'P' production build.  See build_kind.h. */
#include "build_kind.h"

const volatile unsigned char psc_build_kind[4] = {BUILD_TEST, 'P', 'S', 'C'};

#ifdef PORTABLE
/* Match the single TPSC/PPSC marker in the loaded collection's menu room.
 * The same core accepts either build kind. Default to production for an absent
 * or ambiguous marker; never infer the kind from the host compiler's default. */
static int loaded_build_kind = BUILD_PRODUCTION;

void psc_portable_set_build_kind(const unsigned char *rom)
{
    int matches = 0, kind = BUILD_PRODUCTION;
    for (unsigned at = 0xB81160; at + 4 <= 0xB9015B; at++) {
        if ((rom[at] == BUILD_TEST || rom[at] == BUILD_PRODUCTION) &&
            rom[at + 1] == 'P' && rom[at + 2] == 'S' && rom[at + 3] == 'C') {
            kind = rom[at];
            matches++;
        }
    }
    loaded_build_kind = matches == 1 ? kind : BUILD_PRODUCTION;
}

int psc_portable_build_kind(void)
{
    return loaded_build_kind;
}
#endif

/* keys.c - see keys.h */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../collection/gba_memory.h"         /* names of the buttons */
#include "keys.h"

struct Keys read_keys(const char *word)
{
    static const char names[] = "ABsSrlUDRL";             /* in the order of the bits in gba_memory.h */
    struct Keys keys = { 0, 0, 0 };
    const char *colon = strchr(word, ':');

    if (!colon) {
        keys.wait = atoi(word);
        return keys;
    }
    sscanf(colon, ":%d:%d", &keys.hold, &keys.wait);
    for (; word < colon; word++) {
        const char *found = strchr(names, *word);
        if (found && *word)
            keys.buttons |= 1u << (found - names);
    }
    return keys;
}

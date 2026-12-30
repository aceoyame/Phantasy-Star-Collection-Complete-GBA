#ifndef SAVE_ATOMIC_H
#define SAVE_ATOMIC_H
#include <stddef.h>

/* Write and flush a unique same-directory temporary file, then replace the
 * destination. Returns zero without replacing the old file if staging fails.
 * Do not pass symlinks/reparse-point destinations. Save format is unchanged. */
int save_atomic(const char *path, const void *data, size_t size);
#endif

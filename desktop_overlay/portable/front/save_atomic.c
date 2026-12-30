/* Generic standalone file persistence; no game logic or data. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "save_atomic.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <process.h>
#define PSC_SAVE_OPEN _open
#define PSC_SAVE_CLOSE _close
#define PSC_SAVE_FDOPEN _fdopen
#define PSC_SAVE_SYNC _commit
#define PSC_SAVE_NUMBER _fileno
#define PSC_SAVE_UNLINK _unlink
#define PSC_SAVE_PID _getpid
#define PSC_SAVE_FLAGS (_O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY)
#define PSC_SAVE_MODE (_S_IREAD | _S_IWRITE)
#else
#include <unistd.h>
#define PSC_SAVE_OPEN open
#define PSC_SAVE_CLOSE close
#define PSC_SAVE_FDOPEN fdopen
#define PSC_SAVE_SYNC fsync
#define PSC_SAVE_NUMBER fileno
#define PSC_SAVE_UNLINK unlink
#define PSC_SAVE_PID getpid
#define PSC_SAVE_FLAGS (O_WRONLY | O_CREAT | O_EXCL)
#define PSC_SAVE_MODE (S_IRUSR | S_IWUSR)
#endif

/* Check destinations rather than following a link and then replacing the
 * link itself. Reject directories and special files. */
static int destination_ok(const char *path, unsigned *mode)
{
#ifdef _WIN32
    DWORD attr = GetFileAttributesA(path);
    (void)mode;
    if (attr == INVALID_FILE_ATTRIBUTES) {
        DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
    }
    return !(attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
#else
    struct stat st;
    if (lstat(path, &st) < 0)
        return errno == ENOENT;
    if (!S_ISREG(st.st_mode))
        return 0;
    *mode = st.st_mode & 0777;
    return 1;
#endif
}

static int publish(const char *temp, const char *path)
{
#ifdef _WIN32
    return !!MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
#else
    /* A synced staging file alone does not make the directory entry durable.
     * Open and preflight the parent before replacing the destination. */
    const char *slash = strrchr(path, '/');
    size_t length = slash ? (size_t)(slash - path) : 0;
    char *parent = malloc(length + 2);
    if (!parent)
        return 0;
    if (length) {
        memcpy(parent, path, length);
        parent[length] = 0;
    } else {
        strcpy(parent, slash ? "/" : ".");
    }
    int dir = open(parent, O_RDONLY);
    free(parent);
    if (dir < 0)
        return 0;
    struct stat info;
    int complete = fstat(dir, &info) == 0 && S_ISDIR(info.st_mode) && fsync(dir) == 0 &&
                   rename(temp, path) == 0 && fsync(dir) == 0;
    close(dir);
    return complete;
#endif
}

int save_atomic(const char *path, const void *data, size_t size)
{
    static unsigned serial;
    unsigned mode = PSC_SAVE_MODE;
    int fd = -1, complete = 0;
    FILE *fp;
    size_t length;
    char *temp;

    if (!path || !*path || (!data && size) || !destination_ok(path, &mode))
        return 0;
    length = strlen(path);
    if (length > SIZE_MAX - 64 || !(temp = malloc(length + 64)))
        return 0;
    for (unsigned attempt = 0; attempt < 128; ++attempt) {
        snprintf(temp, length + 64, "%s.tmp.%lu.%u", path, (unsigned long)PSC_SAVE_PID(), ++serial);
        fd = PSC_SAVE_OPEN(temp, PSC_SAVE_FLAGS, PSC_SAVE_MODE);
        if (fd >= 0 || errno != EEXIST)
            break;
    }
    if (fd < 0) {
        free(temp);
        return 0;
    }

#ifndef _WIN32
    if (fchmod(fd, mode) < 0) {
        PSC_SAVE_CLOSE(fd);
        PSC_SAVE_UNLINK(temp);
        free(temp);
        return 0;
    }
#endif
    fp = PSC_SAVE_FDOPEN(fd, "wb");
    if (!fp) {
        PSC_SAVE_CLOSE(fd);
    } else {
        /* fclose can itself report a failed flush. Never mark any save
         * current until every staging operation and replacement succeed. */
        complete = (!size || fwrite(data, 1, size, fp) == size) &&
                   fflush(fp) == 0 && PSC_SAVE_SYNC(PSC_SAVE_NUMBER(fp)) == 0;
        if (fclose(fp) != 0)
            complete = 0;
    }
    if (complete)
        complete = destination_ok(path, &mode) && publish(temp, path);
    if (!complete)
        PSC_SAVE_UNLINK(temp);  /* only the uniquely created file belongs to us */
    free(temp);
    return complete;
}

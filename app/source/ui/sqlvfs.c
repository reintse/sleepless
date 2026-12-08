// A small read-only file layer for SQLite, so the console's databases can be
// read without SQLite's own Unix code (which the PS4's C library can't fully
// support).
//
// SQLite is built with SQLITE_OS_OTHER, so it calls sqlite3_os_init() from
// here. Opening a database reads the whole file into memory and closes it at
// once: the console keeps writing to these files, and a private copy can't
// change halfway through a query. Nothing is ever written back.

#include "../third_party/sqlite3.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct
{
    sqlite3_file base;
    unsigned char *data;
    sqlite3_int64 size;
} mem_file;

static int f_close(sqlite3_file *f)
{
    mem_file *m = (mem_file *)f;
    free(m->data);
    m->data = NULL;
    return SQLITE_OK;
}

static int f_read(sqlite3_file *f, void *buf, int amt, sqlite3_int64 off)
{
    mem_file *m = (mem_file *)f;
    if (off < 0 || amt < 0)
        return SQLITE_IOERR_READ;
    if (off >= m->size)
    {
        memset(buf, 0, (size_t)amt);
        return SQLITE_IOERR_SHORT_READ;
    }
    sqlite3_int64 have = m->size - off;
    if (have >= amt)
    {
        memcpy(buf, m->data + off, (size_t)amt);
        return SQLITE_OK;
    }
    memcpy(buf, m->data + off, (size_t)have);
    memset((char *)buf + have, 0, (size_t)(amt - have));
    return SQLITE_IOERR_SHORT_READ;
}

static int f_write(sqlite3_file *f, const void *b, int amt, sqlite3_int64 off)
{
    (void)f; (void)b; (void)amt; (void)off;
    return SQLITE_READONLY;
}

static int f_truncate(sqlite3_file *f, sqlite3_int64 size)
{
    (void)f; (void)size;
    return SQLITE_READONLY;
}

static int f_sync(sqlite3_file *f, int flags)
{
    (void)f; (void)flags;
    return SQLITE_OK;
}

static int f_size(sqlite3_file *f, sqlite3_int64 *size)
{
    *size = ((mem_file *)f)->size;
    return SQLITE_OK;
}

static int f_lock(sqlite3_file *f, int level)
{
    (void)f; (void)level;
    return SQLITE_OK;
}

static int f_check_lock(sqlite3_file *f, int *out)
{
    (void)f;
    *out = 0;
    return SQLITE_OK;
}

static int f_control(sqlite3_file *f, int op, void *arg)
{
    (void)f; (void)op; (void)arg;
    return SQLITE_NOTFOUND;
}

static int f_sector(sqlite3_file *f)
{
    (void)f;
    return 4096;
}

static int f_device(sqlite3_file *f)
{
    (void)f;
    return SQLITE_IOCAP_IMMUTABLE;
}

static const sqlite3_io_methods k_io = {
    1, f_close, f_read, f_write, f_truncate, f_sync, f_size, f_lock, f_lock, f_check_lock,
    f_control, f_sector, f_device, 0, 0, 0, 0, 0, 0
};

static int v_open(sqlite3_vfs *vfs, sqlite3_filename name, sqlite3_file *f, int flags, int *out_flags)
{
    (void)vfs;
    mem_file *m = (mem_file *)f;
    memset(m, 0, sizeof(*m));
    // Only main databases are read. Journals and temporary files are refused,
    // which SQLite handles for a read-only connection.
    if (!name || !(flags & SQLITE_OPEN_MAIN_DB) || (flags & SQLITE_OPEN_READWRITE))
        return SQLITE_CANTOPEN;
    FILE *fp = fopen(name, "rb");
    if (!fp)
        return SQLITE_CANTOPEN;
    size_t cap = 1 << 20, len = 0;
    unsigned char *buf = malloc(cap);
    while (buf)
    {
        size_t got = fread(buf + len, 1, cap - len, fp);
        len += got;
        if (len < cap)
            break;
        unsigned char *bigger = cap < (256u << 20) ? realloc(buf, cap * 2) : NULL;
        if (!bigger)
        {
            free(buf);
            buf = NULL;
            break;
        }
        buf = bigger;
        cap *= 2;
    }
    fclose(fp);
    if (!buf)
        return SQLITE_NOMEM;
    // A database in WAL mode would ask for its -wal and -shm files, which are
    // not read here. Marking the copy as a rollback-journal database makes
    // SQLite read the main file alone (the console checkpoints it regularly).
    if (len >= 100 && memcmp(buf, "SQLite format 3", 16) == 0 && (buf[18] == 2 || buf[19] == 2))
        buf[18] = buf[19] = 1;
    m->data = buf;
    m->size = (sqlite3_int64)len;
    m->base.pMethods = &k_io;
    if (out_flags)
        *out_flags = SQLITE_OPEN_READONLY;
    return SQLITE_OK;
}

static int v_delete(sqlite3_vfs *vfs, const char *name, int sync)
{
    (void)vfs; (void)name; (void)sync;
    return SQLITE_IOERR_DELETE;
}

static int v_access(sqlite3_vfs *vfs, const char *name, int flags, int *out)
{
    (void)vfs; (void)name; (void)flags;
    *out = 0;   // no journals, no WAL files
    return SQLITE_OK;
}

static int v_full_path(sqlite3_vfs *vfs, const char *name, int n, char *out)
{
    (void)vfs;
    snprintf(out, (size_t)n, "%s", name);
    return SQLITE_OK;
}

static int v_random(sqlite3_vfs *vfs, int n, char *out)
{
    (void)vfs;
    static unsigned s = 0x5eed1e55u;
    for (int i = 0; i < n; i++)
    {
        s = s * 1103515245u + 12345u;
        out[i] = (char)(s >> 16);
    }
    return n;
}

static int v_sleep(sqlite3_vfs *vfs, int us)
{
    (void)vfs;
    return us;
}

static int v_time(sqlite3_vfs *vfs, double *out)
{
    (void)vfs;
    *out = 2440587.5 + (double)time(NULL) / 86400.0;
    return SQLITE_OK;
}

static int v_last_error(sqlite3_vfs *vfs, int n, char *out)
{
    (void)vfs;
    if (n > 0)
        out[0] = 0;
    return 0;
}

static sqlite3_vfs k_vfs = {
    1, sizeof(mem_file), 512, NULL, "sleepless-readonly", NULL,
    v_open, v_delete, v_access, v_full_path, NULL, NULL, NULL, NULL,
    v_random, v_sleep, v_time, v_last_error, NULL, NULL, NULL, NULL
};

int sqlite3_os_init(void) { return sqlite3_vfs_register(&k_vfs, 1); }
int sqlite3_os_end(void) { return SQLITE_OK; }

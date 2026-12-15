// The disc drive, as the SDK's DVD library sees it.
//
// The DVD library (file lookup, read queue, callbacks, error handling) is software and
// runs recompiled. At the bottom it hands the drive one command at a time through the
// disc-interface registers and waits for an interrupt. This file answers those commands
// from the extracted disc: a read at a disc offset is served from the files that lie at
// that offset, located through the disc's own file table (sys/fst.bin).
//
// This is scaffolding for the Mac reference build. The native game reads files through
// its own file layer and never comes here.
#include <stdlib.h>
#include <string.h>

#include "guest/guest.h"
#include "runtime.h"

// --- Disc contents ---------------------------------------------------------------

typedef struct {
    uint32_t offset, length;
    char *path;  // host path
} Extent;

static Extent *extents;
static unsigned extent_count;
static FILE *open_file;
static const Extent *open_extent;

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static uint8_t *read_whole(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    long length = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *data = malloc((size_t)length + 1);
    if (data && fread(data, 1, (size_t)length, f) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(f);
    *size = (size_t)length;
    return data;
}

static void add_extent(uint32_t offset, uint32_t length, const char *root, const char *relative) {
    extents = realloc(extents, (extent_count + 1) * sizeof *extents);
    size_t n = strlen(root) + strlen(relative) + 2;
    char *path = malloc(n);
    snprintf(path, n, "%s/%s", root, relative);
    extents[extent_count++] = (Extent){offset, length, path};
}

static int by_offset(const void *a, const void *b) {
    const Extent *x = a, *y = b;
    return x->offset < y->offset ? -1 : x->offset > y->offset;
}

bool r3_disc_init(const char *disc_root) {
    char path[1024];
    size_t boot_size, fst_size, size;
    snprintf(path, sizeof path, "%s/sys/boot.bin", disc_root);
    uint8_t *boot = read_whole(path, &boot_size);
    snprintf(path, sizeof path, "%s/sys/fst.bin", disc_root);
    uint8_t *fst = read_whole(path, &fst_size);
    if (!boot || boot_size < 0x440 || !fst || fst_size < 12)
        return false;

    // The system area: disc header, boot info, apploader, executable, file table.
    add_extent(0, 0x440, disc_root, "sys/boot.bin");
    add_extent(0x440, 0x2000, disc_root, "sys/bi2.bin");
    snprintf(path, sizeof path, "%s/sys/apploader.img", disc_root);
    free(read_whole(path, &size));
    add_extent(0x2440, (uint32_t)size, disc_root, "sys/apploader.img");
    snprintf(path, sizeof path, "%s/sys/main.dol", disc_root);
    free(read_whole(path, &size));
    add_extent(be32(boot + 0x420), (uint32_t)size, disc_root, "sys/main.dol");
    add_extent(be32(boot + 0x424), (uint32_t)fst_size, disc_root, "sys/fst.bin");

    // The file table: 12-byte entries (entry 0 is the root directory and holds the entry
    // count), then the names. A directory entry gives the index one past its last child.
    uint32_t count = be32(fst + 8);
    if ((size_t)count * 12 > fst_size)
        return false;
    const char *names = (const char *)fst + count * 12;
    struct {
        uint32_t end;
        char path[512];
    } stack[32];
    int depth = 0;
    stack[0].end = count;
    snprintf(stack[0].path, sizeof stack[0].path, "files");
    for (uint32_t i = 1; i < count; i++) {
        const uint8_t *e = fst + i * 12;
        while (depth > 0 && i >= stack[depth].end)
            depth--;
        const char *name = names + (be32(e) & 0x00FFFFFFu);
        char full[512];
        snprintf(full, sizeof full, "%s/%s", stack[depth].path, name);
        if (e[0]) {  // directory
            if (depth + 1 == 32)
                return false;
            depth++;
            stack[depth].end = be32(e + 8);
            snprintf(stack[depth].path, sizeof stack[depth].path, "%s", full);
        } else {
            add_extent(be32(e + 4), be32(e + 8), disc_root, full);
        }
    }
    qsort(extents, extent_count, sizeof *extents, by_offset);
    free(boot);
    free(fst);
    return true;
}

// Fills dest with the disc's bytes at [offset, offset + length). Files sit back to back
// on the disc, and the game rounds read sizes up to 32 bytes, so a read can run into the
// next file. Bytes between files are zero, as on the disc.
static bool disc_read(uint32_t offset, uint32_t length, uint8_t *dest) {
    memset(dest, 0, length);
    uint64_t end = (uint64_t)offset + length;
    unsigned lo = 0, hi = extent_count;
    while (lo < hi) {  // first extent that ends after `offset`
        unsigned mid = (lo + hi) / 2;
        if ((uint64_t)extents[mid].offset + extents[mid].length <= offset)
            lo = mid + 1;
        else
            hi = mid;
    }
    for (unsigned i = lo; i < extent_count && extents[i].offset < end; i++) {
        const Extent *x = &extents[i];
        uint64_t from = offset > x->offset ? offset : x->offset;
        uint64_t to = end < (uint64_t)x->offset + x->length ? end : (uint64_t)x->offset + x->length;
        if (from >= to)
            continue;
        if (open_extent != x) {
            if (open_file)
                fclose(open_file);
            open_file = fopen(x->path, "rb");
            open_extent = open_file ? x : NULL;
        }
        if (!open_file || fseek(open_file, (long)(from - x->offset), SEEK_SET) != 0 ||
            fread(dest + (from - offset), 1, (size_t)(to - from), open_file) != (size_t)(to - from)) {
            r3_log("FATAL: cannot read %s", x->path);
            return false;
        }
    }
    return true;
}

// Compares every file and system area this file serves with a full disc image, byte for
// byte. (The image also holds filler between and after the files, which the game never
// reads and which is not reproduced here.) Returns the number of differing bytes, or -1
// if the image cannot be read.
long long r3_disc_verify(const char *image_path, unsigned long long *compared) {
    FILE *image = fopen(image_path, "rb");
    if (!image)
        return -1;
    enum { CHUNK = 1 << 20 };
    uint8_t *ours = malloc(CHUNK), *theirs = malloc(CHUNK);
    long long different = 0;
    *compared = 0;
    for (unsigned i = 0; i < extent_count && different >= 0; i++) {
        for (uint32_t done = 0; done < extents[i].length;) {
            uint32_t n = extents[i].length - done < CHUNK ? extents[i].length - done : CHUNK;
            uint32_t offset = extents[i].offset + done;
            if (fseek(image, (long)offset, SEEK_SET) != 0 || fread(theirs, 1, n, image) != n ||
                !disc_read(offset, n, ours)) {
                different = -1;
                break;
            }
            for (uint32_t k = 0; k < n; k++)
                different += ours[k] != theirs[k];
            done += n;
            *compared += n;
        }
    }
    fclose(image);
    free(ours);
    free(theirs);
    return different;
}

// Host path of the file at a disc offset, for the log.
static const char *file_at(uint32_t offset) {
    for (unsigned i = 0; i < extent_count; i++)
        if (offset >= extents[i].offset && offset - extents[i].offset < extents[i].length)
            return extents[i].path;
    return "(no file)";
}

// --- Disc interface registers (0xCC006000) ---------------------------------------

enum { DISR, DICVR, DICMDBUF0, DICMDBUF1, DICMDBUF2, DIMAR, DILENGTH, DICR, DIIMMBUF, DICFG, DI_COUNT };
// DISR: bits 1, 3, 5 enable the error, transfer-complete and break interrupts; bits 2, 4, 6
// are the interrupts, cleared by writing 1.
enum { DISR_MASKS = 0x2A, DISR_ERROR = 0x04, DISR_COMPLETE = 0x10, DISR_INTERRUPTS = 0x54 };
#define PI_DI (1u << 2)

// Guest time from a command to its interrupt: a fixed part plus a part per byte read
// (about 60 MB a guest second). A real drive is some twenty times slower and seeks; the
// game only ever waits for the interrupt, so the rate changes how long loading takes
// and nothing else.
#define COMMAND_DELAY 50000u
#define DELAY_PER_BYTE 8u

static uint32_t di[DI_COUNT];
static bool log_reads;
static uint64_t bytes_read;

static void update_line(void) {
    bool raised = ((di[DISR] & DISR_COMPLETE) && (di[DISR] & 0x08)) || ((di[DISR] & DISR_ERROR) && (di[DISR] & 0x02));
    r3_interrupt_line(PI_DI, raised);
}

static void command_done(uint32_t unused) {
    (void)unused;
    uint32_t command = di[DICMDBUF0], length = di[DILENGTH];
    bool ok = true;
    uint8_t *dest = (di[DICR] & 2) ? g_ptr(0x80000000u | (di[DIMAR] & 0x03FFFFFFu), length) : NULL;
    switch (command >> 24) {
    case 0xA8: {  // read; 0xA8000040 reads the disc ID, which is the start of the disc
        uint32_t offset = di[DICMDBUF1] << 2;
        ok = dest && disc_read(offset, length, dest);
        bytes_read += length;
        if (log_reads)
            r3_log("disc read %08X +%X -> %08X  %s", offset, length, 0x80000000u | di[DIMAR], file_at(offset));
        break;
    }
    case 0x12:  // inquiry: 32 bytes describing the drive (the values Dolphin reports)
        if ((ok = dest != NULL && length >= 12)) {
            memset(dest, 0, length);
            static const uint8_t info[12] = {0, 0, 0, 2, 0x20, 0x06, 0x05, 0x26, 0x41, 0, 0, 0};
            memcpy(dest, info, sizeof info);
        }
        break;
    case 0xAB:  // seek
    case 0xE1:  // audio stream control
    case 0xE3:  // stop motor
    case 0xE4:  // audio buffer configuration
        break;
    case 0xE0:  // request error code: none
    case 0xE2:  // audio stream status
        di[DIIMMBUF] = 0;
        break;
    default:
        r3_log("disc: unknown drive command %08X", command);
        ok = false;
    }
    if (di[DICR] & 2) {
        di[DIMAR] += length;
        di[DILENGTH] = 0;
    }
    di[DICR] &= ~1u;
    di[DISR] |= ok ? DISR_COMPLETE : DISR_ERROR;
    update_line();
}

bool r3_disc_hw_read(uint32_t ea, unsigned size, uint64_t *value) {
    unsigned index = (ea - 0xCC006000u) / 4;
    if (ea < 0xCC006000u || index >= DI_COUNT || (ea & 3) || size != 4)
        return false;
    *value = di[index];
    return true;
}

bool r3_disc_hw_write(uint32_t ea, unsigned size, uint64_t value) {
    unsigned index = (ea - 0xCC006000u) / 4;
    if (ea < 0xCC006000u || index >= DI_COUNT || (ea & 3) || size != 4)
        return false;
    uint32_t v = (uint32_t)value;
    if (index == DISR) {
        di[DISR] = (di[DISR] & DISR_INTERRUPTS & ~v) | (v & DISR_MASKS);
        update_line();
    } else if (index == DICVR) {
        di[DICVR] = v & 2;  // the cover is closed and never raises its interrupt
    } else if (index == DICR) {
        di[DICR] = v & 7;
        if (v & 1)
            r3_schedule(COMMAND_DELAY + (uint64_t)((di[DICR] & 2) ? di[DILENGTH] : 0) * DELAY_PER_BYTE, command_done, 0);
    } else if (index != DICFG) {
        di[index] = v;
    }
    return true;
}

void r3_disc_log_reads(bool on) { log_reads = on; }
uint64_t r3_disc_bytes_read(void) { return bytes_read; }

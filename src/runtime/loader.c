// Puts the game into guest memory the way the console's boot code would.
#include "runtime.h"

#include <stdlib.h>
#include <string.h>

#include "guest/guest.h"

static uint8_t *read_file(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *data = malloc((size_t)n);
    if (data && fread(data, 1, (size_t)n, f) != (size_t)n) {
        free(data);
        data = NULL;
    }
    fclose(f);
    *size = (size_t)n;
    return data;
}

static uint32_t be32(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

uint32_t r3_dol_bss_end;

bool r3_load_dol(const char *path) {
    size_t size;
    uint8_t *dol = read_file(path, &size);
    if (!dol || size < 0x100)
        return false;
    // 7 text + 11 data sections: file offsets at 0x00, addresses at 0x48, sizes at 0x90.
    for (int i = 0; i < 18; i++) {
        uint32_t offset = be32(dol + i * 4), addr = be32(dol + 0x48 + i * 4), length = be32(dol + 0x90 + i * 4);
        if (!length)
            continue;
        void *dest = g_ptr(addr, length);
        if (!dest || offset + length > size) {
            free(dol);
            return false;
        }
        memcpy(dest, dol + offset, length);
    }
    // .bss needs no work: guest RAM starts zeroed. Address at 0xD8, size at 0xDC.
    r3_dol_bss_end = be32(dol + 0xD8) + be32(dol + 0xDC);
    free(dol);
    return true;
}

// The low-memory globals the boot ROM and the disc's apploader leave behind, which the SDK
// reads during startup. Layout from public GameCube documentation (YAGCD, "Dolphin OS
// globals"). Values follow what Dolphin's emulated boot leaves (checked with
// tools/oracle/compare.py), since Dolphin is the reference the recompiled build is
// compared against (CLAUDE.md rule 5).
bool r3_setup_boot_info(const char *disc_root) {
    char path[1024];
    snprintf(path, sizeof path, "%s/sys/boot.bin", disc_root);
    size_t size;
    uint8_t *boot = read_file(path, &size);
    if (!boot || size < 0x440)
        return false;
    memcpy(g_ptr(0x80000000u, 0x20), boot, 0x20);  // game ID, maker, disc number, version
    uint32_t fst_size = be32(boot + 0x428), fst_max = be32(boot + 0x42C);
    free(boot);

    const uint32_t ram_size = 0x01800000u;
    // The apploader loads the file system table at the top of RAM; the OS arena ends below it.
    uint32_t fst_addr = (0x80000000u + ram_size - fst_max) & ~0x1Fu;
    snprintf(path, sizeof path, "%s/sys/fst.bin", disc_root);
    uint8_t *fst = read_file(path, &size);
    if (!fst || size != fst_size || !g_ptr(fst_addr, fst_size))
        return false;
    memcpy(g_ptr(fst_addr, fst_size), fst, fst_size);
    free(fst);

    // The apploader copies the disc's second header block (bi2.bin, 8 KB) just below the FST.
    const uint32_t bi2_addr = fst_addr - 0x2000;
    snprintf(path, sizeof path, "%s/sys/bi2.bin", disc_root);
    uint8_t *bi2 = read_file(path, &size);
    if (!bi2 || size != 0x2000)
        return false;
    memcpy(g_ptr(bi2_addr, 0x2000), bi2, 0x2000);
    free(bi2);

    g_write32(0x80000020u, 0x0D15EA5Eu);  // boot magic: normal boot
    g_write32(0x80000024u, 1);            // version
    g_write32(0x80000028u, ram_size);     // physical memory size
    // Console type. Dolphin reports a development kit (0x10000006), not retail (3): some
    // games take different EXI paths with the retail value. Match Dolphin.
    g_write32(0x8000002Cu, 0x10000006u);
    g_write32(0x80000030u, 0);            // arena low: 0 lets the OS use the end of the program
    g_write32(0x80000034u, fst_addr);     // arena high
    g_write32(0x80000038u, fst_addr);     // file system table
    g_write32(0x8000003Cu, fst_max);
    g_write32(0x800000CCu, 0);            // video mode: NTSC
    g_write32(0x800000D0u, 0x01000000u);  // audio RAM size: 16 MB
    g_write32(0x800000ECu, 0x80000000u + ram_size);  // top of memory (set by the apploader)
    g_write32(0x800000F4u, bi2_addr);     // second header block
    g_write32(0x800000F0u, ram_size);     // simulated memory size
    g_write32(0x800000F8u, 162000000u);   // bus clock, Hz
    g_write32(0x800000FCu, 486000000u);   // CPU clock, Hz
    // Boot time in time-base ticks, at 0x800030D8 (u64). 0 means 2000-01-01, which is the
    // clock tools/oracle/dolphin.py gives Dolphin, so both sides start at the same time.
    g_write32(0x800030D8u, 0);
    g_write32(0x800030DCu, 0);
    // Default exception handlers until the OS installs its own: rfi.
    g_write32(0x80000300u, 0x4C000064u);  // data storage
    g_write32(0x80000800u, 0x4C000064u);  // floating point unavailable
    g_write32(0x80000C00u, 0x4C000064u);  // system call
    return true;
}

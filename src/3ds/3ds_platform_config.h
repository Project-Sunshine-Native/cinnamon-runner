#pragma once
#include <3ds.h>
#include <malloc.h>
#include <stdbool.h>
#include <stdint.h>
#include <unistd.h>
#define KB (1024u)
#define MB (1024u * KB)
#define N3DS_ENABLE_DEBUG_BOTTOM_SCREEN 1
#define N3DS_HAS_BOTTOM_TARGET (!N3DS_DISABLE_GAME_BOTTOM_SCREEN || N3DS_ENABLE_DEBUG_BOTTOM_SCREEN)
#define N3DS_FORCE_TEXTURES_FCRAM 1
#define N3DS_C3D_COMMAND_BUFFER_SIZE 0x100000
#define N3DS_GX_QUEUE_ENTRIES 512
#define N3DS_C3D_MAX_QUADS 6144u
// i dont see any reason dev1 should be a problem, but if it is, just change it to dev2 and itll work fine
#define N3DS_OLD3DS_APP_MEMORY_CAP_BYTES (96u * MB)
#define N3DS_NEW3DS_APP_MEMORY_CAP_BYTES (178u * MB)
#define N3DS_OLD3DS_TEXTURE_FCRAM_CACHE_MAX_BYTES (34u * MB)
#define N3DS_NEW3DS_TEXTURE_FCRAM_CACHE_MAX_BYTES (64u * MB)
#define N3DS_OLD3DS_LINEAR_HEAP_BYTES (46u * MB)
#define N3DS_NEW3DS_LINEAR_HEAP_BYTES (80u * MB)
#define N3DS_MIN_MAIN_HEAP_BYTES (24u * MB)
// Dont change these unless you like crashing your 3ds and spending 48 hours finding the issue
#define N3DS_OLD3DS_TEXTURE_FCRAM_RESERVE_BYTES (1u * MB)
#define N3DS_NEW3DS_TEXTURE_FCRAM_RESERVE_BYTES (1536u * KB)

static inline bool n3ds_isNew3DSMode(void) {
    static bool cached = false;
    static bool didQuery = false;
    if (!didQuery) {
        bool isNew3DS = false;
        if (R_SUCCEEDED(APT_CheckNew3DS(&isNew3DS))) cached = isNew3DS;
        didQuery = true;
    }
    return cached;
}

static inline uint32_t n3ds_getAppMemoryCapBytes(void) {
    return n3ds_isNew3DSMode()
        ? N3DS_NEW3DS_APP_MEMORY_CAP_BYTES
        : N3DS_OLD3DS_APP_MEMORY_CAP_BYTES;
}

static inline uint32_t n3ds_getAppMemoryLimitBytes(void) {
    uint32_t regionSize = osGetMemRegionSize(MEMREGION_APPLICATION);
    uint32_t cap = n3ds_getAppMemoryCapBytes();
    return regionSize > 0u && regionSize < cap ? regionSize : cap;
}

static inline uint32_t n3ds_getUsedHeapBytes(void) {
    struct mallinfo memInfo = mallinfo();
    return memInfo.uordblks > 0 ? (uint32_t)memInfo.uordblks : 0u;
}

static inline uint32_t n3ds_getFreeHeapBudgetBytes(void) {
    uint32_t totalBytes = n3ds_getAppMemoryLimitBytes();
    uint32_t usedBytes = n3ds_getUsedHeapBytes();
    return totalBytes > usedBytes ? totalBytes - usedBytes : 0u;
}

static inline uint32_t n3ds_getFreeHeapBytes(void) {
    extern char* fake_heap_end;
    struct mallinfo memInfo = mallinfo();
    uintptr_t top = (uintptr_t)sbrk(0);
    uintptr_t end = (uintptr_t)fake_heap_end;
    return (uint32_t)(end > top ? end - top : 0u) + (uint32_t)memInfo.fordblks;
}

static inline uint32_t n3ds_getFreeLinearBytes(void) {
    return (uint32_t)linearSpaceFree();
}

static inline uint32_t n3ds_getTextureCacheBytes(void) {
    return n3ds_isNew3DSMode()
        ? N3DS_NEW3DS_TEXTURE_FCRAM_CACHE_MAX_BYTES
        : N3DS_OLD3DS_TEXTURE_FCRAM_CACHE_MAX_BYTES;
}

static inline uint32_t n3ds_getTextureReserveBytes(void) {
    return n3ds_isNew3DSMode()
        ? N3DS_NEW3DS_TEXTURE_FCRAM_RESERVE_BYTES
        : N3DS_OLD3DS_TEXTURE_FCRAM_RESERVE_BYTES;
}

bool n3ds_reclaimLinearMemory(void);

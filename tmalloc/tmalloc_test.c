#include "tmalloc.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <assert.h>

#ifndef THREADS
#define THREADS      8
#endif
#ifndef ROUNDS
#define ROUNDS       200
#endif
#ifndef LIVE
#define LIVE         256   /* live allocations held per thread at once */
#endif

/* Deterministic per-thread PRNG so failures are reproducible. */
static unsigned rng(unsigned *s) {
    *s = *s * 1103515245u + 12345u;
    return (*s >> 16) & 0x7fff;
}

/* A grab-bag of sizes: small classes, class boundaries, and large (mmap) blocks. */
static size_t pick_size(unsigned *s) {
    static const size_t sizes[] = { 1, 8, 16, 17, 64, 100, 512, 4096, 8192, 9000, 40000 };
    return sizes[rng(s) % (sizeof(sizes) / sizeof(sizes[0]))];
}

typedef struct {
    void   *ptr;
    size_t  size;
    uint8_t tag;   /* byte the whole block is filled with */
} slot;

static void *worker(void *arg) {
    unsigned seed = (unsigned)(uintptr_t)arg * 2654435761u + 1;
    slot slots[LIVE];
    memset(slots, 0, sizeof(slots));

    for (int r = 0; r < ROUNDS; r++) {
        for (int i = 0; i < LIVE; i++) {
            /* If this slot is live, verify then free it. */
            if (slots[i].ptr) {
                uint8_t *b = slots[i].ptr;
                for (size_t k = 0; k < slots[i].size; k++)
                    assert(b[k] == slots[i].tag && "block corrupted");
                tfree(slots[i].ptr);
                slots[i].ptr = NULL;
            }

            /* Allocate a fresh block, check alignment, fill with a tag. */
            size_t   sz = pick_size(&seed);
            uint8_t *b  = tmalloc(sz);
            assert(b && "tmalloc returned NULL");
            assert(((uintptr_t)b & 15u) == 0 && "payload not 16-byte aligned");

            uint8_t tag = (uint8_t)(rng(&seed) & 0xff);
            memset(b, tag, sz);
            slots[i].ptr  = b;
            slots[i].size = sz;
            slots[i].tag  = tag;
        }
    }

    /* Verify and free everything still live. */
    for (int i = 0; i < LIVE; i++) {
        if (slots[i].ptr) {
            uint8_t *b = slots[i].ptr;
            for (size_t k = 0; k < slots[i].size; k++)
                assert(b[k] == slots[i].tag && "block corrupted at teardown");
            tfree(slots[i].ptr);
        }
    }
    return NULL;
}

static void test_calloc_and_realloc(void) {
    /* tcalloc must zero. */
    size_t   n = 1000;
    uint8_t *z = tcalloc(n, 1);
    assert(z);
    for (size_t i = 0; i < n; i++)
        assert(z[i] == 0 && "tcalloc did not zero memory");

    /* trealloc must preserve existing bytes when it grows. */
    char *s = tmalloc(16);
    assert(s);
    memcpy(s, "hello-tmalloc-42", 16);
    s = trealloc(s, 5000);       /* grow across the small -> large boundary */
    assert(s);
    assert(memcmp(s, "hello-tmalloc-42", 16) == 0 && "trealloc lost data");

    tfree(z);
    tfree(s);
    printf("tcalloc / trealloc checks passed\n");
}

int main(void) {
    test_calloc_and_realloc();

    pthread_t th[THREADS];
    for (int i = 0; i < THREADS; i++)
        pthread_create(&th[i], NULL, worker, (void *)(uintptr_t)(i + 1));
    for (int i = 0; i < THREADS; i++)
        pthread_join(th[i], NULL);

    printf("%d threads x %d rounds x %d live allocations: no corruption\n",
           THREADS, ROUNDS, LIVE);
    printf("ALL TESTS PASSED\n");
    return 0;
}

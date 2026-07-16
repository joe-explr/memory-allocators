#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>

/*
 * DRILL: arena (bump) allocator.
 * Fill in the four functions below. Do NOT look anything up.
 * Timer: 20 minutes. Goal: compile clean + pass every assert.
 *
 * The whole idea: one contiguous buffer + an "offset" cursor.
 *   alloc(size, align):
 *     - round the cursor UP to the requested alignment
 *     - if that + size runs past capacity -> return NULL
 *     - remember the spot, advance the cursor by size, return the spot
 *   reset(): set the cursor back to 0 — frees EVERYTHING at once, O(1).
 *   (there is no per-object free; that's the point of an arena.)
 *
 * Alignment round-up trick (align must be a power of two):
 *     aligned = (offset + align - 1) & ~(align - 1)
 */

typedef struct Arena {
    char   *buffer;
    size_t  capacity;
    size_t  offset;     /* bytes used so far / cursor */
} Arena;

int arena_init(Arena *a, size_t capacity) {
    /* TODO: malloc the buffer (return -1 on failure), set capacity, offset = 0 */
    char *temp = malloc(capacity);
    if(!temp) return -1;
    a->buffer = temp;
    a->capacity = capacity;
    a->offset=0;
    return 0;
}

void *arena_alloc(Arena *a, size_t size, size_t align) {
    /* TODO:
     *  - round a->offset up to 'align'
     *  - if aligned + size > capacity, return NULL (no room)
     *  - save the address (buffer + aligned), bump offset to aligned + size
     *  - return the saved address
     */
    size_t aligned = ((a->offset + (align - 1)) & ~(align-1));
    size_t offset = (size_t)(aligned + size);
    if(offset > a->capacity) return NULL;
    a->offset = offset;
    void *address = (void *)(a->buffer + aligned);
    return address;
}

void arena_reset(Arena *a) {
    a->offset = 0;
}

void arena_destroy(Arena *a) {
    /* TODO: free the buffer, null things out */
    free(a->buffer);
    a->buffer =NULL;
    a->offset = 0;
    a->capacity =0;
}

/* ---- test harness: do not edit ---- */
int main(void) {
    Arena a;
    assert(arena_init(&a, 64) == 0);

    char *p0 = arena_alloc(&a, 1, 1);
    assert(p0 != NULL);

    int *p1 = arena_alloc(&a, sizeof(int), _Alignof(int));
    assert(p1 != NULL);
    assert((uintptr_t)p1 % _Alignof(int) == 0);   /* must be aligned */
    *p1 = 12345;
    assert(*p1 == 12345);                          /* memory is usable */

    void *p2 = arena_alloc(&a, 8, 8);
    assert(p2 != NULL);
    assert((uintptr_t)p2 % 8 == 0);                /* must be 8-aligned */

    /* not enough room left for a huge request */
    assert(arena_alloc(&a, 1000, 1) == NULL);

    /* reset frees everything; next alloc reuses the very first slot */
    arena_reset(&a);
    char *q0 = arena_alloc(&a, 1, 1);
    assert(q0 == p0);

    arena_destroy(&a);
    printf("ALL ASSERTS PASSED\n");
    return 0;
}

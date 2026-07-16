#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <assert.h>

/*
 * Fixed-size object pool allocator.
 *
 * Core trick: a free block holds nothing useful, so we reuse its first
 * bytes to store a pointer to the next free block. The pool is just a
 * singly linked "free list" running THROUGH the storage itself.
 *
 *   free_list -> [blk] -> [blk] -> [blk] -> NULL
 *
 * alloc = pop head of free list.   free = push onto head.   Both O(1).
 */

typedef struct Pool {
    void   *free_list;   /* head of the free list (NULL = empty) */
    void   *buffer;      /* the backing storage we own */
    size_t  block_size;  /* bytes per object (>= sizeof(void*)) */
    size_t  block_count;
} Pool;

int pool_init(Pool *p, size_t block_size, size_t block_count) {
    /* A free block must be big enough to hold the "next" pointer. */
    if (block_size < sizeof(void *))
        block_size = sizeof(void *);

    p->buffer = malloc(block_size * block_count);
    if (!p->buffer)
        return -1;

    p->block_size  = block_size;
    p->block_count = block_count;
    p->free_list   = NULL;

    /* Thread every block onto the free list. Build it back-to-front so
     * the list ends up in forward order (nice for debugging, not required). */
    char *base = (char *)p->buffer;
    for (size_t i = block_count; i-- > 0; ) {
        void *block = base + i * block_size;
        *(void **)block = p->free_list;  /* store current head inside block */
        p->free_list   = block;          /* block becomes new head */
    }
    return 0;
}

void *pool_alloc(Pool *p) {
    if (!p->free_list)
        return NULL;                     /* pool exhausted */

    void *block  = p->free_list;
    p->free_list = *(void **)block;      /* head = block's stored "next" */
    return block;
}

void pool_free(Pool *p, void *block) {
    if (!block)
        return;
    *(void **)block = p->free_list;      /* point this block at old head */
    p->free_list   = block;              /* it becomes the new head */
}

void pool_destroy(Pool *p) {
    free(p->buffer);
    p->buffer    = NULL;
    p->free_list = NULL;
}

/* ---- quick self-test ---- */
int main(void) {
    Pool p;
    assert(pool_init(&p, sizeof(int), 3) == 0);

    int *a = pool_alloc(&p);
    int *b = pool_alloc(&p);
    int *c = pool_alloc(&p);
    assert(a && b && c);
    assert(pool_alloc(&p) == NULL);      /* exhausted */

    *a = 42;                             /* allocated memory is usable */
    pool_free(&p, b);
    int *d = pool_alloc(&p);             /* should reclaim b's slot */
    assert(d == b);

    pool_destroy(&p);
    return 0;
}

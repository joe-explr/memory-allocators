/*
 * ============================================================================
 * DRILL (from scratch): fixed-size object pool allocator
 * ============================================================================
 *
 * Write the ENTIRE program below this comment. Nothing is provided — no
 * includes, no struct, no signatures, no test harness. You write all of it,
 * including your own main() with assert-based tests.
 *
 * Timer: 25 min. Done = compiles clean + your asserts pass + zero warnings.
 *
 * ----------------------------------------------------------------------------
 * WHAT TO BUILD
 * ----------------------------------------------------------------------------
 * A pool that hands out fixed-size blocks carved from ONE pre-allocated
 * buffer. Core idea (the only one you need): while a block is free, store the
 * "next free block" pointer inside the block itself — the free list runs
 * through the storage. alloc = pop the head, free = push the head. Both O(1).
 *
 * ----------------------------------------------------------------------------
 * REQUIRED INTERFACE (you design the struct)
 * ----------------------------------------------------------------------------
 *   int   pool_init(Pool *p, size_t block_size, size_t block_count);
 *           -> set up backing storage; return 0 on success, -1 on failure.
 *   void *pool_alloc(Pool *p);
 *           -> return one block, or NULL if the pool is exhausted.
 *   void  pool_free(Pool *p, void *block);
 *           -> return a block to the pool for reuse.
 *   void  pool_destroy(Pool *p);
 *           -> release everything.
 *
 * ----------------------------------------------------------------------------
 * YOUR main() MUST PROVE (with assert):
 * ----------------------------------------------------------------------------
 *   1. You can allocate exactly block_count blocks; the next alloc -> NULL.
 *   2. Returned memory is actually usable (write then read it back).
 *   3. After pool_free, the freed slot is reused by the next pool_alloc.
 *   4. block_size smaller than a pointer is handled correctly (don't reject
 *      it — make the block big enough to hold the free-list link).
 *
 * ----------------------------------------------------------------------------
 * GOTCHAS TO REMEMBER ON YOUR OWN (no hints in the code):
 * ----------------------------------------------------------------------------
 *   - a free block must be at least sizeof(void*) bytes.
 *   - do pointer arithmetic in char* (byte stride), cast to your block type
 *     only when you dereference the link.
 *   - the last block's "next" must be the NULL terminator.
 *   - check every return value on the SUCCESS path before you call it done.
 *
 * Build & run:
 *   cc -Wall -Wextra -fsanitize=address,undefined -o /tmp/pool pool_scratch.c && /tmp/pool
 *
 * ============================================================================
 * Write everything below this line.
 * ============================================================================
 */
#include<stddef.h>
#include<limits.h>
#include<stdlib.h>
#include<stdio.h>
#include<string.h>
#include<assert.h>

typedef struct Pool {
    void *buffer;
    size_t block_size;
    size_t block_count;
    void *head;
} Pool;

typedef struct block{
    struct block *next;
} block;

int pool_init(Pool *p, size_t block_size, size_t block_count) {
    if(block_size<sizeof(block)) block_size = sizeof(block);
    size_t SIZE = block_count * block_size;
    char *slab = malloc(SIZE);
    if(!slab) return -1;
    char *curr = slab;
    while(curr < (slab+SIZE)){
        block *temp =(block *) curr;
        curr += block_size;
        if(curr>=(slab+SIZE)){
            temp->next = NULL;
            break;
        } else {
            temp->next =(block *) curr;
        }
    }
    p->buffer = (void *)slab;
    p->block_count = block_count;
    p->block_size = block_size;
    p->head = (void *)slab;
    return 0;
}

void *pool_alloc(Pool *p) {
    if(!p->head) return NULL;
    block *temp = (block*)p->head;
    p->head = temp->next;
    memset(temp,0,p->block_size);
    return (void *)temp;
}

void pool_free(Pool *p, void *blk) {
    if(!blk) return;
    block *temp = (block*)blk;
    temp->next = p->head;
    p->head = (void *)temp;
    return;
}

void pool_destroy(Pool *p){
    if(p->buffer) free(p->buffer);
    p->buffer = NULL;
    p->head = NULL;
    return;
}

int main() {
    Pool p;
    assert(pool_init(&p,sizeof(int),3)==0);
    int *a = (int *)pool_alloc(&p);
    assert(a!=NULL);
    int *b = (int *)pool_alloc(&p);
    assert(b!=NULL);
    int *c = (int *)pool_alloc(&p);
    assert(c!=NULL);
    int *d = (int *)pool_alloc(&p);
    assert(d==NULL);
    *a = 25;
    *b = 35;
    *c = 45;
    assert(*a==25);
    assert(*b==35);
    assert(*c==45);
    pool_free(&p,a);
    int *e = (int *)pool_alloc(&p);
    assert(a == e);
    pool_destroy(&p);
    Pool p2;
    assert(pool_init(&p2, 1, 2)==0);
    assert(p2.block_size == sizeof(block));
    pool_destroy(&p2);
    printf("ALL ASSERTS PASSED\n");
    return 0;
}
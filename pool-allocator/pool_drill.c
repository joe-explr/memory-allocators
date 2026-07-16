#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>

/*
 * DRILL: fixed-size object pool allocator.
 * Fill in the four functions below. Do NOT look at pool_allocator.c.
 * Timer: 20 minutes. Goal: compile clean + pass every assert.
 *
 * Reminder of the only idea you need: when a block is free, store the
 * "next free block" pointer inside the block itself. The pool is a
 * linked stack (free list) running through its own storage.
 */

 struct block {
    struct block *next;
};

typedef struct Pool {
    struct block   *free_list;
    void   *buffer;
    size_t  block_size;
    size_t  block_count;
} Pool; 



int pool_init(Pool *p, size_t block_size, size_t block_count) {
    /* TODO:
     *  - make sure block_size can hold a void* (else the link won't fit)
     *  - malloc the backing buffer; return -1 on failure
     *  - thread every block onto the free list
     */
    if(block_size<sizeof(void *)) block_size = sizeof(void *);
    char *slab = malloc((block_size*block_count));
    if(!slab) return -1;
    char *curr = slab;
    while(curr<(slab+(block_size*block_count))) {
        struct block *temp = (struct block*)curr;
        curr = curr + block_size;
        if(curr<(slab+(block_size*block_count))){
            temp->next = (struct block*)curr;
        } else {
            temp->next = NULL;
        }
    }
        p->free_list = (struct block*)slab;
        p->buffer = slab;
        p->block_count = block_count;
        p->block_size = block_size;
    return 0;
    
}

void *pool_alloc(Pool *p) {
    /* TODO: pop the head of the free list, or NULL if empty */
    if (!p->free_list) return NULL;
    struct block *temp = p->free_list;
    p->free_list = p->free_list->next;
    if(temp) temp->next = NULL;
    return temp;
}

void pool_free(Pool *p, void *block) {
    /* TODO: push block back onto the head of the free list */
    struct block *temp = (struct block*)block;
    temp->next = p->free_list;
    p->free_list = temp;
}

void pool_destroy(Pool *p) {
    /* TODO: free the buffer, null things out */
    free(p->buffer);
    p->buffer = NULL;
    p->free_list = NULL;
}

/* ---- test harness: do not edit ---- */
int main(void) {
    Pool p;
    assert(pool_init(&p, sizeof(int), 3) == 0);

    int *a = pool_alloc(&p);
    int *b = pool_alloc(&p);
    int *c = pool_alloc(&p);
    assert(a && b && c);
    assert(pool_alloc(&p) == NULL);   /* pool exhausted */

    *a = 42; *b = 7; *c = -1;         /* memory must be usable */
    assert(*a == 42 && *b == 7 && *c == -1);

    pool_free(&p, b);
    int *d = pool_alloc(&p);
    assert(d == b);                   /* freed slot gets reused */

    pool_free(&p, a);
    pool_free(&p, c);
    pool_free(&p, d);
    /* all three back: should be able to alloc 3 again */
    assert(pool_alloc(&p) && pool_alloc(&p) && pool_alloc(&p));
    assert(pool_alloc(&p) == NULL);

    pool_destroy(&p);
    printf("ALL ASSERTS PASSED\n");
    return 0;
}

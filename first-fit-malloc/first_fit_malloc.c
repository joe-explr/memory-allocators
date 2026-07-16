#include "first_fit_malloc.h"
#define ALIGN(size) (((size) + 15) & ~15)
#define ALIGN_HIGH(size) (((size)+127) & ~127)
typedef struct {
    size_t size;
    int is_free;
} block_header;

typedef struct free_blk {
    size_t size;
    int is_free;
    struct free_blk *next;
    struct free_blk *prev;
} free_blk;
static free_blk *head = NULL;

void *custom_malloc(size_t n){

    size_t actual = ALIGN(n+sizeof(block_header));
    if(actual<sizeof(free_blk)) actual = sizeof(free_blk);
    void *ptr;
    free_blk *block = head;
    while(block!=NULL){
        if(block->size>= actual) {
            if (block->size - actual >= sizeof(free_blk)) {
                free_blk *remainder = (free_blk *)((char *)block + actual);
                remainder->size = block->size - actual;
                remainder->is_free = 1;
                remainder->prev = block->prev;
                remainder->next = block->next;
                if (remainder->prev) remainder->prev->next = remainder;
                else head = remainder;
                if (remainder->next) remainder->next->prev = remainder;
                block->size = actual;
            } else {
                if (block->prev) block->prev->next = block->next;
                else head = block->next;
                if (block->next) block->next->prev = block->prev;
            }
            block_header *hdr = (block_header *)block;
            hdr->is_free = 0;
            return (void *)(hdr + 1);
        }
        block = block->next;
    }
    size_t chunk = ALIGN_HIGH(actual);
    free_blk *new_block = sbrk(chunk);
    if(new_block == (void *)-1) return NULL;
    block_header *hdr = (block_header *)new_block;
    hdr->is_free = 0;
    if((chunk - actual)<sizeof(free_blk)) hdr->size = chunk;
    else {
        hdr->size = actual;
        free_blk *remained = (free_blk *)((char *)hdr + actual);
        remained->is_free = 1;
        remained->size = chunk - actual;
        remained->next = NULL;
        if (head == NULL) {
            head = remained;
            remained->prev = NULL;
        } else {
            free_blk *tail = head;
            while (tail->next != NULL) tail = tail->next;
            tail->next = remained;
            remained->prev = tail;
        }
    }
    ptr = (void *)(hdr +1);
    return ptr;
}
void custom_free(void *ptr);

void print_free_list() {
    printf("Free list: ");
    free_blk *curr = head;
    while (curr) {
        printf("[addr=%p size=%zu] -> ", (void *)curr, curr->size);
        curr = curr->next;
    }
    printf("NULL\n");
}

int main() {
    printf("--- Allocating a, b, c ---\n");
    int *a = custom_malloc(sizeof(int));
    int *b = custom_malloc(sizeof(int) * 10);
    int *c = custom_malloc(sizeof(int));
    *a = 1; *c = 3;
    for (int i = 0; i < 10; i++) b[i] = i;
    print_free_list();

    printf("\n--- Freeing b (middle) ---\n");
    custom_free(b);
    print_free_list();

    printf("\n--- Freeing a (triggers coalesce with b) ---\n");
    custom_free(a);
    print_free_list();

    printf("\n--- Freeing c (triggers coalesce with a+b) ---\n");
    custom_free(c);
    print_free_list();

    printf("\n--- Reusing free block ---\n");
    int *d = custom_malloc(sizeof(int) * 5);
    *d = 99;
    printf("d[0] = %d\n", *d);
    print_free_list();

    return 0;
}

void custom_free(void *ptr){
    free_blk *block = (free_blk *)((char *)ptr - sizeof(block_header));
    block->is_free = 1;
    free_blk *prev = NULL;
    free_blk *curr = head;
    while (curr != NULL && curr < block) { prev = curr; curr = curr->next; }
    block->prev = prev;
    block->next = curr;
    if (prev) prev->next = block;
    else head = block;
    if (curr) curr->prev = block;

    // coalesce with next block if adjacent
    if (block->next && (free_blk *)((char *)block + block->size) == block->next) {
        block->size += block->next->size;
        block->next = block->next->next;
        if (block->next) block->next->prev = block;
    }

    // coalesce with prev block if adjacent
    if (block->prev && (free_blk *)((char *)block->prev + block->prev->size) == block) {
        block->prev->size += block->size;
        block->prev->next = block->next;
        if (block->next) block->next->prev = block->prev;
    }
}
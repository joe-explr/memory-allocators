#include "bucket_allocator.h"
#include <stdlib.h>
#define DEFAULT_SIZE 16

static int count = 1;
int BucketNode_init(Allocator *b, size_t min, size_t max) {
    if(min<DEFAULT_SIZE) min = DEFAULT_SIZE;
    int i =min;
    while(i<max) {
        i *=2;
        count++;
    }
    void *slab = calloc(count,sizeof(BucketHead));
    if(!slab) return -1;
    b->buckets = (BucketHead *)slab;
    size_t block_size = min;
    for(int i =0;i<count;i++) {
        BucketHead *curr = &b->buckets[i];
        curr->head = NULL;
        curr->block_size = block_size;
        block_size *= 2;
        pthread_mutex_init(&curr->lock, NULL);
    }
    b->min = min;
    b->max = max;
    return 0;
}

void *bucket_alloc(Allocator *a, size_t cap) {
    if(cap<DEFAULT_SIZE) cap = DEFAULT_SIZE;
    if(cap>a->max) {
        BucketNode * temp = malloc(sizeof(BucketNode) + cap);
        temp->buffer = (void *)((char *)temp + sizeof(BucketNode));
        temp->next = NULL;
        temp->index = count;
        return temp->buffer;
    }
    int index;
    for(index=0;index<count;index++) {
        if(a->buckets[index].block_size >= cap) {
            break;
        } 
    }

    BucketNode *temp;
    size_t block_size = a->buckets[index].block_size;
    if(!a->buckets[index].head){
        BucketNode *new_block = malloc(sizeof(BucketNode)+block_size);
        a->buckets[index].head = temp;
        temp->next = NULL;
        temp->buffer = (void *)((char *)temp + sizeof(BucketNode));
        temp->index = index;
    }
    
    temp = a->buckets[index].head;
    a->buckets[index].head = a->buckets[index].head->next;
    return temp->buffer;
}

void bucket_free(Allocator *a, void *mem) {
    if(!mem) return;
    BucketNode *temp = (BucketNode*)((char *)mem - sizeof(BucketNode));
    size_t index = temp->index;
    if(index == count) {
        free((void *)temp);
        return;
    } 
    temp->next = a->buckets[index].head;
    a->buckets[index].head = temp;
    return;
}

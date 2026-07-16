#include<stddef.h>
#include<stdlib.h>
#include<limits.h>
#include<pthread.h>




typedef struct BucketNode{
    void *buffer;
    size_t index;
    struct BucketNode *next;
} BucketNode;

typedef struct {
    BucketNode *head;
    size_t block_size;
    pthread_mutex_t lock;
} BucketHead;

typedef struct {
    BucketHead *buckets;
    size_t min;
    size_t max;
} Allocator;

void bucket_free(Allocator *a, void *mem);
void *bucket_alloc(Allocator *a, size_t cap);
int bucket_init(Allocator *b, size_t min, size_t max);

#include "tmalloc.h"

#include <pthread.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>



static const size_t class_sizes[] = {
    16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192,
};
#define NUM_CLASSES ((int)(sizeof(class_sizes) / sizeof(class_sizes[0])))
#define MAX_SMALL   8192       /* anything larger goes straight to mmap       */

#define BATCH       16         /* blocks moved between thread <-> central     */
#define MAX_CACHE   64         /* per-class cache high-water mark before flush */
#define SPAN_BYTES  (64 * 1024)/* bytes carved from mmap per central refill    */


typedef struct block_header {
    int    size_class;   /* 0..NUM_CLASSES-1, or -1 for a large mmap block */
    size_t mmap_len;     /* total mmap length (large blocks only)          */
} block_header;

#define HEADER_SIZE 16
_Static_assert(sizeof(block_header) <= HEADER_SIZE, "block_header exceeds HEADER_SIZE");

static inline block_header *hdr(void *payload) {
    return (block_header *)((char *)payload - HEADER_SIZE);
}
static inline void *payload_of(block_header *h) {
    return (char *)h + HEADER_SIZE;
}

/* Free-list threading: the "next" link lives at the start of the payload. */
static inline void *next_of(void *payload) { return *(void **)payload; }
static inline void  set_next(void *payload, void *nxt) { *(void **)payload = nxt; }



typedef struct {
    void            *list;   /* head payload pointer, NULL if empty */
    pthread_mutex_t  lock;
} central_list;

static central_list central[NUM_CLASSES];


typedef struct {
    void *list[NUM_CLASSES];
    int   count[NUM_CLASSES];
} thread_cache;

static __thread thread_cache tc;
static __thread int          tc_registered;


// Not sure what these are
static pthread_once_t init_once = PTHREAD_ONCE_INIT;
static pthread_key_t  cleanup_key;

static void return_to_central(int c, void *list, int count); 


static void thread_cleanup(void *arg) {
    (void)arg;
    for (int c = 0; c < NUM_CLASSES; c++) {
        if (tc.list[c]) {
            return_to_central(c, tc.list[c], tc.count[c]);
            tc.list[c]  = NULL;
            tc.count[c] = 0;
        }
    }
}

static void global_init(void) {
    for (int c = 0; c < NUM_CLASSES; c++) {
        central[c].list = NULL;
        pthread_mutex_init(&central[c].lock, NULL);
    }
    pthread_key_create(&cleanup_key, thread_cleanup);
}

static inline void ensure_registered(void) {
    pthread_once(&init_once, global_init);
    if (!tc_registered) {
        /* Non-NULL value so thread_cleanup fires at thread exit. */
        pthread_setspecific(cleanup_key, (void *)1);
        tc_registered = 1;
    }
}


static inline int size_to_class(size_t n) {
    for (int c = 0; c < NUM_CLASSES; c++)
        if (class_sizes[c] >= n)
            return c;
    return -1; /* large */
}


static int central_grow(int c) {
    size_t bs      = class_sizes[c] + HEADER_SIZE;
    int    nblocks = (int)(SPAN_BYTES / bs);
    if (nblocks < 1)
        nblocks = 1;

    char *mem = mmap(NULL, (size_t)nblocks * bs, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANON, -1, 0);
    if (mem == MAP_FAILED)
        return -1;

    /* Link every block into the central list. Spans are never unmapped
     * individually — they are reclaimed by the OS at process exit. */
    void *head = central[c].list;
    for (int i = 0; i < nblocks; i++) {
        block_header *h = (block_header *)(mem + (size_t)i * bs);
        h->size_class = c;
        void *pl = payload_of(h);
        set_next(pl, head);
        head = pl;
    }
    central[c].list = head;
    return 0;
}


/* Detach up to `want` blocks from the central list; returns them as a
 * NULL-terminated list via *out and the actual count as the return value
 * (0 on OOM). */
static int fetch_from_central(int c, int want, void **out) {
    pthread_mutex_lock(&central[c].lock);

    if (!central[c].list && central_grow(c) != 0) {
        pthread_mutex_unlock(&central[c].lock);
        *out = NULL;
        return 0;
    }

    void *list = central[c].list;
    void *tail = list;
    int   got  = 1;
    while (got < want && next_of(tail)) {
        tail = next_of(tail);
        got++;
    }
    central[c].list = next_of(tail); /* remainder stays central */
    set_next(tail, NULL);            /* terminate the detached batch */

    pthread_mutex_unlock(&central[c].lock);
    *out = list;
    return got;
}

static void return_to_central(int c, void *list, int count) {
    if (!list)
        return;
    void *tail = list;
    for (int i = 1; i < count; i++)
        tail = next_of(tail);

    pthread_mutex_lock(&central[c].lock);
    set_next(tail, central[c].list);
    central[c].list = list;
    pthread_mutex_unlock(&central[c].lock);
}

static void flush_to_central(int c, int n) {
    void *list = tc.list[c];
    void *tail = list;
    for (int i = 1; i < n; i++) /* walk to the n-th node */
        tail = next_of(tail);

    tc.list[c]   = next_of(tail); /* keep the remainder */
    tc.count[c] -= n;
    set_next(tail, NULL);         /* terminate the batch we hand off */

    return_to_central(c, list, n);
}


static void *large_alloc(size_t n) {
    size_t total = HEADER_SIZE + n;
    char  *mem   = mmap(NULL, total, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANON, -1, 0);
    if (mem == MAP_FAILED)
        return NULL;
    block_header *h = (block_header *)mem;
    h->size_class = -1;
    h->mmap_len   = total;
    return payload_of(h);
}


void *tmalloc(size_t n) {
    if (n == 0)
        return NULL;
    ensure_registered();

    int c = size_to_class(n);
    if (c < 0)
        return large_alloc(n);

    if (!tc.list[c]) {
        void *batch;
        int   got = fetch_from_central(c, BATCH, &batch);
        if (got == 0)
            return NULL; /* out of memory */
        tc.list[c]  = batch;
        tc.count[c] = got;
    }

    void *p    = tc.list[c];   /* pop one from the head */
    tc.list[c] = next_of(p);
    tc.count[c]--;
    return p;
}

void tfree(void *p) {
    if (!p)
        return;
    block_header *h = hdr(p);
    int c = h->size_class;

    if (c < 0) {               /* large block */
        munmap(h, h->mmap_len);
        return;
    }

    set_next(p, tc.list[c]);   /* push onto this thread's cache */
    tc.list[c] = p;
    tc.count[c]++;

    if (tc.count[c] >= MAX_CACHE)
        flush_to_central(c, BATCH);
}

void *tcalloc(size_t nmemb, size_t size) {
    if (nmemb != 0 && size > SIZE_MAX / nmemb) /* overflow guard */
        return NULL;
    size_t total = nmemb * size;
    void  *p     = tmalloc(total);
    if (p)
        memset(p, 0, total);
    return p;
}

void *trealloc(void *p, size_t n) {
    if (!p)
        return tmalloc(n);
    if (n == 0) {
        tfree(p);
        return NULL;
    }

    block_header *h = hdr(p);
    size_t old_usable = (h->size_class < 0)
                            ? h->mmap_len - HEADER_SIZE
                            : class_sizes[h->size_class];
    if (n <= old_usable)
        return p; /* still fits in place */

    void *np = tmalloc(n);
    if (!np)
        return NULL;
    memcpy(np, p, old_usable);
    tfree(p);
    return np;
}

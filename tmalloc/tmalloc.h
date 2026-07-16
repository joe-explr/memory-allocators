#ifndef TMALLOC_H
#define TMALLOC_H

#include <stddef.h>

/*
 * tmalloc — a thread-caching malloc (tcmalloc-style).
 *
 *   thread cache (no lock)  --miss-->  central free list (one lock / size class)
 *                                              --empty-->  span heap (mmap)
 *
 * Each thread owns a per-thread cache of free lists, one per size class, so the
 * common alloc/free path takes no locks at all. On a miss the thread pulls a
 * batch of blocks from the shared central list; when its cache grows too large
 * it flushes a batch back. Requests larger than the biggest size class are
 * served directly from mmap.
 */

void *tmalloc(size_t n);
void  tfree(void *p);
void *tcalloc(size_t nmemb, size_t size);
void *trealloc(void *p, size_t n);

#endif /* TMALLOC_H */

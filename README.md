# Memory Allocators

A collection of memory allocators written from scratch in C, each exploring a
different allocation strategy and set of trade-offs — from a trivial bump
pointer up to a thread-caching `malloc`. Written as a study of how real
allocators work under the hood.

## Allocators

| Allocator | Strategy | Per-object free? | Thread-safe | Backing store |
|-----------|----------|:----------------:|:-----------:|---------------|
| [`arena-allocator`](arena-allocator/) | Bump / linear pointer | No (reset all at once) | No | single `malloc` buffer |
| [`pool-allocator`](pool-allocator/) | Fixed-size free list | Yes, O(1) | No | single `malloc` buffer |
| [`bucket-allocator`](bucket-allocator/) | Power-of-two size buckets | Yes | Yes (per-bucket lock) | `malloc` per block |
| [`first-fit-malloc`](first-fit-malloc/) | First-fit free list + split/coalesce | Yes | No | `sbrk` |
| [`tmalloc`](tmalloc/) | Thread-caching, tcmalloc-style | Yes | Yes (lock-free fast path) | `mmap` spans |

### `arena-allocator` — bump allocator
One contiguous buffer and an offset cursor. `alloc` rounds the cursor up to the
requested alignment and advances it; there is no per-object free — `reset()`
rewinds the cursor to zero and frees everything at once in O(1). The simplest
allocator, ideal for per-frame or per-request scratch memory.

### `pool-allocator` — fixed-size object pool
Hands out blocks of one fixed size. A free block stores nothing useful, so its
first bytes hold a "next" pointer: the pool is a singly linked free list running
*through* its own storage. `alloc` pops the head, `free` pushes onto it — both
O(1), no fragmentation.

### `bucket-allocator` — segregated power-of-two buckets
Maintains a set of buckets, each a free list of blocks of one power-of-two size.
A request is served from the smallest bucket that fits; oversized requests fall
back to a direct `malloc`. Each bucket carries its own mutex, so threads working
on different size classes don't contend.

### `first-fit-malloc` — first-fit `malloc`/`free`
A general-purpose allocator over an `sbrk`-grown heap. Each block carries a size
header; `malloc` walks a free list and takes the first block that fits, splitting
off the remainder when it's large enough. Demonstrates block splitting and the
classic header-before-payload layout.

### `tmalloc` — thread-caching malloc
The most complete allocator here — a tcmalloc-style design with three tiers:

```
per-thread cache (TLS, no lock)  →  central lists (1 lock / size class)  →  mmap spans
        fast path                       refill / flush                        OS memory
```

- **Size classes**: requests are rounded up to one of ten classes (16 … 8192
  bytes); anything larger goes straight to `mmap`.
- **Lock-free fast path**: each thread owns a free list per size class in
  thread-local storage, so the common `tmalloc`/`tfree` path takes no locks.
- **Batched transfers**: on a cache miss a thread pulls a batch of blocks from
  the shared central list; when its cache grows too large it flushes a batch
  back, amortizing lock cost.
- **16-byte block header** lets `tfree` recover a pointer's size class (or
  recognize a large `mmap` block) from the user pointer alone.
- **Thread-exit cleanup** returns a dying thread's cached blocks to the central
  lists via a `pthread_key_t` destructor.

Public API: `tmalloc`, `tfree`, `tcalloc`, `trealloc`.

## Building & testing

Each allocator is a small, self-contained set of `.c`/`.h` files with no build
system — compile directly with `cc`/`clang`.

`tmalloc` ships with a multithreaded stress test that checks alignment, verifies
block contents survive alloc/free churn, and exercises `tcalloc`/`trealloc`:

```sh
cd tmalloc

# functional test
cc -O2 -pthread tmalloc.c tmalloc_test.c -o tmalloc_test && ./tmalloc_test

# with the thread sanitizer (data-race check)
cc -O1 -g -pthread -fsanitize=thread   tmalloc.c tmalloc_test.c -o tmalloc_test_tsan && ./tmalloc_test_tsan

# with the address sanitizer (memory-error check)
cc -O1 -g -pthread -fsanitize=address  tmalloc.c tmalloc_test.c -o tmalloc_test_asan && ./tmalloc_test_asan
```

The other allocators include inline `assert`-based drills; compile the relevant
`.c` file and run it, e.g.:

```sh
cc -O2 pool-allocator/pool_allocator.c pool-allocator/pool_drill.c -o pool && ./pool
```

## License

No license specified — personal study project.

# ft_malloc

A custom implementation of `malloc`, `free`, `realloc` and `calloc`, built on `mmap`/`munmap`, as a shared library that can replace the libc allocator with `LD_PRELOAD`.

# Build

```
make                      # builds libft_malloc_$HOSTTYPE.so and the libft_malloc.so symlink
HOSTTYPE=Testing make re  # HOSTTYPE defaults to `uname -m`_`uname -s`
```

Run any program with it:

```
LD_LIBRARY_PATH=. LD_PRELOAD=libft_malloc.so ./program
```

# Tests

```
make 42test T=0..5        # builds and runs 42_eval_docs/testT.c with /usr/bin/time -v (page reclaims)
make tests                # valid, error and speed tests in tests/
make -C tests system      # runs real programs under valgrind with and without the library
```

The test build temporarily renames `malloc`, `free`, `realloc` and `calloc` to `ft_*` with `scripts/ft_prefix.py PRE` and restores them with `POST`. If a test build is interrupted, run `python scripts/ft_prefix.py POST` to restore the sources.

# Description

**Heaps (t_heap)**: Memory regions obtained with `mmap`. There are three heap types:
- TINY: allocations up to 128 bytes, heaps of 6 pages
- SMALL: allocations up to 1024 bytes, heaps of 26 pages
- LARGE: anything bigger, one heap per allocation, sized to the request

A heap is returned with `munmap` once it is entirely free, except the last TINY or SMALL heap, which is kept for reuse.

**Chunks (t_chunk)**: Inline headers placed right before each payload. They track the payload size, the free state, the owning heap and the neighbouring chunks (all chunks of a heap form a doubly linked list in address order).

**Intrusive Free List**: When a chunk is freed, the empty payload area is used to store the `next_free`/`prev_free` pointers of the heap's free list, so free chunks need no extra metadata.

**Alignment**: Every returned address is 16-byte aligned, as the x86-64 ABI requires (`alignof(max_align_t)`). The heap header and the chunk header are padded to 48 bytes and every requested size is rounded up to a multiple of 16, so every payload starts on a 16-byte boundary.

## Malloc

The requested size picks the heap type. The free lists of the heaps of that type are searched first fit; the chosen free chunk is split when the remaining space is large enough to hold a new free chunk, otherwise it is handed out whole. If no heap has room, a new heap is mapped.

## Free

When a chunk is freed it is merged with its neighbouring chunks if they are free. If the previous chunk is free, the freed chunk is absorbed into it, which is already in the free list; otherwise the freed chunk is prepended to the free list. Then the next chunk is absorbed if it is free.
The free list is expected to be short in most common scenarios, while the all-chunks list is long, with every chunk right after the previous one in memory. Free chunks are not adjacent to each other, which is why they get their own list.

## Realloc

Shrinking keeps the same address and gives the freed tail to the next free chunk, or turns it into a new free chunk when it is large enough. Growing first tries to take the space from the next chunk if it is free; otherwise a new chunk is allocated, the data is copied and the old chunk is freed. If the new allocation fails, the original chunk is left untouched and `NULL` is returned.

## Calloc

`calloc` is not required by the subject but is implemented so that programs run with `LD_PRELOAD` never mix pointers from the libc heap with this allocator. It checks `nmemb * size` for overflow, then calls `malloc` and zeroes the memory.

# Errors

#### mmap error

If `mmap` fails, which usually happens when there is no memory left, `malloc`, `calloc` and `realloc` return `NULL`.

#### double free

Freeing a chunk that is already free writes `ERROR: free(): double free detected` to stderr and returns without touching the heap. Unlike glibc it does not abort, as the subject does not allow it.

#### heap metadata corruption

Not detected yet. An error function exists (`errorHeapMetadataCorruption`, which prints `<function>(): heap metadata corrupted` and aborts) but nothing calls it.

# Notes on inner workings of Memory

```
High addresses
┌─────────────────────┐
│      Stack          │  ← grows downward
│         ↓           │
│                     │
│    (unmapped gap)   │
│                     │
│         ↑           │
│      Heap           │  ← grows upward
├─────────────────────┤
│      BSS            │  (uninitialised globals)
├─────────────────────┤
│      Data           │  (initialised globals)
├─────────────────────┤
│      Text (rodata)  │  (your code)
└─────────────────────┘
Low addresses
```

BSS, Data and Text have a fixed size and can not be deallocated
if a global variable is known at compile time and immutable then it will live in .rodata rather than .data.

```
constexpr int x = 42;   // known + immutable              → .rodata
int y = 42;             // known + mutable                → .data
int z;                  // known (implicitly 0) + mutable → .bss
int w = get_value();    // unknown + mutable              → stack or heap
```

On POSIX systems mmap return MAP_FAILED on error which is defined as (void*)-1:
  (void*)-1 => this operation returns a pointer address that is not existent in memory and is used to indicate that there is an error, it is used in cases where using NULL would not be a valid way to signify that an error has occured.

- virtual memory maps pages to physical memory.
- mmap returns a pointer to the start of a memory page it may map multiple pages on one function call and will always map a whole amount of memory pages.
- One page is usually 4kb (4096 bytes).

# Links

https://circuitlabs.net/advanced-file-i-o-memory-mapped-files-mmap-munmap/
https://danluu.com/malloc-tutorial/
https://www.iditect.com/program-example/c--implementing-your-own-mallocfree-with-mmap-and-munmap.html
https://medium.com/a-42-journey/how-to-create-your-own-malloc-library-b86fedd39b96
https://levelup.gitconnected.com/malloc-from-scratch-dbc1bc23dfde
https://course.ccs.neu.edu/cs3650sp23/a07.html
https://cs.wellesley.edu/~cs240/f23/slides/malloc.pdf

og: https://www.yumpu.com/en/document/read/5857476/a-malloc-tutorial/7

# PS

For the LSP to work, generate `compile_commands.json` with [bear](https://github.com/rizsotto/Bear):

```
bear -- make re
```

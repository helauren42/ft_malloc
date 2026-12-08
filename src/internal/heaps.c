#include "malloc.h"
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/mman.h>

t_glob g_global = {NULL, NULL, NULL, 0, PTHREAD_MUTEX_INITIALIZER};

inline t_heap **getFirstHeap(const enum HEAP_TYPE heap_type) {
  switch (heap_type) {
  case TINY:
    return &g_global.tiny_first;
  case SMALL:
    return &g_global.small_first;
  case LARGE:
    return &g_global.large_first;
  default:
    debugError("getFirstHeap default case");
    return NULL;
  }
}

inline static t_heap *newLimitedHeap(const enum HEAP_TYPE heap_type) {
  size_t heap_size = heap_type == TINY ? TINY_HEAP_SIZE : SMALL_HEAP_SIZE;
  t_heap *new_heap = NULL;
  new_heap = mmap(NULL, heap_size, MMAP_PROT, MMAP_FLAGS, -1, 0);
  if (new_heap == MAP_FAILED)
    return MAP_FAILED;
  return new_heap;
}

// TODO add header to caculation
/*
 * @param heapMinSize is payload size + chunk header size + heap header size
 * */
inline static size_t newHeapSize(const size_t heapMinSize, const enum HEAP_TYPE heap_type) {
  if (heap_type == TINY)
    return TINY_HEAP_SIZE;
  else if (heap_type == SMALL)
    return SMALL_HEAP_SIZE;
  else {
    size_t ret = PAGE_SIZE;
    while (ret < heapMinSize + T_HEAP_SIZE + T_CHUNK_SIZE)
      ret += PAGE_SIZE;
    return ret;
  }
}

inline static void initNewHeap(t_heap *new_heap, const enum HEAP_TYPE heap_type, const size_t heapMinSize) {
  static const size_t HEADERS_SIZE = T_HEAP_SIZE + T_CHUNK_SIZE;
  // new heap
  new_heap->heap_type = heap_type;
  new_heap->next = NULL;
  new_heap->prev = NULL; // prev is set inside appendNewHeap
  new_heap->first_free_chunk = (void *)new_heap + T_HEAP_SIZE;
  new_heap->first_chunk = (t_chunk *)new_heap->first_free_chunk;
  new_heap->size = newHeapSize(heapMinSize, heap_type);
  // first_free_chunk
  t_free_chunk *first_free_chunk = new_heap->first_free_chunk;
  first_free_chunk->prev = NULL;
  first_free_chunk->next = NULL;
  first_free_chunk->is_free = true;
  first_free_chunk->heap = new_heap;
  first_free_chunk->next_free = NULL;
  first_free_chunk->prev_free = NULL;
  // both
  switch (heap_type) {
  case TINY:
    first_free_chunk->payload_bytes = TINY_HEAP_SIZE - HEADERS_SIZE;
    debugVal("", "first_free_chunk->payload_bytes: ", first_free_chunk->payload_bytes);
    break;
  case SMALL:
    first_free_chunk->payload_bytes = SMALL_HEAP_SIZE - HEADERS_SIZE;
    break;
  case LARGE:
    first_free_chunk->payload_bytes = newHeapSize(heapMinSize, heap_type) - HEADERS_SIZE; // TOCHECK
    break;
  default:
    debugError("errorHeapMetadataCorruption default case");
  }
}

inline static void appendNewHeap(t_heap *new_heap, const enum HEAP_TYPE heap_type) {
  t_heap **first_heap;
  switch (heap_type) {
  case TINY:
    first_heap = &g_global.tiny_first;
    break;
  case SMALL:
    first_heap = &g_global.small_first;
    break;
  case LARGE:
    first_heap = &g_global.large_first;
    break;
  default:
    debugError("appendNewHeap heap_type error");
    return;
  }
  if (!*first_heap)
    *first_heap = new_heap;
  else {
    t_heap *next_heap = *first_heap;
    next_heap->prev = new_heap;
    new_heap->next = next_heap;
    *first_heap = new_heap;
    debugInfo("appended new heap");
  }
}

inline t_heap *newHeap(const enum HEAP_TYPE heap_type, const size_t heapMinSize) {
  t_heap *new_heap;
  if (heap_type == LARGE) {
    new_heap = mmap(NULL, newHeapSize(heapMinSize, LARGE), MMAP_PROT, MMAP_FLAGS, -1, 0);
  } else {
    new_heap = newLimitedHeap(heap_type);
  }
  if (new_heap == MAP_FAILED)
    return debugError("map failed bruhh"), NULL;
  initNewHeap(new_heap, heap_type, heapMinSize);
  appendNewHeap(new_heap, heap_type);
  return new_heap;
}

inline void removeHeap(t_heap *heap) {
  debugInfo("REMOVING HEAP");
  t_heap *prev = heap->prev;
  t_heap *next = heap->next;
  if (next)
    next->prev = prev;
  if (prev) {
    prev->next = next;
  } else {
    const enum HEAP_TYPE heap_type = heap->heap_type;
    t_heap **heap = getFirstHeap(heap_type);
    if (next)
      (*heap) = next;
    else
      (*heap) = NULL;
  }
  munmap(heap, heap->size);
}

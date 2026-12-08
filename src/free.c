#include "malloc.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>

// absorbs the next physical chunk if free. fc must be free.
inline static void mergeNext(t_free_chunk *fc, t_heap *heap) {
  t_free_chunk *next = (t_free_chunk *)fc->next;
  if (!next || !next->is_free)
    return;
  unlinkFreeChunk(next, heap);
  fc->payload_bytes += next->payload_bytes + T_CHUNK_SIZE;
  fc->next = next->next;
  if (fc->next)
    fc->next->prev = (t_chunk *)fc;
}

inline void prependFreeChunk(t_free_chunk *new_free_chunk, t_heap *heap) {
  if (!heap->first_free_chunk) {
    heap->first_free_chunk = new_free_chunk;
    new_free_chunk->prev_free = NULL;
    new_free_chunk->next_free = NULL;
  } else {
    new_free_chunk->next_free = heap->first_free_chunk;
    new_free_chunk->prev_free = NULL;
    heap->first_free_chunk->prev_free = new_free_chunk;
    heap->first_free_chunk = new_free_chunk;
  }
}

void free(void *ptr) {
  if (!ptr)
    return;
  pthread_mutex_lock(&g_global.mutex);
  g_global.function_called = FREE_FUNC;
  t_chunk *chunk = getHeaderAddr(ptr);
  if (chunk->is_free) {
    pthread_mutex_unlock(&g_global.mutex);
    errorDoubleFree();
    return;
  }
  t_heap *heap = chunk->heap;
  t_free_chunk *fc = (t_free_chunk *)chunk;
  t_free_chunk *prev = (t_free_chunk *)chunk->prev;
  fc->is_free = true;
  if (prev && prev->is_free) {
    // prev is already in the free list: grow it over this chunk
    prev->payload_bytes += fc->payload_bytes + T_CHUNK_SIZE;
    prev->next = fc->next;
    if (prev->next)
      prev->next->prev = (t_chunk *)prev;
    fc = prev;
  } else {
    prependFreeChunk(fc, heap);
  }
  mergeNext(fc, heap);
  // whole heap is free: give it back unless it is the last tiny/small heap
  if (!fc->prev && !fc->next && (heap->heap_type == LARGE || heap->next || heap->prev))
    removeHeap(heap);
  pthread_mutex_unlock(&g_global.mutex);
}

#include "malloc.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>

#define MIN_FREE_PAYLOAD 16

// grow chunk in place by eating the front of the next chunk if it is free
static inline bool try_expand(t_chunk *chunk, const size_t diff) {
  pthread_mutex_lock(&g_global.mutex);
  t_free_chunk *next = (t_free_chunk *)chunk->next;
  if (!next || !next->is_free || next->payload_bytes < diff + MIN_FREE_PAYLOAD) {
    pthread_mutex_unlock(&g_global.mutex);
    return false;
  }
  t_free_chunk *new_next = (t_free_chunk *)((uintptr_t)next + diff);
  relocateFreeChunk(next, new_next, chunk->heap);
  new_next->payload_bytes -= diff;
  chunk->payload_bytes += diff;
  pthread_mutex_unlock(&g_global.mutex);
  return true;
}

// shrink chunk in place, giving the tail to the next free chunk or to a new one
static inline void retract(t_chunk *chunk, const size_t diff) {
  pthread_mutex_lock(&g_global.mutex);
  t_heap *heap = chunk->heap;
  t_free_chunk *next = (t_free_chunk *)chunk->next;
  if (next && next->is_free) {
    t_free_chunk *new_next = (t_free_chunk *)((uintptr_t)next - diff);
    relocateFreeChunk(next, new_next, heap);
    new_next->payload_bytes += diff;
    chunk->payload_bytes -= diff;
  } else if (diff >= NewFreeChunkMinSize(heap->heap_type) && diff >= T_CHUNK_SIZE + MIN_FREE_PAYLOAD) {
    chunk->payload_bytes -= diff;
    t_free_chunk *nf = (t_free_chunk *)((uintptr_t)chunk + T_CHUNK_SIZE + chunk->payload_bytes);
    nf->next = chunk->next;
    if (nf->next)
      nf->next->prev = (t_chunk *)nf;
    nf->prev = chunk;
    chunk->next = (t_chunk *)nf;
    nf->heap = heap;
    nf->payload_bytes = diff - T_CHUNK_SIZE;
    nf->is_free = true;
    prependFreeChunk(nf, heap);
  }
  pthread_mutex_unlock(&g_global.mutex);
}

void *realloc(void *ptr, size_t size) {
  if (!ptr)
    return malloc(size);
  if (size == 0) {
    free(ptr);
    return NULL;
  }
  if (size > SIZE_MAX - ALIGNMENT)
    return NULL;
  size = ALIGN(size);
  t_chunk *chunk = getHeaderAddr(ptr);
  pthread_mutex_lock(&g_global.mutex);
  const size_t curr_size = chunk->payload_bytes;
  pthread_mutex_unlock(&g_global.mutex);
  if (size == curr_size)
    return ptr;
  if (size < curr_size) {
    retract(chunk, curr_size - size);
    return ptr;
  }
  if (try_expand(chunk, size - curr_size))
    return ptr;
  void *new_ptr = malloc(size);
  if (!new_ptr)
    return NULL;
  ft_memcpy(new_ptr, ptr, curr_size);
  free(ptr);
  return new_ptr;
}

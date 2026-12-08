#include "malloc.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <unistd.h>

inline size_t NewFreeChunkMinSize(const enum HEAP_TYPE heap_type) {
  static const size_t sizes[LARGE + 1] = {[TINY] = T_FREE_CHUNK_SIZE, [SMALL] = SMALL_MIN_PAYLOAD, [LARGE] = LARGE_MIN_PAYLOAD};
  return sizes[heap_type];
}

inline void unlinkFreeChunk(t_free_chunk *fc, t_heap *heap) {
  if (fc->prev_free)
    fc->prev_free->next_free = fc->next_free;
  else
    heap->first_free_chunk = fc->next_free;
  if (fc->next_free)
    fc->next_free->prev_free = fc->prev_free;
}

// moves a free chunk header (regions may overlap), fixing every pointer to it
inline void relocateFreeChunk(t_free_chunk *old_pos, t_free_chunk *new_pos, t_heap *heap) {
  const t_free_chunk tmp = *old_pos;
  *new_pos = tmp;
  if (tmp.prev)
    tmp.prev->next = (t_chunk *)new_pos;
  if (tmp.next)
    tmp.next->prev = (t_chunk *)new_pos;
  if (tmp.prev_free)
    tmp.prev_free->next_free = new_pos;
  else
    heap->first_free_chunk = new_pos;
  if (tmp.next_free)
    tmp.next_free->prev_free = new_pos;
}

inline static void addNewFreeChunk(const size_t new_payload_size, t_free_chunk *unfreeing, t_heap *heap, const size_t extra_bytes) {
  // the tail of unfreeing becomes a new free chunk that takes unfreeing's place in the free list
  t_free_chunk *nf = (void *)(unfreeing) + T_CHUNK_SIZE + new_payload_size;
  nf->next = unfreeing->next;
  if (nf->next)
    nf->next->prev = (t_chunk *)nf;
  nf->prev = (t_chunk *)unfreeing;
  unfreeing->next = (t_chunk *)nf;
  nf->prev_free = unfreeing->prev_free;
  nf->next_free = unfreeing->next_free;
  if (nf->prev_free)
    nf->prev_free->next_free = nf;
  else
    heap->first_free_chunk = nf;
  if (nf->next_free)
    nf->next_free->prev_free = nf;
  nf->payload_bytes = extra_bytes - T_CHUNK_SIZE;
  nf->is_free = true;
  nf->heap = heap;
  unfreeing->payload_bytes -= extra_bytes;
  unfreeing->is_free = false;
}

// TODO check for heap metadata corruption
static t_chunk *unfreeChunk(const size_t bytesNeeded, t_free_chunk *unfreeing, t_heap *heap, const enum HEAP_TYPE heap_type) {
  size_t new_payload_size = bytesNeeded < 16 ? 16 : bytesNeeded;
  const size_t extra_bytes = unfreeing->payload_bytes - new_payload_size;
  // if split_chunk is true we need to create new free chunk from the memory space that is left otherwise the chunk will be bigger than what has been requested
  const bool split_chunk = unfreeing->payload_bytes >= new_payload_size && extra_bytes >= NewFreeChunkMinSize(heap_type);
  unfreeing->heap = heap;
  if (split_chunk) {
    addNewFreeChunk(new_payload_size, unfreeing, heap, extra_bytes);
  } else {
    unlinkFreeChunk(unfreeing, heap);
    unfreeing->is_free = false;
  }
  return (t_chunk *)unfreeing;
}

inline static t_chunk *findChunkInExistingHeaps(const enum HEAP_TYPE heap_type, t_heap *heap, const size_t bytes_needed) {
  // iterate through heaps
  while (heap) {
    // iterate through heaps
    t_free_chunk *free_chunk = heap->first_free_chunk;
    while (free_chunk) {
      if (free_chunk->payload_bytes >= bytes_needed) {
        t_chunk *new_chunk = unfreeChunk(bytes_needed, free_chunk, heap, heap_type);
        debugInfo("Returning allocated chunk");
        return new_chunk;
      }
      free_chunk = free_chunk->next_free;
    }
    heap = heap->next;
  }
  return NULL;
}

// retrieve last heap from newHeap returned val and trim this up
inline t_chunk *allocChunk(const size_t payloadSize) {
  const enum HEAP_TYPE heap_type = getHeapType(payloadSize);
  const size_t heapMinSize = payloadSize + T_HEAP_SIZE + T_CHUNK_SIZE;
  t_heap **first_heap = getFirstHeap(heap_type);
  // if there is no first heap create a new heap and check it worked
  if (!first_heap || !*first_heap) {
    if (!newHeap(heap_type, heapMinSize))
      return debugError("Failed to create new heap\n"), NULL;
    first_heap = getFirstHeap(heap_type);
    if (!first_heap || !*first_heap)
      return debugError("get first heap returned null when newHeap succeeded"), NULL;
  }
  t_chunk *new_chunk = findChunkInExistingHeaps(heap_type, *first_heap, payloadSize);
  if (!new_chunk) {
    if (!newHeap(heap_type, heapMinSize))
      return NULL;
    new_chunk = findChunkInExistingHeaps(heap_type, *first_heap, payloadSize);
    if (!new_chunk)
      return debugError("Failed to allocatate chunk"), NULL;
  }
  return new_chunk;
}

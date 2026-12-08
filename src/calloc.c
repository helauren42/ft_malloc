#include "malloc.h"

void *calloc(size_t nmemb, size_t size) {
  if (size && nmemb > SIZE_MAX / size)
    return NULL;
  const size_t total = nmemb * size;
  void *ptr = malloc(total);
  if (ptr)
    ft_bzero(ptr, total);
  return ptr;
}

#include "malloc.h"
#include <stdint.h>

void ft_bzero(void *dst, const size_t n) {
  size_t i;

  i = 0;
  while (i < n) {
    ((char *)dst)[i] = 0;
    i++;
  }
}

int ft_strlen(const char *str) {
  int i;

  i = 0;
  while (str[i])
    i++;
  return (i);
}

char *ft_strcpy(char *dest, char *src) {
  int i;

  i = 0;
  while (src[i]) {
    dest[i] = src[i];
    i++;
  }
  dest[i] = src[i];
  return (dest);
}

void *ft_memcpy(void *dst, const void *src, const size_t n) {
  if (!src || !dst || n == 0)
    return (dst);

  size_t i = 0;
  static const unsigned short incr = sizeof(__int128);

  __int128 *dst_128 = (__int128 *)dst;
  const __int128 *src_128 = (__int128 *)src;
  uint8_t *dst_8 = (uint8_t *)dst;
  const uint8_t *src_8 = (const uint8_t *)src;

  while (i + incr <= n) {
    dst_128[i / incr] = src_128[i / incr];
    i += incr;
  }
  while (i < n) {
    dst_8[i] = src_8[i];
    i++;
  }

  return dst;
}

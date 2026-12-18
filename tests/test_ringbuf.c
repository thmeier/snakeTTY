#include "ringbuf.h"
#include <stddef.h>
#include <stdio.h>

void print_ringbuf(ringbuf_t *buf) {
  printf("[head: %zu | tail: %zu | len: %zu | cap: %zu @ elem_sz: %zu]\n",
         buf->head, buf->tail, buf->len, buf->cap, buf->elem_sz);
  printf("[");
  for (size_t i = 0; i < buf->cap; ++i) {
    void *elem_addr = ringbuf_get(buf, i);
    int elem = *(int *)elem_addr;
    printf("%2d ", elem);
  }
  // moves cursor one to the left, to discard trailing space
  printf("\033[D]\n");
}

int main(void) {
  printf("- ringbuf_new -----------------------\n");

  size_t cap = 8;
  ringbuf_t *buf = ringbuf_new(sizeof(int), cap);
  print_ringbuf(buf);

  printf("\n");
  printf("- ringbuf_set -----------------------\n");

  int value = 7;
  ringbuf_set(buf, cap - 3, &value);
  print_ringbuf(buf);

  printf("\n");
  printf("- ringbuf_insert_head loop(0, cap) --\n");

  size_t cap_fixed = buf->cap;
  for (size_t i = 0; i < cap_fixed; ++i) {
    ringbuf_insert_head(buf, &i);
    print_ringbuf(buf);
  }

  printf("\n");
  printf("- ringbuf_pop_tail ------------------\n");
  int tail_value = *(int *)ringbuf_pop_tail(buf);
  printf("tail_value = %d\n", tail_value);
  print_ringbuf(buf);

  printf("\n");
  printf("- ringbuf_insert_head/pop_tail (cap, 1.4cap) -\n");
  for (size_t i = cap_fixed; i < 14; ++i) {
    ringbuf_insert_head(buf, &i);
    ringbuf_pop_tail(buf);
    print_ringbuf(buf);
  }

  printf("\n");
  printf("- ringbuf_insert_head x5 ---------------\n");
  for (size_t i = 14; i < 14 + 5; ++i) {
    ringbuf_insert_head(buf, &i);
    print_ringbuf(buf);
  }

  printf("\n");
  printf("- done ------------------------------\n");
}

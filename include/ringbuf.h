#ifndef RINGBUF_H
#define RINGBUF_H

#include <stdlib.h>

typedef struct ringbuffer {
  void *data;
  // head and tail pointer
  size_t head, tail;
  // number of elements in buffer
  size_t len;
  // capacity of buffer
  size_t cap;
  // number of bytes of each element
  size_t elem_sz;
} ringbuf_t;

// init
ringbuf_t *ringbuf_new(size_t elem_sz, size_t init_cap);
void ringbuf_free(ringbuf_t *buf);

// read values
void *ringbuf_get(ringbuf_t *buf, size_t i);
void *ringbuf_get_head(ringbuf_t *buf);
void *ringbuf_get_tail(ringbuf_t *buf);

// set values
void ringbuf_set(ringbuf_t *buf, size_t i, void *elem);
void ringbuf_set_head(ringbuf_t *buf, void *elem);
void ringbuf_set_tail(ringbuf_t *buf, void *elem);

// increment pointers
void ringbuf_inc_head(ringbuf_t *buf);
void ringbuf_inc_tail(ringbuf_t *buf);

// decrement pointers
void ringbuf_dec_head(ringbuf_t *buf);
void ringbuf_dec_tail(ringbuf_t *buf);

// set and increment head
void ringbuf_insert_head(ringbuf_t *buf, void *elem);
// set and decrement tail
void ringbuf_insert_tail(ringbuf_t *buf, void *elem);
// get and decrement head
void *ringbuf_pop_head(ringbuf_t *buf);
// get and increment tail
void *ringbuf_pop_tail(ringbuf_t *buf);

// normalize underlying buffer
void ringbuf_normalize(ringbuf_t *buf);
// resize underlying buffer
void ringbuf_resize(ringbuf_t *buf, size_t cap_new);

// print
void ringbuf_print(ringbuf_t *buf, void (*fmtfunc)(void *));
void ringbuf_print_state(ringbuf_t *buf, void (*fmtfunc)(void *));

#endif

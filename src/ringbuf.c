#include "ringbuf.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Initialize new ring buffer.
 */
ringbuf_t *ringbuf_new(size_t elem_sz, size_t cap_init) {
  if (cap_init < 2) {
    return NULL; // otherwise resizing wouldn't work
  }
  ringbuf_t *buf = (ringbuf_t *)malloc(sizeof(ringbuf_t));
  if (!buf) {
    return NULL;
  }
  buf->head = 0;
  buf->tail = 0;
  buf->len = 0;
  buf->cap = cap_init;
  buf->elem_sz = elem_sz;
  buf->data = malloc(cap_init * elem_sz);
  if (!buf->data) {
    return NULL;
  }
  return buf;
}

/*
 * Free ring buffer.
 */
void ringbuf_free(ringbuf_t *buf) {
  free(buf->data);
  free(buf);
}

//
// READING ELEMENTS
//

/*
 * Return pointer to element i.
 */
void *ringbuf_get(ringbuf_t *buf, size_t i) {
  // &buf->data[i];
  return buf->data + i * buf->elem_sz;
}

/*
 * Return pointer to the head element.
 */
void *ringbuf_get_head(ringbuf_t *buf) { return ringbuf_get(buf, buf->head); }

/*
 * Return pointer to the tail element.
 */
void *ringbuf_get_tail(ringbuf_t *buf) { return ringbuf_get(buf, buf->tail); }

//
// SETTING ELEMENTS
//

/*
 * Set element pointed at by head or tail.
 * NOTE: elem musn't alias buf->data
 */
void ringbuf_set(ringbuf_t *buf, size_t i, void *elem) {
  // TODO: should add a check to see if elem is aliasing.
  // if addr(elem) between addr(buf->data[0]) and addr(buf->data[buf->cap])
  // then use memmove else memcpy
  memcpy(ringbuf_get(buf, i), elem, buf->elem_sz);
}

/*
 * Set head element.
 */
void ringbuf_set_head(ringbuf_t *buf, void *elem) {
  ringbuf_set(buf, buf->head, elem);
}

/*
 * Set tail element.
 */
void ringbuf_set_tail(ringbuf_t *buf, void *elem) {
  ringbuf_set(buf, buf->tail, elem);
}

//
// INCREMENT POINTERS
//

/*
 * Decrement length with respect to the ringbuffer's capacity.
 */
static void ringbuf_dec_len(ringbuf_t *buf) {
  buf->len -= 1;
  buf->len %= buf->cap;
}

/*
 * Increment length with respect to the ringbuffer's capacity.
 */
static void ringbuf_inc_len(ringbuf_t *buf) {
  buf->len += 1;
  buf->len %= buf->cap;
}

/*
 * Increment / advance either the head or tail pointer of the ringbuffer.
 */
static void ringbuf_inc(ringbuf_t *buf, size_t *buf_head_or_tail) {
  // advance head to next element slot
  *buf_head_or_tail += 1;
  // loop around if neeeded
  *buf_head_or_tail %= buf->cap;
}

/*
 * Increment / advance ringbuffer's head.
 */
void ringbuf_inc_head(ringbuf_t *buf) {
  ringbuf_inc(buf, &buf->head);
  ringbuf_inc_len(buf);
}

/*
 * Increment / advance ringbuffer's tail.
 */
void ringbuf_inc_tail(ringbuf_t *buf) {
  ringbuf_inc(buf, &buf->tail);
  ringbuf_dec_len(buf);
}

//
// DECREMENT POINTERS
//

/*
 * Decrement either the head or tail pointer of the ringbuffer.
 */
static void ringbuf_dec(ringbuf_t *buf, size_t *buf_head_or_tail) {
  // advance head to next element slot
  *buf_head_or_tail -= 1;
  // loop around if neeeded
  *buf_head_or_tail %= buf->cap;
}

/*
 * Decrement ringbuffer's head.
 */
void ringbuf_dec_head(ringbuf_t *buf) {
  ringbuf_dec(buf, &buf->head);
  ringbuf_dec_len(buf);
}

/*
 * Decrement ringbuffer's tail.
 */
void ringbuf_dec_tail(ringbuf_t *buf) {
  ringbuf_dec(buf, &buf->tail);
  ringbuf_inc_len(buf);
}

//
// MAINTAINANCE
//

/*
 * Normalize ringbuffer.
 * Re-organizes data buffer such that tail starts from 0 and head is cap - 1.
 */
void ringbuf_normalize(ringbuf_t *buf) {
  if (buf->tail <= buf->head) {
    return;
  }

  // case: buf->tail > buf->head
  //
  // this means that the ring buffer has a
  // - head region, ranging from 0 to buf->head - 1
  // - tail region, ranging from buf->tail to buf->cap - 1
  //
  // The goal of this code is to move the tail region to the start of buf->data.
  // Before that can happen, the head region must be moved out of the way, i.e.
  // copied to a temporary buffer, but only if the head region has at least one
  // element, if and only if buf->head > 0, otherwise we can safely overwrite
  // it.

  // number of elements/bytes of the head region
  size_t n_elem_head_region = buf->head;
  size_t n_bytes_head_region = n_elem_head_region * buf->elem_sz;
  // number of elements/bytes of the tail region
  size_t n_elem_tail_region = buf->cap - buf->tail;
  size_t n_bytes_tail_region = n_elem_tail_region * buf->elem_sz;

  if (n_elem_head_region > 0) {
    // case: head region has at least one element
    void *temp_head_region = malloc(n_bytes_head_region);
    if (!temp_head_region) {
      printf("ringbuf_normalize: temp buffer allocation failed!\n");
      exit(EXIT_FAILURE);
    }
    memcpy(temp_head_region, buf->data, n_bytes_head_region);
    memmove(buf->data, ringbuf_get_tail(buf), n_bytes_tail_region);
    memcpy(ringbuf_get(buf, n_elem_tail_region), temp_head_region,
           n_bytes_head_region);
    free(temp_head_region);

  } else {
    // case: head region is empty, just overwrite
    memmove(buf->data, ringbuf_get_tail(buf), n_bytes_tail_region);
  }

  // adjust pointers
  buf->tail = 0;
  buf->head = buf->len; // buf->len = n_elem_tail + n_elem_head + 1
}

/*
 * Resize ringbuffer to new capacity.
 * Returns zero if successful, else non-zero.
 */
int ringbuf_resize(ringbuf_t *buf, size_t cap_new) {
  size_t cap_old = buf->cap;
  if (cap_new == cap_old) {
    // nothing to do
    return 0;
  }

  if (cap_new < cap_old) {
    printf("Shrinking buffer not yet implemented!\n");
    // TODO: implement ringbuf_shrink()
    return -1;
  }

  // implementation of ringbuf_grow()
  void *data_new = realloc(buf->data, cap_new * buf->elem_sz);
  if (!data_new) {
    printf("Reallocation of ringbuffer failed!\n");
    return -1;
  }
  buf->cap = cap_new;
  buf->data = data_new;

  // depending on the state of the ringbuffer, we need to move some data around
  // the state is defined by the head and tail pointers

  // case: tail < head  === addr(buf->data[tail]) < addr(buf->data[head])
  // in this case, nothing needs to be done, as realloc guarantees that the data
  // up to the minimum of cap_old and cap_new is copied
  if (buf->tail < buf->head) {
    return 0;
  }

  // case: tail = head  === addr(buf->data[tail]) = addr(buf->data[head])
  // this should never be the case except at initialization, where
  // ringbuf_resize() should never be called
  if (buf->tail == buf->head) {
    printf("ringbuf_resize: this should not have been the case!\n");
    return -1;
  }

  // case: tail > head  === addr(buf->data[tail]) > addr(buf->data[head])
  // in this case, head has wrapped around the the buffer and these elements now
  // need to be moved to where they actually belong to. This is most naively
  // done by normalizing the ring buffer such that the tail starts at index 0
  // and head is at the end of the contiguous region.
  ringbuf_normalize(buf);

  return 0;
}

static inline void ringbuf_resize_if_needed(ringbuf_t *buf) {
  if (buf->len < buf->cap - 1) {
    return;
  }
  // https://stackoverflow.com/questions/1100311/what-is-the-ideal-growth-rate-for-a-dynamically-allocated-array
  size_t cap_new = buf->cap * 1.5;
  int err = ringbuf_resize(buf, cap_new);
  if (err) {
    printf("Could not resize buffer on ringbuf_insert_head()\n");
    exit(EXIT_FAILURE);
  }
}

//
// HIGHER-LEVEL OPERATIONS
//

/*
 * Set head element and increment head.
 */
void ringbuf_insert_head(ringbuf_t *buf, void *elem) {
  ringbuf_resize_if_needed(buf);
  ringbuf_set_head(buf, elem);
  ringbuf_inc_head(buf);
}

/*
 * Set tail element and decrement tail.
 */
void ringbuf_insert_tail(ringbuf_t *buf, void *elem) {
  ringbuf_resize_if_needed(buf);
  ringbuf_set_tail(buf, elem);
  ringbuf_dec_tail(buf);
}

/*
 * Get head element and decrement head.
 */
void *ringbuf_pop_head(ringbuf_t *buf) {
  void *elem = ringbuf_get_head(buf);
  ringbuf_dec_head(buf);
  return elem;
}

/*
 * Get tail element and increment tail.
 */
void *ringbuf_pop_tail(ringbuf_t *buf) {
  void *elem = ringbuf_get_tail(buf);
  ringbuf_inc_tail(buf);
  return elem;
}

/*
 * Print content of ringbuffer.
 */
void ringbuf_print(ringbuf_t *buf, void (*fmtfunc)(void *)) {
  printf("[");
  size_t stop = buf->tail > buf->head ? buf->cap : buf->head;
  for (size_t i = buf->tail; i < stop; ++i) {
    fmtfunc(ringbuf_get(buf, i));
  }
  if (stop == buf->cap) {
    for (size_t i = 0; i < buf->head; ++i) {
      fmtfunc(ringbuf_get(buf, i));
    }
  }
  printf("]\n");
}

/*
 * Print state of ringbuffer.
 */
void ringbuf_print_state(ringbuf_t *buf, void (*fmtfunc)(void *)) {
  printf("[head: %zu | tail: %zu | len: %zu | cap: %zu @ elem_sz: %zu]\n",
         buf->head, buf->tail, buf->len, buf->cap, buf->elem_sz);
  printf("[");
  for (size_t i = 0; i < buf->cap; ++i) {
    fmtfunc(ringbuf_get(buf, i));
  }
  // moves cursor one to the left, to discard trailing space
  printf("]\n");
}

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

//
// READING ELEMENTS
//

/*
 * Return pointer to element pointed at by head or tail.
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

  // &buf->data[i]
  void *dest = buf->data + i * buf->elem_sz;
  memcpy(dest, elem, buf->elem_sz);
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
  buf->len++;
}

/*
 * Increment / advance ringbuffer's tail.
 */
void ringbuf_inc_tail(ringbuf_t *buf) {
  ringbuf_inc(buf, &buf->tail);
  buf->len--;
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
  buf->len--;
}

/*
 * Decrement ringbuffer's tail.
 */
void ringbuf_dec_tail(ringbuf_t *buf) {
  ringbuf_dec(buf, &buf->tail);
  buf->len++;
}

//
// MAINTAINANCE
//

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
  // need to be moved to where they actually belong to.
  //
  // Consider the scenario where cap_old = 8, head_old = 2 and tail_old = 4
  //
  // resizing to cap_new = 16, makes the data from 0 to (cap_old - 1) as it
  // was, but the elements at position 0,1,2 should now be moved to position
  // 8,9,10, i.e. in pseudo code:
  // for i in { 0 ... head_old }
  //   buf->data[cap_old + i] = buf->data[i];
  size_t head_old = buf->head;
  void *dest = buf->data + cap_old * buf->elem_sz; // buf->data[cap_old]
  void *src = buf->data;                           // buf->data[0]
  size_t n = (head_old + 1) * buf->elem_sz;
  memmove(dest, src, n);
  // lastly, we update the head to its actual new position
  // head_new = head_old + cap_old
  buf->head = head_old + cap_old;
  printf("head_old + cap_old = %zu + %zu = %zu\n", head_old, cap_old,
         buf->head);

  return 0;
}

static inline void ringbuf_resize_if_needed(ringbuf_t *buf) {
  if (buf->len < buf->cap - 1) {
    return;
  }
  printf("Resize in progress...\n");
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

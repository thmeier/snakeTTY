#include "ringbuf.h"
#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <termios.h>
#include <unistd.h>

void fmtfunc(void *elem) { printf("%2d ", *(int *)elem); }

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

void ringbuf_test1(void) {
  printf("- RINGBUF TEST 1 --------------------\n");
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

void ringbuf_test2(void) {
  printf("- RINGBUF TEST 2 --------------------\n");

  int ttyfd = open("/dev/tty", O_RDWR);
  struct termios old;
  tcgetattr(ttyfd, &old);
  struct termios new = old;
  // enable cbreak and noecho mode
  new.c_lflag &= ~(ECHO | ICANON); // character-at-a-time input
  new.c_lflag |= ISIG;             // keep Ctrl-C and related signals
  new.c_lflag |= IXON;             // keep Ctrl-S / Ctrl-Q flow control
  new.c_cc[VMIN] = 0;
  new.c_cc[VTIME] = 1; // 100 ms read timeout
  // set new terminal state
  tcsetattr(ttyfd, TCSANOW, &new);

  // actual test

  size_t cap_init = 4;
  ringbuf_t *buf = ringbuf_new(sizeof(int), cap_init);

  bool running = true;
  char input_buf;
  while (running) {
    if (read(ttyfd, &input_buf, 1) == 1) {
      switch (input_buf) {
        // TODO: add case to advance tail and head, bring in different states
        // and trigger resize, by insert_head alone, doesnt break!
      case 'q':
        running = false;
        break;
      case 'i': {
        int value = 7;
        ringbuf_insert_head(buf, &value);
        break;
      }
      case 'I': {
        int value = -7;
        ringbuf_insert_tail(buf, &value);
        break;
      }
      case 't': {
        ringbuf_inc_tail(buf);
        break;
      }
      case 'T': {
        ringbuf_dec_tail(buf);
        break;
      }
      case 'h': {
        ringbuf_inc_head(buf);
        break;
      }
      case 'H': {
        ringbuf_dec_head(buf);
        break;
      }
      case 'n': {
        ringbuf_normalize(buf);
        break;
      }

      default:
        break;
      }

      print_ringbuf(buf);
      ringbuf_print(buf, fmtfunc);
    }
  }
}

int main(void) {
  /* ringbuf_test1(); */
  ringbuf_test2();
}

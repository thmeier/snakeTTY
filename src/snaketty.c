#include "ringbuf.h"
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <termios.h>
#include <unistd.h>

/* printf("\033[38;2;{r};{g};{b}m", flush=True) */
#define mvaddch(row, col, ch) printf("\033[%d;%dH%c", (row), (col), (ch));
#define mvaddstr(row, col, str) printf("\033[%d;%dH%s", (row), (col), (str));

void get_terminal_size(int *rows, int *cols) {
  struct winsize w;
  ioctl(STDOUT_FILENO, TIOCGWINSZ, &w);
  *rows = w.ws_row;
  *cols = w.ws_col;
}

// source: https://stackoverflow.com/a/50885322
int get_cursor_pos(int ttyfd, int *row, int *col) {
  struct termios old, raw;
  if (tcgetattr(ttyfd, &old) == -1)
    return -1;

  raw = old;
  raw.c_lflag &= ~(ECHO | ICANON);
  raw.c_cc[VMIN] = 0;
  raw.c_cc[VTIME] = 1; // 100 ms read timeout
  if (tcsetattr(ttyfd, TCSANOW, &raw) == -1)
    return -1;

  int result = -1;
  if (write(ttyfd, "\x1B[6n", 4) == 4) {
    char buf[32];
    size_t len = 0;

    while (len < sizeof(buf) - 1 && read(ttyfd, &buf[len], 1) == 1) {
      if (buf[len++] == 'R')
        break;
    }
    buf[len] = '\0';

    char *esc = strrchr(buf, '\x1B');
    if (esc && sscanf(esc, "\x1B[%d;%dR", row, col) == 2)
      result = 0;
  }
  tcsetattr(ttyfd, TCSANOW, &old); // restore settings
  return result;
}

int setup(int ttyfd, struct termios *old) {
  // read and save old terminal state
  if (tcgetattr(ttyfd, old) == -1)
    return -1;

  struct termios new = *old;
  // enable cbreak and noecho mode
  new.c_lflag &= ~(ECHO | ICANON); // character-at-a-time input
  new.c_lflag |= ISIG;             // keep Ctrl-C and related signals
  new.c_lflag |= IXON;             // keep Ctrl-S / Ctrl-Q flow control
  new.c_cc[VMIN] = 0;
  new.c_cc[VTIME] = 1; // 100 ms read timeout

  // set new terminal state
  if (tcsetattr(ttyfd, TCSANOW, &new) == -1)
    return -1;

  // disable show cursor
  printf("\e[?25l");

  return 0;
}

int cleanup(int ttyfd, struct termios *old) {
  // restore terminal state
  if (tcsetattr(ttyfd, TCSANOW, old) == -1)
    return -1;
  // enable show cursor
  printf("\e[?25h");

  return 0;
}

int main(void) {

  //
  // terminal setup
  //

  // open file descriptor to terminal
  int ttyfd = open("/dev/tty", O_RDWR);
  if (ttyfd < 0) {
    printf("Cannot open /dev/tty: errno = %d, %s\r\n", errno, strerror(errno));
    exit(EXIT_FAILURE);
  }

  // perform curses-like setup of terminal (instead of stdscr)
  struct termios old;
  if (setup(ttyfd, &old)) {
    printf("Setup failed!\n");
    exit(EXIT_FAILURE);
  }

  // get width and height of terminal
  int rows, cols;
  get_terminal_size(&rows, &cols);
  /* printf("terminal has size (%2d, %2d)\n", rows, cols); */

  // get current row and column of cursor
  int curs_row, curs_col;
  if (get_cursor_pos(ttyfd, &curs_row, &curs_col)) {
    printf("Could not get cursor position");
    exit(EXIT_FAILURE);
  }

  //
  // snake setup
  //

  char *BLOCK, *EMPTY;
  size_t horizontal_correction = 2;
  switch (horizontal_correction) {
  case 2:
    BLOCK = "[]"; // "()";
    EMPTY = "  ";
    break;
  case 1:
    BLOCK = "\u2588";
    EMPTY = " ";
    break;
  default:
    exit(EXIT_FAILURE);
    break;
  }

  typedef struct position {
    int row, col;
  } pos_t;

  //
  // ring buffer
  //

  // capacity of buffer
  size_t snake_segments_capacity = 4;
  /* pos_t *snake_segments = */
  /*     (pos_t *)malloc(snake_segments_capacity * sizeof(pos_t)); */
  ringbuf_t *snake_segments =
      ringbuf_new(sizeof(pos_t), snake_segments_capacity);

  // ring buffer pointer
  /* size_t snake_head = 0; */
  /* size_t snake_tail = 0; */

  // store initial position and length of snake
  /* snake_segments[snake_head++] = */
  /*   (pos_t){.row = curs_row, .col = curs_col}; */
  /* size_t snake_len = 1; */
  ringbuf_insert_head(snake_segments,
                      &(pos_t){.row = curs_row, .col = curs_col});

  // draw initial snake segment and help text
  const char *help_text = "Use HJKL to move the snake --> ";
  curs_col += strlen(help_text);
  printf("%s%s\n", help_text, BLOCK);
  fflush(stdout);

  //
  // snake game loop
  //

  bool first_key_pressed = false;
  bool running = true;
  char input_buf;
  int dir_row, dir_col = 0;

  while (running) {

    bool grow_snake = false;

    //
    // input handling
    //

    if (read(ttyfd, &input_buf, 1) == 1) {
      first_key_pressed = true;
      switch (input_buf) {
      case 'q':
        running = false;
        break;
      case 'h':
        dir_col = -1 * horizontal_correction;
        dir_row = 0;
        /* BLOCK = BLOCK_HALF; */
        break;
      case 'j':
        dir_col = 0;
        dir_row = 1;
        /* BLOCK = BLOCK_FULL; */
        break;
      case 'k':
        dir_col = 0;
        dir_row = -1;
        /* BLOCK = BLOCK_FULL; */
        break;
      case 'l':
        dir_col = 1 * horizontal_correction;
        dir_row = 0;
        /* BLOCK = BLOCK_HALF; */
        break;
      case ' ':
        grow_snake = true;
        /* snake_len++; */
        /* snake_head++; */
        break;

      case 'r': {

        size_t num_pixels = rows * cols;
        snake_segments_capacity *= 2;
        snake_segments_capacity = snake_segments_capacity > num_pixels
                                      ? num_pixels
                                      : snake_segments_capacity;
        /* snake_segments = (pos_t *)realloc( */
        /*     snake_segments, snake_segments_capacity * sizeof(pos_t)); */
        int err = ringbuf_resize(snake_segments, snake_segments_capacity);
        if (err) {
          printf("Reallocation of ringbuffer failed!\n");
          exit(EXIT_FAILURE);
        }
        break;
      }
      default:
        break;
      }
    }

    //
    // game computation
    //

    // next step
    curs_row += +dir_row;
    curs_col += +dir_col;
    // manage boundary (loop around)
    curs_row = curs_row < 0 ? rows : (curs_row > rows ? 0 : curs_row);
    curs_col = curs_col < 0 ? cols : (curs_col > cols ? 0 : curs_col);

    // bookkeeping check for new position
    /* snake_len += grow_snake; */
    /* if (snake_len >= snake_segments_capacity) { */
    /*   printf("Implement realloc of ring buffer!"); */
    /*   exit(EXIT_FAILURE); */
    /* } */

    //
    // handling: snake head
    //

    // store next step and advance tail
    /* snake_segments[snake_head++] = */
    /* (pos_t){.row = curs_row, .col = curs_col}; */
    /* // loop head around in ring buffer */
    /* snake_head %= snake_segments_capacity; */
    ringbuf_insert_head(snake_segments,
                        &(pos_t){.row = curs_row, .col = curs_col});

    // draw new head segment
    mvaddstr(curs_row, curs_col, BLOCK);

    //
    // handling: snake tail
    //

    // potentially undraw old tail segment
    if (!grow_snake) {
      // undraw last tail segment only if game started / user has pressed a key
      if (first_key_pressed) {
        /* int tail_row = snake_segments[snake_tail].row; */
        /* int tail_col = snake_segments[snake_tail].col; */
        pos_t *tail_pos = (pos_t *)ringbuf_get_tail(snake_segments);
        (void)EMPTY;
        printf("tail (row, col) = (%d, %d)\n", tail_pos->row, tail_pos->col);
        mvaddstr(tail_pos->row, tail_pos->col, "@");
      }
      // advance tail (while looping around)
      /* snake_tail = (snake_tail + 1) % snake_segments_capacity; */
      ringbuf_inc_tail(snake_segments);
    }

    // flush and wait
    fflush(stdout);
    usleep(100);
  }

  // restore cursor etc.
  if (cleanup(ttyfd, &old)) {
    printf("Error on cleanup\n");
    exit(EXIT_FAILURE);
  }

  return 0;
}

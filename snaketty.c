#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <sys/ioctl.h>
#include <termios.h>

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

  int ttyfd = open("/dev/tty", O_RDWR);
  if (ttyfd < 0) {
    printf("Cannot open /dev/tty: errno = %d, %s\r\n", errno, strerror(errno));
    exit(EXIT_FAILURE);
  }

  struct termios old;
  if (setup(ttyfd, &old)) {
    printf("Setup failed!\n");
    exit(EXIT_FAILURE);
  }

  int rows, cols;
  get_terminal_size(&rows, &cols);
  printf("terminal has size (%2d, %2d)\n", rows, cols);

  int curs_row, curs_col;
  if (get_cursor_pos(ttyfd, &curs_row, &curs_col)) {
    printf("Could not get cursor position");
    exit(EXIT_FAILURE);
  }

  // snake
  /* printf("cpos (%2d,%2d)\n", curs_col, curs_row); */
  /* printf("\033[38;2;{r};{g};{b}m\033[{x};{y}H{c}", flush=True) */
  /* printf("\033[%d;%dH", cpos.x, cpos.y); */

  curs_col += 16; // account for length of PS1

  printf("Use HJKL to move the snake!\n");
  /* mvaddstr(curs_row - 1, 0, "--> Use HJKL to move the snake! <--\r"); */

  bool running = true;

  char input_buf;

  int dir_row, dir_col = 0;
  char *BLOCK = "()"; // "[]";
  char *EMPTY = "  ";

  typedef struct position {
    int row, col;
  } pos_t;

  //
  // ring buffer
  //

  // capacity of buffer
  size_t snake_segments_capacity = 8;
  pos_t *snake_segments =
      (pos_t *)malloc(snake_segments_capacity * sizeof(pos_t));

  // ring buffer pointer
  pos_t *snake_head = snake_segments;
  pos_t *snake_tail = snake_segments;
  size_t snake_head_tail_diff = 0;

  // length of player snake
  size_t snake_len = 1;

  //
  // game loop
  //

  while (running) {

    //
    // input handling
    //

    if (read(ttyfd, &input_buf, 1) == 1) {
      switch (input_buf) {
      case 'q':
        running = false;
        break;
      case 'h':
        dir_col = -2;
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
        dir_col = 2;
        dir_row = 0;
        /* BLOCK = BLOCK_HALF; */
        break;
      case ' ':
        snake_len++;
        break;
      case 'r':
        /* snake_segments_capacity *= 2; */
        snake_segments_capacity = 64;
        // cap at number of pixels
        size_t num_pixels = rows * cols;
        snake_segments_capacity = snake_segments_capacity > num_pixels
                                      ? num_pixels
                                      : snake_segments_capacity;

        snake_segments = (pos_t *)realloc(
            snake_segments, snake_segments_capacity * sizeof(pos_t));

        if (!snake_segments) {
          printf("Reallocation of ringbuffer failed!\n");
          exit(EXIT_FAILURE);
        }
        break;
      default:
        break;
      }
    }

    //
    // game computation
    //

    // next steps
    curs_row = curs_row + dir_row;
    curs_col = curs_col + dir_col;

    // manage boundary (loop around)
    curs_row = curs_row < 0 ? rows : (curs_row > rows ? 0 : curs_row);
    curs_col = curs_col < 0 ? cols : (curs_col > cols ? 0 : curs_col);

    // store next step
    if (snake_len > snake_segments_capacity) {
      printf("Implement realloc of ring buffer!");
      exit(EXIT_FAILURE);
    }

    *snake_head++ = (pos_t){.row = curs_row, .col = curs_col};
    snake_head_tail_diff++;

    if (snake_len < snake_head_tail_diff) {
      // undraw last snake segment
      mvaddstr(snake_tail->row, snake_tail->col, EMPTY);
      fflush(stdout);
      snake_tail++;
      snake_head_tail_diff--;
    }

    //
    // draw snake
    //

    mvaddstr(curs_row, curs_col, BLOCK);
    fflush(stdout);
    usleep(100);
  }

  if (cleanup(ttyfd, &old)) {
    printf("Error on cleanup\n");
    exit(EXIT_FAILURE);
  }

  return 0;
}

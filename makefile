CC = cc # clang
CFLAGS = -Wall -Wextra -Iinclude
TARGET = bin/snaketty

SOURCES = ./src/snaketty.c ./src/ringbuf.c
# HEADERS = include/ringbuf.h
TESTS = ./tests/test_ringbuf.c

$(TARGET): $(SOURCES) #$(HEADERS)
	$(CC) $(CFLAGS) -o $@ $^

test: src/ringbuf.c $(TESTS)
	$(CC) $(CFLAGS) -o bin/test_ringbuf $^

run: $(TARGET)
	./$(TARGET)

compile_commands:
	bear -- make

.PHONY: clean
clean:
	rm $(TARGET)

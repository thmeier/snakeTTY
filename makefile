CC = cc
CFLAGS = -Wall -Wextra
TARGET = bin/snaketty

SOURCES = src/snaketty.c src/ringbuf.c
HEADERS = include/ringbuf.h

$(TARGET): $(SOURCES) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $^

run: $(TARGET)
	./$(TARGET)

.PHONY: clean
clean:
	rm $(TARGET)

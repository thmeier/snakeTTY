CC = cc
CFLAGS = -Wall -Wextra
TARGET = snaketty
SOURCES = snaketty.c

$(TARGET): $(SOURCES)
	$(CC) $(CFLAGS) -o $@ $^

run: $(TARGET)
	./$(TARGET)

.PHONY: clean
clean:
	rm $(TARGET)

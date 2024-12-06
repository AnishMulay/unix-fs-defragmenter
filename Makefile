CC = gcc
CFLAGS = -std=c11 -O0 -g -Wall

TARGET = defrag

SRCS = defrag.c disk_image.c
HEADERS = disk_image.h
OBJS = $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET) images_frag/disk_frag_3

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean run
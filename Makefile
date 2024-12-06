# Compiler and flags
CC = gcc
CFLAGS = -std=c11 -O0 -g -Wall

# Target executable
TARGET = defrag

# Source and header files
SRCS = defrag.c disk_image.c
HEADERS = disk_image.h
OBJS = $(SRCS:.c=.o)

# Default target
all: $(TARGET)

# Linking the object files to create the executable
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

# Compiling .c files into .o files, with dependencies on headers
%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

# Run the program with a sample input
run: $(TARGET)
	./$(TARGET) images_frag/disk_frag_2

# Clean up
clean:
	rm -f $(OBJS) $(TARGET)

# Phony targets
.PHONY: all clean run
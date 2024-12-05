# Compiler settings
CC = gcc
CFLAGS = -std=c11 -O0 -g

# Directories
INPUT_DIR = images_frag
OUTPUT_DIR = output_defrag

# Source file
SRCS = defrag.c
TARGET = defrag

# Test images
INPUT_IMAGES = $(wildcard $(INPUT_DIR)/disk_frag_*)
OUTPUT_IMAGES = $(patsubst $(INPUT_DIR)/disk_frag_%, $(OUTPUT_DIR)/disk_defrag_%, $(INPUT_IMAGES))

# Main build target
$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $(SRCS)

# Create output directory
$(OUTPUT_DIR):
	mkdir -p $(OUTPUT_DIR)

# Test target to process all images
test: $(TARGET) $(OUTPUT_DIR) $(OUTPUT_IMAGES)

# Rule to process each image
$(OUTPUT_DIR)/disk_defrag_%: $(INPUT_DIR)/disk_frag_%
	./$(TARGET) $<
	mv disk_defrag $@

# Clean target
clean:
	rm -f $(TARGET)
	rm -f disk_defrag
	rm -rf $(OUTPUT_DIR)

.PHONY: test clean
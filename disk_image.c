#include "disk_image.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void read_boot_block(FILE *input_fp, FILE *output_fp, unsigned char *boot_block, size_t block_size) {
    fseek(input_fp, 0, SEEK_SET);
    fread(boot_block, block_size, 1, input_fp);
    fseek(output_fp, 0, SEEK_SET);
    fwrite(boot_block, block_size, 1, output_fp);
}

void copy_superblock(FILE *input_fp, FILE *output_fp) {
    unsigned char super_block_buffer[SUPERBLOCK_SIZE];
    fseek(input_fp, BOOT_BLOCK_SIZE, SEEK_SET);
    fread(super_block_buffer, SUPERBLOCK_SIZE, 1, input_fp);
    fseek(output_fp, BOOT_BLOCK_SIZE, SEEK_SET);
    fwrite(super_block_buffer, SUPERBLOCK_SIZE, 1, output_fp);
}

struct inode *read_inodes(FILE *input_fp, struct superblock *sb, int *num_inodes) {
    *num_inodes = (sb->data_offset - sb->inode_offset) * (sb->blocksize / sizeof(struct inode));
    struct inode *inodes = malloc(*num_inodes * sizeof(struct inode));
    fseek(input_fp, 1024 + (sb->blocksize * sb->inode_offset), SEEK_SET);
    fread(inodes, sizeof(struct inode), *num_inodes, input_fp);
    return inodes;
}

void copy_blocks(FILE *input_fp, FILE *output_fp, int *block_pointer, struct superblock *sb, int *next_free_block) {
    unsigned char *data_block = malloc(sb->blocksize);

    fseek(input_fp, (BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE) + (sb->data_offset * sb->blocksize) + ((*block_pointer) * sb->blocksize), SEEK_SET);
    fread(data_block, sb->blocksize, 1, input_fp);

    fseek(output_fp, (BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE) + (sb->data_offset * sb->blocksize) + ((*next_free_block) * sb->blocksize), SEEK_SET);
    fwrite(data_block, sb->blocksize, 1, output_fp);

    *block_pointer = *next_free_block;
    (*next_free_block)++;

    free(data_block);
}

void handle_single_indirect_pointer(FILE *input_fp, FILE *output_fp, int *block_pointer, struct superblock *sb, int *next_free_block) {
    unsigned char *indirect_block = malloc(sb->blocksize);

    fseek(input_fp, (BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE) + (sb->data_offset * sb->blocksize) + ((*block_pointer) * sb->blocksize), SEEK_SET);
    fread(indirect_block, sb->blocksize, 1, input_fp);

    int *pointers = (int *)indirect_block;
    int num_pointers = sb->blocksize / sizeof(int);

    int parent_block = *next_free_block;
    (*next_free_block)++;

    for (int i = 0; i < num_pointers; i++) {
        if (pointers[i] != -1) {
            copy_blocks(input_fp, output_fp, &pointers[i], sb, next_free_block);
        }
    }

    fseek(output_fp, (BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE) + (sb->data_offset * sb->blocksize) + (parent_block * sb->blocksize), SEEK_SET);
    fwrite(indirect_block, sb->blocksize, 1, output_fp);

    *block_pointer = parent_block;
    free(indirect_block);
}

void handle_double_indirect_pointer(FILE *input_fp, FILE *output_fp, int *block_pointer, struct superblock *sb, int *next_free_block) {
    unsigned char *indirect_block = malloc(sb->blocksize);

    fseek(input_fp, (BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE) + (sb->data_offset * sb->blocksize) + ((*block_pointer) * sb->blocksize), SEEK_SET);
    fread(indirect_block, sb->blocksize, 1, input_fp);

    int *pointers = (int *)indirect_block;
    int num_pointers = sb->blocksize / sizeof(int);

    int parent_block = *next_free_block;
    (*next_free_block)++;

    for (int i = 0; i < num_pointers; i++) {
        if (pointers[i] != -1) {
            handle_single_indirect_pointer(input_fp, output_fp, &pointers[i], sb, next_free_block);
        }
    }

    fseek(output_fp, (BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE) + (sb->data_offset * sb->blocksize) + (parent_block * sb->blocksize), SEEK_SET);
    fwrite(indirect_block, sb->blocksize, 1, output_fp);

    *block_pointer = parent_block;
    free(indirect_block);
}

void handle_triple_indirect_pointer(FILE *input_fp, FILE *output_fp, int *block_pointer, struct superblock *sb, int *next_free_block) {
    unsigned char *indirect_block = malloc(sb->blocksize);

    fseek(input_fp, (BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE) + (sb->data_offset * sb->blocksize) + ((*block_pointer) * sb->blocksize), SEEK_SET);
    fread(indirect_block, sb->blocksize, 1, input_fp);

    int *pointers = (int *)indirect_block;
    int num_pointers = sb->blocksize / sizeof(int);

    int parent_block = *next_free_block;
    (*next_free_block)++;

    for (int i = 0; i < num_pointers; i++) {
        if (pointers[i] != -1) {
            handle_double_indirect_pointer(input_fp, output_fp, &pointers[i], sb, next_free_block);
        }
    }

    fseek(output_fp, (BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE) + (sb->data_offset * sb->blocksize) + (parent_block * sb->blocksize), SEEK_SET);
    fwrite(indirect_block, sb->blocksize, 1, output_fp);

    *block_pointer = parent_block;
    free(indirect_block);
}

void copy_swap_space(FILE *input_fp, FILE *output_fp, struct superblock *sb, long file_size) {
    int swap_space_size = file_size - sb->blocksize * sb->swap_offset;
    unsigned char *swap_space = malloc(swap_space_size);

    fseek(input_fp, BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE + sb->swap_offset * sb->blocksize, SEEK_SET);
    fread(swap_space, swap_space_size, 1, input_fp);
    fseek(output_fp, BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE + sb->swap_offset * sb->blocksize, SEEK_SET);
    fwrite(swap_space, swap_space_size, 1, output_fp);

    free(swap_space);
}

void defragment(FILE *input_fp, FILE *output_fp) {

    fseek(input_fp, 0, SEEK_END);
    long size = ftell(input_fp);
    fseek(input_fp, 0, SEEK_SET);

    unsigned char *old;
    old = malloc(size);
    size_t bytes =  fread(old,size,1,input_fp);
    printf("File size is: %ld\n", size);

    unsigned char boot_block[BOOT_BLOCK_SIZE];
    read_boot_block(input_fp, output_fp, boot_block, BOOT_BLOCK_SIZE);

    struct superblock *sb;
    sb = (struct superblock*) &(old[512]);

    copy_superblock(input_fp, output_fp);

    int num_inodes;
    struct inode *inodes = read_inodes(input_fp, sb, &num_inodes);

    unsigned char *data_block = malloc(sb->blocksize);

    int next_free_block = 0;
    for (int i = 0; i < num_inodes; i++) {
        if (inodes[i].nlink == 0) {
            continue;
        }

        for (int j = 0; j < N_DBLOCKS; j++) {
            if (inodes[i].dblocks[j] != -1) {
                fseek(input_fp, (BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE) + (sb->data_offset * sb->blocksize) + (inodes[i].dblocks[j] * sb->blocksize), SEEK_SET);
                fread(data_block, sb->blocksize, 1, input_fp);
                fseek(output_fp, (BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE) + (sb->data_offset * sb->blocksize)+ (next_free_block * sb->blocksize), SEEK_SET);
                fwrite(data_block, sb->blocksize, 1, output_fp);
                inodes[i].dblocks[j] = next_free_block++;
            }
        }

        for (int j = 0; j < N_IBLOCKS; j++) {
            if (inodes[i].iblocks[j] != -1) {
                int curr_free_block = next_free_block;
                handle_single_indirect_pointer(input_fp, output_fp, &inodes[i].iblocks[j], sb, &next_free_block);
                inodes[i].iblocks[j] = curr_free_block;
            }
        }

        if(inodes[i].i2block != -1)
        {
            int curr_free_block = next_free_block;
            handle_double_indirect_pointer(input_fp, output_fp, &inodes[i].i2block, sb, &next_free_block);
            inodes[i].i2block = curr_free_block;
        }
            
        if(inodes[i].i3block != -1)
        {
            int curr_free_block = next_free_block;
            handle_triple_indirect_pointer(input_fp, output_fp, &inodes[i].i3block, sb, &next_free_block);
            inodes[i].i3block = curr_free_block;
        }
            
        int data_blocks_used = (inodes[i].size + sb->blocksize - 1) / sb->blocksize;
        inodes[i].size = data_blocks_used * sb->blocksize;
    }

    fseek(output_fp, (BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE) + (sb->inode_offset * sb->blocksize), SEEK_SET);
    fwrite(inodes, sizeof(struct inode), num_inodes, output_fp);

    copy_swap_space(input_fp, output_fp, sb, size);

    // int swap_space = (size - (sb->blocksize * sb->swap_offset));
    // unsigned char *ss_pointer = malloc(swap_space*sizeof(bytes));

    // fseek(input_fp, (BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE) + (sb->swap_offset * sb->blocksize), SEEK_SET);
    // fread(ss_pointer, swap_space, 1, input_fp);
    // fseek(output_fp, (BOOT_BLOCK_SIZE + SUPERBLOCK_SIZE) + (sb->swap_offset * sb->blocksize), SEEK_SET);
    // fwrite(inodes, sizeof(struct inode), num_inodes, output_fp);

    for (int i = next_free_block; i < (sb->blocksize * sb->data_offset); i++) {
        memset(data_block, 0, sb->blocksize);
        *((int *)data_block) = (i == ((sb->blocksize * sb->data_offset) - 1)) ? -1 : i + 1;
        fseek(output_fp, BOOT_BLOCK_SIZE + sb->data_offset * sb->blocksize + i * sb->blocksize, SEEK_SET);
        fwrite(data_block, sb->blocksize, 1, output_fp);
    }

    free(inodes);
    free(data_block);
}
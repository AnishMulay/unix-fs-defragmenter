#ifndef DISK_H
#define DISK_H

#include<stdio.h>

#define BOOT_BLOCK_SIZE 512
#define SUPERBLOCK_SIZE 512
#define N_DBLOCKS 10
#define N_IBLOCKS 4
#define UNUSED -1

struct superblock {
    int blocksize;
    int inode_offset;
    int data_offset;
    int swap_offset;
    int free_inode;
    int free_block;
};

struct inode {
    int next_inode;
    int protect;
    int nlink;
    int size;
    int uid;
    int gid;
    int ctime;
    int mtime;
    int atime;
    int dblocks[N_DBLOCKS];
    int iblocks[N_IBLOCKS];
    int i2block;
    int i3block;
};

void read_boot_block(FILE *input_fp, FILE *output_fp, unsigned char *boot_block, size_t block_size);
void copy_superblock(FILE *input_fp, FILE *output_fp);
struct inode *read_inodes(FILE *input_fp, struct superblock *sb, int *num_inodes);
void copy_blocks(FILE *input_fp, FILE *output_fp, int *block_pointer, struct superblock *sb, int *next_free_block);
void handle_single_indirect_pointer(FILE *input_fp, FILE *output_fp, int *block_pointer, struct superblock *sb, int *next_free_block);
void handle_double_indirect_pointer(FILE *input_fp, FILE *output_fp, int *block_pointer, struct superblock *sb, int *next_free_block);
void handle_triple_indirect_pointer(FILE *input_fp, FILE *output_fp, int *block_pointer, struct superblock *sb, int *next_free_block);
void copy_swap_space(FILE *input_fp, FILE *output_fp, struct superblock *sb, long file_size);
void defragment(FILE *input_fp, FILE *output_fp);

#endif
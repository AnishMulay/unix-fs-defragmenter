#ifndef DISK_IMAGE_H
#define DISK_IMAGE_H

#define N_DBLOCKS 10
#define N_IBLOCKS 4
#define BOOT_BLOCK_SIZE 512
#define SUPER_BLOCK_SIZE 512

struct superblock
{
    int blocksize;
    int inode_offset;
    int data_offset;
    int swap_offset;
    int free_inode;
    int free_block;
};

struct inode
{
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

void read_disk_image(FILE *fp, unsigned char *buffer);
void write_disk_image(FILE *fp, unsigned char *buffer);
void defragment(unsigned char *old_buffer, unsigned char *new_buffer, long size);
int read_int_from_offset(unsigned char *buffer, int offset);
void write_int_to_offset(unsigned char *buffer, int offset, int value);
void read_superblock(unsigned char *buf, struct superblock *sb);
void write_superblock(unsigned char *buf, struct superblock *sb);
void copy_block(unsigned char *old_buf, unsigned char *new_buf, int old_block, int new_block, struct superblock *sb);

#endif
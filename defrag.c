#include <stdio.h>
#include <stdlib.h>
#include "disk_image.h"

int read_int_from_offset(unsigned char *buf, int offset) {
    if (offset < 0 || offset + 3 >= sizeof(buf)) {
        return -1;
    }

    return (buf[offset + 3] << 24) + (buf[offset + 2] << 16) + (buf[offset + 1] << 8) + buf[offset];
}


void write_int_to_offset(unsigned char *buf, int offset, int value) {
    if (offset < 0 || offset + 3 >= sizeof(buf)) {
        return;
    }

    buf[offset] = value & 0xFF;
    buf[offset + 1] = (value >> 8) & 0xFF;
    buf[offset + 2] = (value >> 16) & 0xFF;
    buf[offset + 3] = (value >> 24) & 0xFF;
}

void read_superblock(unsigned char *buf, struct superblock *sb) {
    int offset = BOOT_BLOCK_SIZE;
    sb->blocksize = read_int_from_offset(buf, offset);
    sb->inode_offset = read_int_from_offset(buf, offset + 4);
    sb->data_offset = read_int_from_offset(buf, offset + 8);
    sb->swap_offset = read_int_from_offset(buf, offset + 12);
    sb->free_inode = read_int_from_offset(buf, offset + 16);
    sb->free_block = read_int_from_offset(buf, offset + 20);
}

void write_superblock(unsigned char *buf, struct superblock *sb) {
    int offset = BOOT_BLOCK_SIZE;
    write_int_to_offset(buf, offset, sb->blocksize);
    write_int_to_offset(buf, offset + 4, sb->inode_offset);
    write_int_to_offset(buf, offset + 8, sb->data_offset);
    write_int_to_offset(buf, offset + 12, sb->swap_offset);
    write_int_to_offset(buf, offset + 16, sb->free_inode);
    write_int_to_offset(buf, offset + 20, sb->free_block);
}

void copy_block(unsigned char *old_buf, unsigned char *new_buf, int old_block, int new_block, struct superblock *sb) {
    int block_offset_old = sb->data_offset * sb->blocksize + old_block * sb->blocksize;
    int block_offset_new = sb->data_offset * sb->blocksize + new_block * sb->blocksize;

    if (block_offset_old < 0 || block_offset_old >= sb->blocksize * sb->data_offset + sb->blocksize) {
        return;
    }

    if (block_offset_new < 0 || block_offset_new >= sb->blocksize * sb->data_offset + sb->blocksize) {
        return;
    }

    if (old_buf == NULL || new_buf == NULL) {
        return;
    }

    memcpy(new_buf + block_offset_new, old_buf + block_offset_old, sb->blocksize);
}

void handle_doubly_indirect(unsigned char *old_buf, unsigned char *new_buf, int *i2block, int *next_free_block, struct superblock *sb) {
    if (*i2block == -1) {
        return;
    }

    int indirect_block_offset = sb->data_offset * sb->blocksize + (*i2block) * sb->blocksize;
    int new_i2block = (*next_free_block)++;
    int new_indirect_block_offset = sb->data_offset * sb->blocksize + new_i2block * sb->blocksize;

    for (int i = 0; i < sb->blocksize / sizeof(int); i++) {
        int old_block = read_int_from_offset(old_buf, indirect_block_offset + i * sizeof(int));

        if (old_block == -1) {
            break;
        }

        copy_block(old_buf, new_buf, old_block, *next_free_block, sb);
        write_int_to_offset(new_buf, new_indirect_block_offset + i * sizeof(int), *next_free_block);
        (*next_free_block)++;
    }

    *i2block = new_i2block;
}

void handle_triply_indirect(unsigned char *old_buf, unsigned char *new_buf, int *i3block, int *next_free_block, struct superblock *sb) {
    if (*i3block == -1) {
        return;
    }

    int triply_indirect_block_offset = sb->data_offset * sb->blocksize + (*i3block) * sb->blocksize;
    int new_i3block = (*next_free_block)++;
    int new_triply_indirect_block_offset = sb->data_offset * sb->blocksize + new_i3block * sb->blocksize;

    for (int i = 0; i < sb->blocksize / sizeof(int); i++) {
        int doubly_indirect_block = read_int_from_offset(old_buf, triply_indirect_block_offset + i * sizeof(int));

        if (doubly_indirect_block == -1) {
            break;
        }

        handle_doubly_indirect(old_buf, new_buf, &doubly_indirect_block, next_free_block, sb);
        write_int_to_offset(new_buf, new_triply_indirect_block_offset + i * sizeof(int), doubly_indirect_block);
    }

    *i3block = new_i3block;
}

void defragment(unsigned char *old_buf, unsigned char *new_buf, long size) {
    struct superblock sb;
    read_superblock(old_buf, &sb);

    memcpy(new_buf, old_buf, BOOT_BLOCK_SIZE + SUPER_BLOCK_SIZE);

    int next_free_block = 0;

    for (int i = 0; i < (sb.data_offset - sb.inode_offset) * sb.blocksize / sizeof(struct inode); i++) {
        struct inode inode;
        int offset = (BOOT_BLOCK_SIZE + SUPER_BLOCK_SIZE) + (i * sizeof(struct inode));

        inode.next_inode = read_int_from_offset(old_buf, offset);
        inode.protect = read_int_from_offset(old_buf, offset + 4);
        inode.nlink = read_int_from_offset(old_buf, offset + 8);
        inode.size = read_int_from_offset(old_buf, offset + 12);

        for (int j = 0; j < N_DBLOCKS; j++) {
            inode.dblocks[j] = read_int_from_offset(old_buf, offset + 36 + j * 4);
        }
        for (int j = 0; j < N_IBLOCKS; j++) {
            inode.iblocks[j] = read_int_from_offset(old_buf, offset + 76 + j * 4);
        }
        inode.i2block = read_int_from_offset(old_buf, offset + 92);
        inode.i3block = read_int_from_offset(old_buf, offset + 96);

        if (inode.nlink > 0) {
            for (int j = 0; j < N_DBLOCKS && inode.dblocks[j] != -1; j++) {
                copy_block(old_buf, new_buf, inode.dblocks[j], next_free_block, &sb);
                inode.dblocks[j] = next_free_block++;
            }

            handle_doubly_indirect(old_buf, new_buf, &inode.i2block, &next_free_block, &sb);
            handle_triply_indirect(old_buf, new_buf, &inode.i3block, &next_free_block, &sb);

            int offset = (BOOT_BLOCK_SIZE + SUPER_BLOCK_SIZE) + (i * sizeof(struct inode));

            write_int_to_offset(new_buf, offset, inode.next_inode);
            write_int_to_offset(new_buf, offset + 4, inode.protect);
            write_int_to_offset(new_buf, offset + 8, inode.nlink);
            write_int_to_offset(new_buf, offset + 12, inode.size);

            for (int k = 0; k < N_DBLOCKS; k++) {
                write_int_to_offset(new_buf, offset + 36 + k * 4, inode.dblocks[k]);
            }

            for (int k = 0; k < N_IBLOCKS; k++) {
                write_int_to_offset(new_buf, offset + 76 + k * 4, inode.iblocks[k]);
            }
        }
    }

    sb.free_block = next_free_block;
    write_superblock(new_buf, &sb);
}

int main(int argc, char *argv[])
{
    if (argc != 2)
    {
        fprintf(stderr, "Usage: %s <disk_image>\n", argv[0]);
        return 1;
    }

    FILE *in = fopen(argv[1], "rb");
    if (!in)
    {
        perror("Failed to open input file");
        return 1;
    }

    fseek(in, 0, SEEK_END);
    long size = ftell(in);
    fseek(in, 0, SEEK_SET);

    unsigned char *old_buf = malloc(size);
    unsigned char *new_buf = malloc(size);
    if (!old_buf || !new_buf)
    {
        perror("Failed to allocate memory");
        fclose(in);
        return 1;
    }

    if (fread(old_buf, size, 1, in) != 1)
    {
        perror("Failed to read input file");
        free(old_buf);
        free(new_buf);
        fclose(in);
        return 1;
    }
    fclose(in);

    defragment(old_buf, new_buf, size);

    FILE *out = fopen("disk_defrag", "wb");
    if (!out)
    {
        perror("Failed to create output file");
        free(old_buf);
        free(new_buf);
        return 1;
    }

    if (fwrite(new_buf, size, 1, out) != 1)
    {
        perror("Failed to write output file");
        free(old_buf);
        free(new_buf);
        fclose(out);
        return 1;
    }

    free(old_buf);
    free(new_buf);
    fclose(out);

    return 0;
}
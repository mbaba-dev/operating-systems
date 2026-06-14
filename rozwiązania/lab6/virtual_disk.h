#ifndef VIRTUAL_DISK_H
#define VIRTUAL_DISK_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned long  uint32_t;
typedef unsigned short uint16_t;
typedef unsigned char  uint8_t;

#define MAGIC_NUMBER 0xD1CCC0CCUL

#define BLOCK_SIZE 1024
#define MAX_NAME_LEN 64
#define MAX_FILES 128

#define FAT_EOF 0xFFFFFFFFUL
#define FAT_FREE 0x00000000UL

typedef struct {
    uint32_t magic;
    uint32_t disk_size;
    uint32_t total_blocks;
    uint32_t block_size;
    uint32_t fat_offset;
    uint32_t fat_size;
    uint32_t dir_offset;
    uint32_t dir_size;
    uint32_t data_offset;
    uint32_t free_blocks;
} Superblock;

typedef struct {
    char name[MAX_NAME_LEN];
    uint32_t size;
    uint32_t first_block;
    uint16_t flags;
    uint16_t padding;
} DirEntry;

#endif

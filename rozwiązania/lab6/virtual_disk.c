#include "virtual_disk.h"

int find_free_block(uint32_t *fat, uint32_t total_blocks) {
    uint32_t i;
    for (i = 0; i < total_blocks; i++) {
        if (fat[i] == FAT_FREE) {
            return (int)i;
        }
    }
    return -1;
}

int find_file_index(DirEntry *dir, uint32_t max_files, const char *name) {
    uint32_t i;
    for (i = 0; i < max_files; i++) {
        if (dir[i].flags == 0x01) {
            if (strcmp(dir[i].name, name) == 0) {
                return (int)i;
            }
        }
    }
    return -1;
}

int find_free_dir_slot(DirEntry *dir, uint32_t max_files) {
    uint32_t i;
    for (i = 0; i < max_files; i++) {
        if (dir[i].flags == 0x00) {
            return (int)i;
        }
    }
    return -1;
}

FILE* open_disk_and_read_sb(const char* disk_name, const char* mode, Superblock *sb) {
    FILE *fp;
    fp = fopen(disk_name, mode);
    if (fp == NULL) {
        printf("Nie mozna otworzyc dysku\n");
        return NULL;
    }

    if (fread(sb, sizeof(Superblock), 1, fp) != 1) {
        printf("BLAD: Nie udalo sie odczytac Superbloku.\n");
        fclose(fp);
        return NULL;
    }

    if (sb->magic != MAGIC_NUMBER) {
        printf("BLAD: Nieprawidlowy format dysku (zla sygnatura)!\n");
        fclose(fp);
        return NULL;
    }

    return fp;
}

void save_meta_data(FILE *fp, Superblock *sb, uint32_t *fat, DirEntry *dir) {
    fseek(fp, 0L, SEEK_SET);
    fwrite(sb, sizeof(Superblock), 1, fp);
    fseek(fp, (long)sb->fat_offset, SEEK_SET);
    fwrite(fat, 1, (size_t)sb->fat_size, fp);
    fseek(fp, (long)sb->dir_offset, SEEK_SET);
    fwrite(dir, 1, (size_t)sb->dir_size, fp);
}

void cmd_create(const char* disk_name, int size_mb) {
    FILE *fp;
    Superblock sb;
    uint32_t total_size, sb_size, dir_size, fixed_meta, available_space, entry_size, fat_size, i;
    uint32_t *fat_buf;
    DirEntry *dir_buf;
    uint8_t *zero_block;

    if (size_mb < 1 || size_mb > 2047) {
        printf("BLAD: Rozmiar musi byc w granicach 1-2047 MB\n");
        return;
    }

    fp = fopen(disk_name, "wb");
    if (fp == NULL) {
        printf("Blad tworzenia pliku");
        return;
    }

    total_size = (uint32_t)size_mb * 1024 * 1024;
    sb.magic = MAGIC_NUMBER;
    sb.disk_size = total_size;
    sb.block_size = BLOCK_SIZE;

    sb_size = sizeof(Superblock);
    dir_size = MAX_FILES * sizeof(DirEntry);
    fixed_meta = sb_size + dir_size;
    entry_size = sizeof(uint32_t);

    available_space = total_size - fixed_meta;
    sb.total_blocks = available_space / (BLOCK_SIZE + entry_size);
    sb.free_blocks = sb.total_blocks;
    fat_size = sb.total_blocks * entry_size;

    sb.fat_size = fat_size;
    sb.dir_size = dir_size;
    sb.fat_offset = sb_size;
    sb.dir_offset = sb.fat_offset + fat_size;
    sb.data_offset = sb.dir_offset + dir_size;

    printf("--- TWORZENIE DYSKU WIRTUALNEGO ---\n");
    printf("Plik: %s\n", disk_name);
    printf("Rozmiar: %d MB (%lu bytes)\n", size_mb, total_size);
    printf("Liczba blokow: %lu\n", sb.total_blocks);
    printf("Offset-y: FAT=%lu, DIR=%lu, DATA=%lu\n", sb.fat_offset, sb.dir_offset, sb.data_offset);

    fwrite(&sb, sizeof(Superblock), 1, fp);

    fat_buf = (uint32_t*)calloc((size_t)sb.total_blocks, sizeof(uint32_t));
    fwrite(fat_buf, 1, (size_t)sb.fat_size, fp);
    free(fat_buf);

    dir_buf = (DirEntry*)calloc(MAX_FILES, sizeof(DirEntry));
    fwrite(dir_buf, 1, (size_t)sb.dir_size, fp);
    free(dir_buf);

    zero_block = (uint8_t*)calloc(1, BLOCK_SIZE);
    for (i = 0; i < sb.total_blocks; i++) {
        if (fwrite(zero_block, 1, BLOCK_SIZE, fp) != BLOCK_SIZE) {
            printf("BLAD: Brak miejsca na dysku fizycznym (zapis przerwany)\n");
            free(zero_block);
            fclose(fp);
            remove(disk_name);
            return;
        }
    }
    free(zero_block);

    fclose(fp);
    printf("Sukces! Dysk wirtualny zostal utworzony.\n");
}

void cmd_ls(const char* disk_name, int show_hidden) {
    Superblock sb;
    FILE *fp;
    DirEntry *dir;
    int max_f, found, i;

    fp = open_disk_and_read_sb(disk_name, "rb", &sb);
    if (fp == NULL) return;

    dir = (DirEntry*)malloc((size_t)sb.dir_size);
    fseek(fp, (long)sb.dir_offset, SEEK_SET);
    fread(dir, 1, (size_t)sb.dir_size, fp);

    max_f = (int)(sb.dir_size / sizeof(DirEntry));
    found = 0;

    printf("Rozmiar: %lu MB, Wolne bloki: %lu / %lu\n", sb.disk_size / (1024 * 1024), sb.free_blocks, sb.total_blocks);
    printf("--------------------\n");
    printf("%-20s %10s %10s\n", "NAZWA", "ROZMIAR", "1. BLOK");
    for (i = 0; i < max_f; i++) {
        if (dir[i].flags == 0x01) {
            if (!show_hidden && dir[i].name[0] == '.') continue;
            printf("%-20s %10lu %10lu\n", dir[i].name, dir[i].size, dir[i].first_block);
            found++;
        }
    }
    if (found == 0) printf("(Katalog jest pusty)\n");

    free(dir);
    fclose(fp);
}

void cmd_import(const char* disk_name, const char* src_f, const char* dst_f) {
    FILE *src, *disk;
    Superblock sb;
    uint32_t f_size, *fat, i, curr, first, prev;
    DirEntry *dir;
    int b_needed, d_idx, max_f;
    char buf[BLOCK_SIZE];

    src = fopen(src_f, "rb");
    if (src == NULL) { printf("src"); return; }
    fseek(src, 0L, SEEK_END);
    f_size = (uint32_t)ftell(src);
    fseek(src, 0L, SEEK_SET);

    disk = open_disk_and_read_sb(disk_name, "r+b", &sb);
    if (disk == NULL) { fclose(src); return; }

    b_needed = (int)((f_size + BLOCK_SIZE - 1) / BLOCK_SIZE);
    if ((uint32_t)b_needed > sb.free_blocks) {
        printf("Blad: Brak miejsca na dysku! Potrzeba %d blokow, dostepne %ld.\n", b_needed, sb.free_blocks);
        fclose(src);
        fclose(disk);
        return;
    }
    fat = (uint32_t*)malloc((size_t)sb.fat_size);
    fseek(disk, (long)sb.fat_offset, SEEK_SET);
    fread(fat, 1, (size_t)sb.fat_size, disk);

    dir = (DirEntry*)malloc((size_t)sb.dir_size);
    fseek(disk, (long)sb.dir_offset, SEEK_SET);
    fread(dir, 1, (size_t)sb.dir_size, disk);

    max_f = (int)(sb.dir_size / sizeof(DirEntry));
    if (find_file_index(dir, (uint32_t)max_f, dst_f) != -1) {
        printf("Plik o nazwie '%s' juz istnieje!\n", dst_f);
        free(fat);
        free(dir);
        fclose(src);
        fclose(disk);
        return;
    }

    d_idx = find_free_dir_slot(dir, (uint32_t)max_f);

    first = FAT_EOF; prev = FAT_EOF;
    for (i = 0; i < (uint32_t)b_needed; i++) {
        curr = (uint32_t)find_free_block(fat, sb.total_blocks);
        fat[curr] = FAT_EOF;
        if (prev != FAT_EOF) {
            fat[prev] = curr;
        } else {
            first = curr;
        }
        prev = curr;
        memset(buf, 0, BLOCK_SIZE);
        fread(buf, 1, BLOCK_SIZE, src);
        fseek(disk, (long)sb.data_offset + (long)(curr * BLOCK_SIZE), SEEK_SET);
        fwrite(buf, 1, BLOCK_SIZE, disk);
    }

    memset(&dir[d_idx], 0, sizeof(DirEntry));
    strncpy(dir[d_idx].name, dst_f, MAX_NAME_LEN - 1);
    dir[d_idx].size = f_size;
    dir[d_idx].first_block = first;
    dir[d_idx].flags = 0x01;
    sb.free_blocks -= b_needed;

    save_meta_data(disk, &sb, fat, dir);

    printf("Plik zaimportowany pomyslnie.\n");

    free(fat);
    free(dir);
    fclose(src);
    fclose(disk);
}

void cmd_export(const char* d_name, const char* src_f, const char* dst_f) {
    Superblock sb;
    FILE *disk, *dest;
    DirEntry *dir;
    uint32_t *fat, curr, left, to_w;
    int idx;
    char buf[BLOCK_SIZE];

    disk = open_disk_and_read_sb(d_name, "rb", &sb);
    if (disk == NULL) return;

    dir = (DirEntry*)malloc((size_t)sb.dir_size);
    fseek(disk, (long)sb.dir_offset, SEEK_SET);
    fread(dir, 1, (size_t)sb.dir_size, disk);

    idx = find_file_index(dir, (int)(sb.dir_size/sizeof(DirEntry)), src_f);
    if (idx == -1) { printf("Brak pliku\n"); free(dir); fclose(disk); return; }

    fat = (uint32_t*)malloc((size_t)sb.fat_size);
    fseek(disk, (long)sb.fat_offset, SEEK_SET);
    fread(fat, 1, (size_t)sb.fat_size, disk);

    dest = fopen(dst_f, "wb");
    curr = dir[idx].first_block;
    left = dir[idx].size;
    while (curr != FAT_EOF) {
        fseek(disk, (long)sb.data_offset + (long)(curr * BLOCK_SIZE), SEEK_SET);
        fread(buf, 1, BLOCK_SIZE, disk);
        to_w = (left < BLOCK_SIZE) ? left : (uint32_t)BLOCK_SIZE;
        fwrite(buf, 1, (size_t)to_w, dest);
        left -= to_w;
        if (left == 0) break;
        curr = fat[curr];
    }

    printf("Wyeksportowano do '%s'.\n", dst_f);

    free(dir);
    free(fat);
    fclose(disk);
    fclose(dest);
}

void cmd_rm(const char* d_name, const char* f_name) {
    Superblock sb;
    FILE *disk;
    DirEntry *dir;
    uint32_t *fat, curr, next;
    int idx;

    disk = open_disk_and_read_sb(d_name, "r+b", &sb);
    if (disk == NULL) return;

    dir = (DirEntry*)malloc((size_t)sb.dir_size);
    fseek(disk, (long)sb.dir_offset, SEEK_SET);
    fread(dir, 1, (size_t)sb.dir_size, disk);

    idx = find_file_index(dir, (int)(sb.dir_size/sizeof(DirEntry)), f_name);

    if (idx == -1) {
        printf("Blad: Plik '%s' nie istnieje na dysku wirtualnym.\n", f_name);
        free(dir);
        fclose(disk);
        return;
    }

    fat = (uint32_t*)malloc((size_t)sb.fat_size);
    fseek(disk, (long)sb.fat_offset, SEEK_SET);
    fread(fat, 1, (size_t)sb.fat_size, disk);

    curr = dir[idx].first_block;
    while (curr != FAT_EOF) {
        next = fat[curr];
        fat[curr] = FAT_FREE;
        sb.free_blocks++;
        curr = next;
    }
    memset(&dir[idx], 0, sizeof(DirEntry));
    save_meta_data(disk, &sb, fat, dir);

    printf("Usunieto plik '%s'\n", f_name);
    free(dir);
    free(fat);
    fclose(disk);
}

void cmd_info(const char* disk_name, int show_all) {
    Superblock sb;
    FILE *fp;
    uint32_t *fat, i, lim;

    fp = open_disk_and_read_sb(disk_name, "rb", &sb);
    if (fp == NULL) return;

    fat = (uint32_t*)malloc((size_t)sb.fat_size);
    fseek(fp, (long)sb.fat_offset, SEEK_SET);
    fread(fat, 1, (size_t)sb.fat_size, fp);

    lim = sb.total_blocks;
    if (lim > 256 && !show_all) lim = 256;

    printf("Mapa (.=Wolny, #=Zajety):\n");
    for (i = 0; i < lim; i++) {
        if (i > 0 && i % 64 == 0) printf("\n");
        printf("%c", (fat[i] == FAT_FREE) ? '.' : '#');
    }
    printf("\n");
    free(fat); fclose(fp);
}

int main(int argc, char *argv[]) {
    const char *cmd;
    int show_hidden = 0;
    int show_all = 0;
    if (argc < 2) {
        printf("Uzycie: %s <komenda> [argumenty]\n", argv[0]);
        printf("Dostepne komendy:\n");
        printf("  create <dysk> <rozmiar_MB>\n");
        printf("  ls     <dysk> [-a]\n");
        printf("  import <dysk> <plik_src> <plik_dest>\n");
        printf("  export <dysk> <plik_src> <plik_dest>\n");
        printf("  rm     <dysk> <plik>\n");
        printf("  info   <dysk> [-a]\n");
        printf("  delete <dysk>\n");
        return 1;
    }
    cmd = argv[1];
    if (strcmp(cmd, "create") == 0) {
        if (argc < 4) {
            printf("Uzycie: %s create <dysk> <rozmiar_MB>\n", argv[0]);
            return 1;
        }
        cmd_create(argv[2], atoi(argv[3]));
    }
    else if (strcmp(cmd, "ls") == 0) {
        if (argc < 3) {
            printf("Uzycie: %s ls <dysk> [-a]\n", argv[0]);
            return 1;
        }
        if (argc >= 4 && strcmp(argv[3], "-a") == 0) {
            show_hidden = 1;
        }
        cmd_ls(argv[2], show_hidden);
    }
    else if (strcmp(cmd, "import") == 0) {
        if (argc < 5) {
            printf("Uzycie: %s import <dysk> <plik_src> <plik_dest>\n", argv[0]);
            return 1;
        }
        cmd_import(argv[2], argv[3], argv[4]);
    }
    else if (strcmp(cmd, "export") == 0) {
        if (argc < 5) {
            printf("Uzycie: %s export <dysk> <plik_src> <plik_dest>\n", argv[0]);
            return 1;
        }
        cmd_export(argv[2], argv[3], argv[4]);
    }
    else if (strcmp(cmd, "rm") == 0) {
        if (argc < 4) {
            printf("Uzycie: %s rm <dysk> <plik>\n", argv[0]);
            return 1;
        }
        cmd_rm(argv[2], argv[3]);
    }
    else if (strcmp(cmd, "info") == 0) {
        if (argc < 3) {
            printf("Uzycie: %s info <dysk> [-a]\n", argv[0]);
            return 1;
        }
        if (argc >= 4 && strcmp(argv[3], "-a") == 0) {
            show_all = 1;
        }
        cmd_info(argv[2], show_all);
    }
    else if (strcmp(cmd, "delete") == 0) {
        if (argc < 3) {
            printf("Uzycie: %s delete <dysk>\n", argv[0]);
            return 1;
        }
        remove(argv[2]);
        printf("Usunieto dysk '%s'\n", argv[2]);
    }
    else {
        printf("Nieznana komenda: %s\n", cmd);
        return 1;
    }
    return 0;
}

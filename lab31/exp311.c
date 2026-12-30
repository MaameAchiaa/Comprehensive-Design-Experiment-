/* Experiment 3.11 - Simple File System Design
   Simulated 32 KiB disk, 512-byte blocks, bitmap, indexed allocation,
   FCB directory, open file table, six basic file operations */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NUM_BLOCKS 64
#define BLOCK_SIZE 512
#define DISK_BYTES 32768U
#define MAX_FILES 16
#define MAX_OPEN 8
#define NAME_LEN 15
#define MAX_BLOCKS_PER_FILE 63
#define INPUT_SIZE 256

typedef struct {
    int used;
    char name[NAME_LEN + 1];
    unsigned long size;
    int index_block;
    int data_blocks;
    int open_refs;
} FCB;

typedef struct {
    int used;
    int fcb_idx;
    int mode;              /* 0=read, 1=write, 2=read/write */
    unsigned long offset;
} OpenFile;

static unsigned char disk_mem[DISK_BYTES];
static unsigned char bitmap[NUM_BLOCKS / 8];
static FCB directory[MAX_FILES];
static OpenFile open_files[MAX_OPEN];
static char demo_buf[1600];

static int bit_get(int b)
{
    return (bitmap[b / 8] >> (b % 8)) & 1;
}

static void bit_set(int b, int v)
{
    unsigned char mask;
    mask = (unsigned char)(1U << (b % 8));
    if (v) bitmap[b / 8] |= mask;
    else bitmap[b / 8] &= (unsigned char)(~mask);
}

static int alloc_block(void)
{
    int i;
    for (i = 0; i < NUM_BLOCKS; ++i) {
        if (!bit_get(i)) {
            bit_set(i, 1);
            return i;
        }
    }
    return -1;
}

static void free_block(int b)
{
    if (b >= 0 && b < NUM_BLOCKS) bit_set(b, 0);
}

static int index_get(int idx_block, int q)
{
    int off;
    unsigned int v;
    off = q * 2;
    v = (unsigned int)disk_mem[idx_block * BLOCK_SIZE + off]
        | ((unsigned int)disk_mem[idx_block * BLOCK_SIZE + off + 1] << 8);
    if (v == 0xFFFFU) return -1;
    return (int)v;
}

static void index_set(int idx_block, int q, int block)
{
    int off;
    unsigned short v;
    off = q * 2;
    v = (unsigned short)block;
    disk_mem[idx_block * BLOCK_SIZE + off] = (unsigned char)(v & 0xFF);
    disk_mem[idx_block * BLOCK_SIZE + off + 1] =
        (unsigned char)((v >> 8) & 0xFF);
}

static void index_init(int idx_block)
{
    memset(&disk_mem[idx_block * BLOCK_SIZE], 0xFF, BLOCK_SIZE);
}

static void format_disk(void)
{
    memset(disk_mem, 0, sizeof(disk_mem));
    memset(bitmap, 0, sizeof(bitmap));
    memset(directory, 0, sizeof(directory));
    memset(open_files, 0, sizeof(open_files));
    puts("Disk formatted: 64 blocks x 512 bytes = 32768 bytes; bitmap cleared (0=free); directory empty.");
}

static int find_fcb(const char *name)
{
    int i;
    for (i = 0; i < MAX_FILES; ++i) {
        if (directory[i].used &&
            strcmp(directory[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

static int create_file(const char *name)
{
    int idx, i, ib, len;

    len = (int)strlen(name);
    if (len == 0 || len > NAME_LEN) {
        puts("Error: invalid file name (1-15 characters).");
        return -1;
    }
    if (find_fcb(name) >= 0) {
        printf("Error: file %s already exists.\n", name);
        return -1;
    }

    idx = -1;
    for (i = 0; i < MAX_FILES; ++i) {
        if (!directory[i].used) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        puts("Error: directory is full.");
        return -1;
    }

    ib = alloc_block();
    if (ib < 0) {
        puts("Error: disk full (no free block for index).");
        return -1;
    }
    index_init(ib);

    directory[idx].used = 1;
    strcpy(directory[idx].name, name);
    directory[idx].size = 0UL;
    directory[idx].index_block = ib;
    directory[idx].data_blocks = 0;
    directory[idx].open_refs = 0;

    printf("Created %s: index block %d.\n", name, ib);
    return idx;
}

static int delete_file(const char *name)
{
    int idx, q, blk, ib;

    idx = find_fcb(name);
    if (idx < 0) {
        printf("Error: file %s not found.\n", name);
        return -1;
    }
    if (directory[idx].open_refs > 0) {
        printf("Error: file %s is open; close it first.\n", name);
        return -1;
    }

    printf("Deleted %s: freed data blocks", name);
    for (q = 0; q < directory[idx].data_blocks; ++q) {
        blk = index_get(directory[idx].index_block, q);
        if (blk >= 0) {
            printf(" %d", blk);
            free_block(blk);
        }
    }
    ib = directory[idx].index_block;
    free_block(ib);
    printf("; index block %d freed.\n", ib);

    memset(&directory[idx], 0, sizeof(FCB));
    return 0;
}

static int open_file(const char *name, const char *mode)
{
    int idx, h, m, i;

    idx = find_fcb(name);
    if (idx < 0) {
        printf("Error: file %s not found.\n", name);
        return -1;
    }

    if (strcmp(mode, "r") == 0) m = 0;
    else if (strcmp(mode, "w") == 0) m = 1;
    else if (strcmp(mode, "rw") == 0) m = 2;
    else {
        puts("Error: invalid mode (use r, w, or rw).");
        return -1;
    }

    h = -1;
    for (i = 0; i < MAX_OPEN; ++i) {
        if (!open_files[i].used) {
            h = i;
            break;
        }
    }
    if (h < 0) {
        puts("Error: too many open files.");
        return -1;
    }

    open_files[h].used = 1;
    open_files[h].fcb_idx = idx;
    open_files[h].mode = m;
    open_files[h].offset = 0UL;
    directory[idx].open_refs++;

    printf("Opened %s (mode %s) -> handle %d\n", name, mode, h);
    return h;
}

static void close_handle(int h)
{
    if (h < 0 || h >= MAX_OPEN || !open_files[h].used) {
        puts("Error: invalid handle.");
        return;
    }
    directory[open_files[h].fcb_idx].open_refs--;
    open_files[h].used = 0;
    open_files[h].fcb_idx = -1;
    open_files[h].offset = 0UL;
    printf("Closed handle %d.\n", h);
}

static int write_handle_data(int h, const char *data, int len)
{
    OpenFile *of;
    FCB *f;
    int written;
    unsigned long pos;
    int q, r, blk, chunk;

    if (h < 0 || h >= MAX_OPEN || !open_files[h].used) {
        puts("Error: invalid handle.");
        return -1;
    }
    of = &open_files[h];
    f = &directory[of->fcb_idx];

    if (of->mode != 1 && of->mode != 2) {
        puts("Error: file not open for writing.");
        return -1;
    }
    if (of->offset > f->size) {
        puts("Error: cannot write beyond EOF.");
        return -1;
    }

    written = 0;
    while (written < len) {
        pos = of->offset;
        q = (int)(pos / BLOCK_SIZE);
        r = (int)(pos % BLOCK_SIZE);
        if (q >= MAX_BLOCKS_PER_FILE) {
            puts("Error: file too large.");
            break;
        }
        chunk = BLOCK_SIZE - r;
        if (chunk > len - written) chunk = len - written;

        if (q >= f->data_blocks) {
            if (q != f->data_blocks) {
                puts("Error: non-contiguous logical append.");
                break;
            }
            blk = alloc_block();
            if (blk < 0) {
                puts("Error: disk full.");
                break;
            }
            index_set(f->index_block, q, blk);
            f->data_blocks++;
        } else {
            blk = index_get(f->index_block, q);
            if (blk < 0) {
                puts("Error: corrupt index block.");
                break;
            }
        }

        memcpy(&disk_mem[blk * BLOCK_SIZE + r], data + written, chunk);
        written += chunk;
        of->offset += (unsigned long)chunk;
        if (of->offset > f->size) f->size = of->offset;
    }

    printf("Wrote %d bytes via handle %d (%s); file size is now %lu.\n",
           written, h, f->name, f->size);
    return written;
}

static int read_handle_data(int h, int n, char *out, int cap)
{
    OpenFile *of;
    FCB *f;
    int count;
    unsigned long pos;
    int q, r, blk, chunk;
    unsigned long rem;

    if (h < 0 || h >= MAX_OPEN || !open_files[h].used) {
        puts("Error: invalid handle.");
        return -1;
    }
    of = &open_files[h];
    f = &directory[of->fcb_idx];

    if (of->mode != 0 && of->mode != 2) {
        puts("Error: file not open for reading.");
        return -1;
    }
    if (n < 0) n = 0;

    rem = f->size - of->offset;
    if ((unsigned long)n > rem) n = (int)rem;
    if (n > cap - 1) n = cap - 1;

    count = 0;
    while (count < n) {
        pos = of->offset;
        q = (int)(pos / BLOCK_SIZE);
        r = (int)(pos % BLOCK_SIZE);
        if (q >= f->data_blocks) break;
        blk = index_get(f->index_block, q);
        if (blk < 0) break;

        chunk = BLOCK_SIZE - r;
        if (chunk > n - count) chunk = n - count;
        memcpy(out + count, &disk_mem[blk * BLOCK_SIZE + r], chunk);
        count += chunk;
        of->offset += (unsigned long)chunk;
    }
    out[count] = '\0';
    return count;
}

static void show_dir(void)
{
    int i, any;
    any = 0;
    puts("Directory:");
    puts("Name            Size    Index  DataBlocks  OpenRefs");
    puts("----------------------------------------------------");
    for (i = 0; i < MAX_FILES; ++i) {
        if (directory[i].used) {
            any = 1;
            printf("%-15s %-7lu %-6d %-11d %d\n",
                   directory[i].name,
                   directory[i].size,
                   directory[i].index_block,
                   directory[i].data_blocks,
                   directory[i].open_refs);
        }
    }
    if (!any) puts("(directory empty)");
    puts("");
}

static void show_bitmap(void)
{
    int row, i, b, used, freec;

    used = 0;
    for (i = 0; i < NUM_BLOCKS; ++i) {
        if (bit_get(i)) used++;
    }
    freec = NUM_BLOCKS - used;

    puts("Bitmap (1=used, 0=free):");
    for (row = 0; row < 4; ++row) {
        printf("Blocks %2d-%2d: ", row * 16, row * 16 + 15);
        for (i = 0; i < 16; ++i) {
            b = row * 16 + i;
            printf("%d ", bit_get(b));
        }
        putchar('\n');
    }
    printf("Used blocks: %d | Free blocks: %d\n\n", used, freec);
}

static void show_open(void)
{
    int i, any;
    FCB *f;

    any = 0;
    puts("Open file table:");
    puts("Handle  File            Mode  Offset");
    puts("--------------------------------------");
    for (i = 0; i < MAX_OPEN; ++i) {
        if (open_files[i].used) {
            f = &directory[open_files[i].fcb_idx];
            any = 1;
            printf("%-7d %-15s %-5s %lu\n",
                   i, f->name,
                   (open_files[i].mode == 0) ? "r" :
                   ((open_files[i].mode == 1) ? "w" : "rw"),
                   open_files[i].offset);
        }
    }
    if (!any) puts("(no open files)");
    puts("");
}

static void stat_file(const char *name)
{
    int idx, q, blk;

    idx = find_fcb(name);
    if (idx < 0) {
        printf("Error: file %s not found.\n", name);
        return;
    }
    printf("File: %s\n", directory[idx].name);
    printf("Size: %lu bytes, data blocks: %d, index block: %d\n",
           directory[idx].size,
           directory[idx].data_blocks,
           directory[idx].index_block);
    puts("Logical -> Physical:");
    for (q = 0; q < directory[idx].data_blocks; ++q) {
        blk = index_get(directory[idx].index_block, q);
        printf("  q=%d -> block %d\n", q, blk);
    }
    puts("");
}

static void map_offset(const char *name, unsigned long off)
{
    int idx, q, r, blk;
    unsigned long disk_off;

    idx = find_fcb(name);
    if (idx < 0) {
        printf("Error: file %s not found.\n", name);
        return;
    }
    if (off >= directory[idx].size) {
        printf("Error: offset %lu is beyond EOF (%lu).\n",
               off, directory[idx].size);
        return;
    }

    q = (int)(off / BLOCK_SIZE);
    r = (int)(off % BLOCK_SIZE);
    blk = index_get(directory[idx].index_block, q);
    if (blk < 0) {
        puts("Error: no physical block for this logical block.");
        return;
    }
    disk_off = (unsigned long)blk * BLOCK_SIZE + (unsigned long)r;
    printf("File %s offset %lu -> logical block %d, within-block offset %d, physical block %d, disk byte offset %lu (0x%lXh)\n",
           name, off, q, r, blk, disk_off, disk_off);
}

static void cat_file(const char *name)
{
    int idx, q, blk;
    unsigned long rem;
    int chunk;

    idx = find_fcb(name);
    if (idx < 0) {
        printf("Error: file %s not found.\n", name);
        return;
    }
    if (directory[idx].size == 0UL) {
        puts("(empty file)");
        return;
    }

    rem = directory[idx].size;
    for (q = 0; q < directory[idx].data_blocks && rem > 0UL; ++q) {
        blk = index_get(directory[idx].index_block, q);
        if (blk < 0) break;
        chunk = (rem > (unsigned long)BLOCK_SIZE) ? BLOCK_SIZE : (int)rem;
        fwrite(&disk_mem[blk * BLOCK_SIZE], 1, (size_t)chunk, stdout);
        rem -= (unsigned long)chunk;
    }
    putchar('\n');
}

static void run_demo(void)
{
    int h, i, n;
    char out[200];

    puts("\n================ DEMO ================");
    format_disk();

    for (i = 0; i < 1600; ++i) {
        demo_buf[i] = (char)('A' + (i % 26));
    }

    puts("\nStep 1: Create x.txt and write 1500 bytes (needs 3 data blocks).");
    create_file("x.txt");
    h = open_file("x.txt", "rw");
    if (h >= 0) {
        write_handle_data(h, demo_buf, 1500);
        close_handle(h);
    }

    puts("\nStep 2: Create y.txt and z.txt with 300 bytes each (1 data block each).");
    create_file("y.txt");
    h = open_file("y.txt", "rw");
    if (h >= 0) {
        write_handle_data(h, demo_buf, 300);
        close_handle(h);
    }

    create_file("z.txt");
    h = open_file("z.txt", "rw");
    if (h >= 0) {
        write_handle_data(h, demo_buf, 300);
        close_handle(h);
    }

    puts("\nStep 3: Delete y.txt to create free holes.");
    delete_file("y.txt");

    puts("\nStep 4: Create notes.txt and write 1300 bytes (indexed allocation).");
    create_file("notes.txt");
    h = open_file("notes.txt", "rw");
    if (h >= 0) {
        write_handle_data(h, demo_buf, 1300);
        close_handle(h);
    }

    puts("\nDirectory after creating notes.txt:");
    show_dir();
    puts("Bitmap after creating notes.txt:");
    show_bitmap();
    puts("Block list for notes.txt:");
    stat_file("notes.txt");
    puts("Address mapping check for notes.txt byte 1100:");
    map_offset("notes.txt", 1100UL);

    puts("\nStep 5: Read first 160 bytes of notes.txt using an open handle.");
    h = open_file("notes.txt", "r");
    if (h >= 0) {
        n = read_handle_data(h, 160, out, 200);
        if (n > 0) {
            printf("Read %d bytes:\n%s\n", n, out);
        }
        close_handle(h);
    }

    puts("\nStep 6: Delete notes.txt and verify blocks are recovered.");
    delete_file("notes.txt");
    puts("Bitmap after deleting notes.txt:");
    show_bitmap();
    puts("Directory after deleting notes.txt:");
    show_dir();
    puts("================ END DEMO ================\n");
}

static void show_help(void)
{
    puts("Commands:");
    puts(" format                 - clear disk, bitmap and directory");
    puts(" create(name)           - create an empty file (allocates index block)");
    puts(" open(name,mode)        - open file; mode r, w, or rw; returns handle");
    puts(" write(handle,text)     - write text at handle offset");
    puts(" fill(handle,n)         - write n pattern bytes (A..Z) - demo helper");
    puts(" read(handle,n)         - read n bytes from handle offset");
    puts(" close(handle)          - close open file handle");
    puts(" delete(name)           - delete closed file and free its blocks");
    puts(" cat(name)              - print file contents");
    puts(" ls                     - list directory");
    puts(" stat(name)             - show index/data block list");
    puts(" map(name,offset)       - map file byte offset to disk byte offset");
    puts(" bitmap                 - display bitmap and used/free counts");
    puts(" openfiles              - display open file table");
    puts(" demo                   - run full slide-style demonstration");
    puts(" help                   - show commands");
    puts(" exit                   - quit");
}

int main(void)
{
    char line[INPUT_SIZE];
    char name[32];
    char mode[16];
    char text[200];
    int h, n;
    unsigned long off;
    int scanned, used;
    int i;

    puts("Experiment 3.11 - Simple File System Design");
    puts("Simulated disk: 64 blocks x 512 bytes = 32 KiB");
    format_disk();
    show_help();

    for (;;) {
        printf("cmd>");
        if (fgets(line, sizeof(line), stdin) == NULL) break;
        line[strcspn(line, "\r\n")] = '\0';

        if (strcmp(line, "exit") == 0) {
            break;
        } else if (strcmp(line, "help") == 0) {
            show_help();
        } else if (strcmp(line, "format") == 0) {
            format_disk();
        } else if (strcmp(line, "ls") == 0) {
            show_dir();
        } else if (strcmp(line, "bitmap") == 0) {
            show_bitmap();
        } else if (strcmp(line, "openfiles") == 0) {
            show_open();
        } else if (strcmp(line, "demo") == 0) {
            run_demo();
        } else if (strncmp(line, "create(", 7) == 0) {
            used = 0;
            scanned = sscanf(line, "create(%15[^)]) %n", name, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                create_file(name);
            } else {
                puts("Usage: create(name)");
            }
        } else if (strncmp(line, "delete(", 7) == 0) {
            used = 0;
            scanned = sscanf(line, "delete(%15[^)]) %n", name, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                delete_file(name);
            } else {
                puts("Usage: delete(name)");
            }
        } else if (strncmp(line, "open(", 5) == 0) {
            used = 0;
            scanned = sscanf(line, "open(%15[^,],%15[^)]) %n",
                             name, mode, &used);
            if (scanned == 2 && used > 0 && line[used] == '\0') {
                open_file(name, mode);
            } else {
                puts("Usage: open(name,mode)  mode: r, w, rw");
            }
        } else if (strncmp(line, "close(", 6) == 0) {
            used = 0;
            scanned = sscanf(line, "close(%d) %n", &h, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                close_handle(h);
            } else {
                puts("Usage: close(handle)");
            }
        } else if (strncmp(line, "write(", 6) == 0) {
            used = 0;
            scanned = sscanf(line, "write(%d,%199[^)]) %n", &h, text, &used);
            if (scanned == 2 && used > 0 && line[used] == '\0') {
                write_handle_data(h, text, (int)strlen(text));
            } else {
                puts("Usage: write(handle,text)");
            }
        } else if (strncmp(line, "fill(", 5) == 0) {
            used = 0;
            scanned = sscanf(line, "fill(%d,%d) %n", &h, &n, &used);
            if (scanned == 2 && used > 0 && line[used] == '\0') {
                if (n <= 0 || n >= (int)sizeof(demo_buf)) {
                    puts("Error: fill size must be 1..1599.");
                } else {
                    for (i = 0; i < n; ++i) {
                        demo_buf[i] = (char)('A' + (i % 26));
                    }
                    write_handle_data(h, demo_buf, n);
                }
            } else {
                puts("Usage: fill(handle,n)");
            }
        } else if (strncmp(line, "read(", 5) == 0) {
            used = 0;
            scanned = sscanf(line, "read(%d,%d) %n", &h, &n, &used);
            if (scanned == 2 && used > 0 && line[used] == '\0') {
                int got;
                got = read_handle_data(h, n, text, (int)sizeof(text));
                if (got >= 0) {
                    printf("Read %d bytes via handle %d:\n%s\n",
                           got, h, text);
                }
            } else {
                puts("Usage: read(handle,n)");
            }
        } else if (strncmp(line, "cat(", 4) == 0) {
            used = 0;
            scanned = sscanf(line, "cat(%15[^)]) %n", name, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                cat_file(name);
            } else {
                puts("Usage: cat(name)");
            }
        } else if (strncmp(line, "stat(", 5) == 0) {
            used = 0;
            scanned = sscanf(line, "stat(%15[^)]) %n", name, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                stat_file(name);
            } else {
                puts("Usage: stat(name)");
            }
        } else if (strncmp(line, "map(", 4) == 0) {
            used = 0;
            scanned = sscanf(line, "map(%15[^,],%lu) %n",
                             name, &off, &used);
            if (scanned == 2 && used > 0 && line[used] == '\0') {
                map_offset(name, off);
            } else {
                puts("Usage: map(name,offset)");
            }
        } else if (line[0] != '\0') {
            puts("Unknown command. Type help.");
        }
    }

    puts("Simulation finished.");
    return 0;
}
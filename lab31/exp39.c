/* Experiment 3.9 - Contiguous Memory Management
   First Fit, Next Fit, Best Fit, Worst Fit with 4 reclamation cases */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MEM_SIZE 64
#define MAX_BLOCKS 128
#define MIN_FRAG 1
#define INPUT_SIZE 128

typedef struct {
    int start;
    int size;
    int free;      /* 1 = free, 0 = allocated */
    int owner;     /* process id, -1 if free */
} Block;

static Block blocks[MAX_BLOCKS];
static int block_count = 1;
static int next_fit_addr = 0;
static int reclaim_cases[5];

static const char *alg_name(int alg)
{
    if (alg == 1) return "First Fit";
    if (alg == 2) return "Next Fit";
    if (alg == 3) return "Best Fit";
    if (alg == 4) return "Worst Fit";
    return "Unknown";
}

static int insert_block(int idx, Block b)
{
    int i;
    if (block_count >= MAX_BLOCKS) {
        puts("Error: block table is full.");
        return -1;
    }
    for (i = block_count; i > idx; --i) {
        blocks[i] = blocks[i - 1];
    }
    blocks[idx] = b;
    block_count++;
    return 0;
}

static void remove_block(int idx)
{
    int i;
    for (i = idx; i < block_count - 1; ++i) {
        blocks[i] = blocks[i + 1];
    }
    block_count--;
}

static int find_free_block(int size, int alg)
{
    int i;
    int start_idx;
    int best_idx;
    int best_size;

    if (alg == 1) {
        /* First Fit */
        for (i = 0; i < block_count; ++i) {
            if (blocks[i].free && blocks[i].size >= size) return i;
        }
        return -1;
    }

    if (alg == 2) {
        /* Next Fit */
        start_idx = block_count;
        for (i = 0; i < block_count; ++i) {
            if (blocks[i].start >= next_fit_addr) {
                start_idx = i;
                break;
            }
        }
        if (start_idx == block_count) start_idx = 0;

        for (i = start_idx; i < block_count; ++i) {
            if (blocks[i].free && blocks[i].size >= size) return i;
        }
        for (i = 0; i < start_idx; ++i) {
            if (blocks[i].free && blocks[i].size >= size) return i;
        }
        return -1;
    }

    if (alg == 3) {
        /* Best Fit */
        best_idx = -1;
        best_size = 0;
        for (i = 0; i < block_count; ++i) {
            if (blocks[i].free && blocks[i].size >= size) {
                if (best_idx == -1 || blocks[i].size < best_size) {
                    best_idx = i;
                    best_size = blocks[i].size;
                }
            }
        }
        return best_idx;
    }

    if (alg == 4) {
        /* Worst Fit */
        best_idx = -1;
        best_size = 0;
        for (i = 0; i < block_count; ++i) {
            if (blocks[i].free && blocks[i].size >= size) {
                if (best_idx == -1 || blocks[i].size > best_size) {
                    best_idx = i;
                    best_size = blocks[i].size;
                }
            }
        }
        return best_idx;
    }

    return -1;
}

static int allocmem(int id, int size, int alg)
{
    int idx;
    int i;
    Block b;
    Block rem;

    if (id <= 0) {
        puts("Error: process id must be positive.");
        return -1;
    }
    if (size <= 0 || size > MEM_SIZE) {
        printf("Error: size must be 1..%d MB.\n", MEM_SIZE);
        return -1;
    }
    if (alg < 1 || alg > 4) {
        puts("Error: algorithm must be 1=FF, 2=NF, 3=BF, 4=WF.");
        return -1;
    }

    for (i = 0; i < block_count; ++i) {
        if (!blocks[i].free && blocks[i].owner == id) {
            printf("Error: PID %d already owns a block.\n", id);
            return -1;
        }
    }

    idx = find_free_block(size, alg);
    if (idx == -1) {
        printf("Error: no free block large enough for PID %d (size %d).\n",
               id, size);
        return -1;
    }

    b = blocks[idx];

    if (b.size - size <= MIN_FRAG) {
        blocks[idx].free = 0;
        blocks[idx].owner = id;
        next_fit_addr = (b.start + b.size) % MEM_SIZE;
        printf("Allocated PID=%d size=%d MB at [%d,%d] whole block (%s)\n",
               id, b.size, b.start, b.start + b.size - 1, alg_name(alg));
    } else {
        blocks[idx].size = size;
        blocks[idx].free = 0;
        blocks[idx].owner = id;

        rem.start = b.start + size;
        rem.size = b.size - size;
        rem.free = 1;
        rem.owner = -1;

        if (insert_block(idx + 1, rem) != 0) {
            return -1;
        }
        next_fit_addr = rem.start % MEM_SIZE;
        printf("Allocated PID=%d size=%d MB at [%d,%d] (%s), remainder [%d,%d] size %d\n",
               id, size, b.start, b.start + size - 1, alg_name(alg),
               rem.start, rem.start + rem.size - 1, rem.size);
    }

    return 0;
}

static int freemem(int id)
{
    int idx;
    int i;
    int prev_free;
    int next_free;

    idx = -1;
    for (i = 0; i < block_count; ++i) {
        if (!blocks[i].free && blocks[i].owner == id) {
            idx = i;
            break;
        }
    }

    if (idx == -1) {
        printf("Error: PID %d does not own an allocated block.\n", id);
        return -1;
    }

    prev_free = (idx > 0 && blocks[idx - 1].free);
    next_free = (idx + 1 < block_count && blocks[idx + 1].free);

    blocks[idx].free = 1;
    blocks[idx].owner = -1;

    if (prev_free && next_free) {
        reclaim_cases[3]++;
        blocks[idx - 1].size += blocks[idx].size + blocks[idx + 1].size;
        remove_block(idx + 1);
        remove_block(idx);
        puts("Reclamation case 3: adjacent to both preceding and following free blocks; merged three blocks.");
    } else if (prev_free) {
        reclaim_cases[1]++;
        blocks[idx - 1].size += blocks[idx].size;
        remove_block(idx);
        puts("Reclamation case 1: adjacent to preceding free block only; merged with preceding.");
    } else if (next_free) {
        reclaim_cases[2]++;
        blocks[idx].size += blocks[idx + 1].size;
        remove_block(idx + 1);
        puts("Reclamation case 2: adjacent to following free block only; merged with following.");
    } else {
        reclaim_cases[4]++;
        puts("Reclamation case 4: adjacent to neither free block; created a new free block.");
    }

    printf("Freed PID=%d.\n", id);
    return 0;
}

static void show_memory(void)
{
    int i;
    int free_total;
    int used_total;
    int end;

    free_total = 0;
    used_total = 0;

    puts("\nMemory Map (64 MB)");
    puts("Idx Start End Size State Owner");
    puts("----------------------------------------");
    for (i = 0; i < block_count; ++i) {
        end = blocks[i].start + blocks[i].size - 1;
        printf("%-3d %-5d %-4d %-4d %-4s ",
               i, blocks[i].start, end, blocks[i].size,
               blocks[i].free ? "FREE" : "USED");
        if (blocks[i].free) {
            puts("-");
        } else {
            printf("%d\n", blocks[i].owner);
        }

        if (blocks[i].free) free_total += blocks[i].size;
        else used_total += blocks[i].size;
    }
    puts("----------------------------------------");
    printf("Free total: %d MB | Used total: %d MB\n\n",
           free_total, used_total);
}

static void show_stats(void)
{
    printf("Reclamation cases: 1(prev)=%d, 2(next)=%d, 3(both)=%d, 4(neither)=%d\n",
           reclaim_cases[1], reclaim_cases[2],
           reclaim_cases[3], reclaim_cases[4]);
}

static void reset_memory(void)
{
    int i;
    block_count = 1;
    blocks[0].start = 0;
    blocks[0].size = MEM_SIZE;
    blocks[0].free = 1;
    blocks[0].owner = -1;
    next_fit_addr = 0;
    for (i = 0; i < 5; ++i) reclaim_cases[i] = 0;
    puts("Memory reset: one free block [0,63] size 64 MB.");
}

static void show_help(void)
{
    puts("Commands:");
    puts(" reset                       - reset 64 MB memory");
    puts(" alloc(id,size,alg)          - allocate; alg 1=FF 2=NF 3=BF 4=WF");
    puts(" free(id)                    - free process block and coalesce");
    puts(" show                        - display memory blocks");
    puts(" stats                       - show reclamation case counts");
    puts(" help                        - show commands");
    puts(" exit                        - quit");
}

int main(void)
{
    char line[INPUT_SIZE];
    int id;
    int size;
    int alg;
    int scanned;
    int used;

    reset_memory();
    puts("Experiment 3.9 - Contiguous Memory Management");
    show_help();

    for (;;) {
        printf("cmd>");
        if (fgets(line, sizeof(line), stdin) == NULL) break;
        line[strcspn(line, "\r\n")] = '\0';

        if (strcmp(line, "exit") == 0) {
            break;
        } else if (strcmp(line, "help") == 0) {
            show_help();
        } else if (strcmp(line, "reset") == 0) {
            reset_memory();
        } else if (strcmp(line, "show") == 0) {
            show_memory();
        } else if (strcmp(line, "stats") == 0) {
            show_stats();
        } else if (strncmp(line, "alloc", 5) == 0) {
            used = 0;
            scanned = sscanf(line, "alloc(%d,%d,%d) %n",
                             &id, &size, &alg, &used);
            if (scanned == 3 && used > 0 && line[used] == '\0') {
                allocmem(id, size, alg);
            } else {
                puts("Usage: alloc(id,size,alg)  alg: 1=FF 2=NF 3=BF 4=WF");
            }
        } else if (strncmp(line, "free", 4) == 0) {
            used = 0;
            scanned = sscanf(line, "free(%d) %n", &id, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                freemem(id);
            } else {
                puts("Usage: free(id)  Example: free(6)");
            }
        } else if (line[0] != '\0') {
            puts("Unknown command. Type help.");
        }
    }

    puts("Simulation finished.");
    return 0;
}
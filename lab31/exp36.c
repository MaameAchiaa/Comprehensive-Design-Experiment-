/* Experiment 3.6 - Enhanced Clock Page Replacement Algorithm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PAGES 10
#define MAX_FRAMES 5
#define INPUT_SIZE 256

typedef struct {
    int page;       /* -1 if free */
    int ref_bit;    /* A bit: 0 or 1 */
    int mod_bit;    /* M bit: 0 or 1 */
} Frame;

static Frame frames[MAX_FRAMES];
static int num_frames = 5;
static int clock_hand = 0;
static int hits = 0;
static int faults = 0;
static int replacements = 0;
static int writebacks = 0;

static void reset_sim(void)
{
    int i;
    for (i = 0; i < MAX_FRAMES; ++i) {
        frames[i].page = -1;
        frames[i].ref_bit = 0;
        frames[i].mod_bit = 0;
    }
    clock_hand = 0;
    hits = 0;
    faults = 0;
    replacements = 0;
    writebacks = 0;
    num_frames = 5;
    puts("Simulation reset: 10 virtual pages (0-9), 5 physical frames (F0-F4).");
}

static int find_page_frame(int page)
{
    int i;
    for (i = 0; i < num_frames; ++i) {
        if (frames[i].page == page) return i;
    }
    return -1;
}

static int find_free_frame(void)
{
    int i;
    for (i = 0; i < num_frames; ++i) {
        if (frames[i].page == -1) return i;
    }
    return -1;
}

static const char *page_class(int a, int m)
{
    if (a == 0 && m == 0) return "Class 1 (0,0) clean/unref";
    if (a == 0 && m == 1) return "Class 2 (0,1) dirty/unref";
    if (a == 1 && m == 0) return "Class 3 (1,0) clean/ref";
    return "Class 4 (1,1) dirty/ref";
}

/*
 * Enhanced Clock victim selection:
 * Pass 1: scan from hand for (A=0, M=0) without modifying bits.
 * Pass 2: scan from hand for (A=0, M=1), clearing A=1 bits as we pass.
 * Pass 3: repeat Pass 1 (now some A bits are 0).
 * Pass 4: repeat Pass 2.
 */
static int select_victim(void)
{
    int i, idx, pass;

    for (pass = 1; pass <= 4; ++pass) {
        for (i = 0; i < num_frames; ++i) {
            idx = (clock_hand + i) % num_frames;
            if (pass == 1 || pass == 3) {
                /* Look for (0,0), do NOT change bits */
                if (frames[idx].ref_bit == 0 && frames[idx].mod_bit == 0) {
                    return idx;
                }
            } else {
                /* Pass 2 / 4: look for (0,1), clear A=1 on others */
                if (frames[idx].ref_bit == 0 && frames[idx].mod_bit == 1) {
                    return idx;
                }
                if (frames[idx].ref_bit == 1) {
                    frames[idx].ref_bit = 0;
                }
            }
        }
    }

    /* Fallback (should not be reached when all frames are occupied) */
    return clock_hand;
}

static void access_page(int page, int is_write)
{
    int f;
    int victim;
    int evicted_page;
    int evicted_dirty;

    if (page < 0 || page >= MAX_PAGES) {
        printf("Error: invalid page %d (valid range 0-9).\n", page);
        return;
    }

    f = find_page_frame(page);
    if (f != -1) {
        /* Page hit */
        hits++;
        frames[f].ref_bit = 1;
        if (is_write) frames[f].mod_bit = 1;
        printf("HIT: Page P%d already in F%d (A=%d, M=%d).\n",
               page, f, frames[f].ref_bit, frames[f].mod_bit);
        return;
    }

    /* Page fault */
    faults++;
    f = find_free_frame();
    if (f != -1) {
        frames[f].page = page;
        frames[f].ref_bit = 1;
        frames[f].mod_bit = is_write ? 1 : 0;
        printf("FAULT: Loaded P%d into free frame F%d (A=%d, M=%d).\n",
               page, f, frames[f].ref_bit, frames[f].mod_bit);
        return;
    }

    /* No free frame: choose victim */
    victim = select_victim();
    replacements++;

    evicted_page = frames[victim].page;
    evicted_dirty = frames[victim].mod_bit;

    if (evicted_dirty) {
        writebacks++;
        printf("Evicting DIRTY victim P%d from F%d (write-back to disk).\n",
               evicted_page, victim);
    } else {
        printf("Evicting CLEAN victim P%d from F%d.\n", evicted_page, victim);
    }

    frames[victim].page = page;
    frames[victim].ref_bit = 1;
    frames[victim].mod_bit = is_write ? 1 : 0;

    /* Advance clock hand to next frame */
    clock_hand = (victim + 1) % num_frames;

    printf("FAULT: Replaced P%d with P%d in F%d (A=1, M=%d). Hand -> F%d.\n",
           evicted_page, page, victim, frames[victim].mod_bit, clock_hand);
}

static void set_bits(int page, int a, int m)
{
    int f;
    if (page < 0 || page >= MAX_PAGES) {
        puts("Error: invalid page (valid range 0-9).");
        return;
    }
    if (a != 0 && a != 1) {
        puts("Error: reference bit must be 0 or 1.");
        return;
    }
    if (m != 0 && m != 1) {
        puts("Error: modification bit must be 0 or 1.");
        return;
    }
    f = find_page_frame(page);
    if (f == -1) {
        printf("Error: Page P%d is not resident in memory.\n", page);
        return;
    }
    frames[f].ref_bit = a;
    frames[f].mod_bit = m;
    printf("Modified P%d in F%d: A=%d, M=%d.\n", page, f, a, m);
}

static void show_frames(void)
{
    int i;
    puts("\n--- Physical Frames ---");
    puts("Frame | Page | A(Ref) | M(Mod) | Class");
    puts("------+------+--------+--------+------------------------------");
    for (i = 0; i < num_frames; ++i) {
        if (frames[i].page == -1) {
            printf(" F%-2d  | FREE |   -    |   -    | - %s\n",
                   i, (i == clock_hand) ? "<- hand" : "");
        } else {
            printf(" F%-2d  | P%-3d |   %d    |   %d    | %s %s\n",
                   i, frames[i].page, frames[i].ref_bit, frames[i].mod_bit,
                   page_class(frames[i].ref_bit, frames[i].mod_bit),
                   (i == clock_hand) ? "<- hand" : "");
        }
    }
    puts("-------------------------------------------------------------");
    printf("Hand: F%d | Hits: %d | Faults: %d | Replacements: %d | Write-backs: %d\n\n",
           clock_hand, hits, faults, replacements, writebacks);
}

static void show_help(void)
{
    puts("Commands:");
    puts(" read(page)             - read virtual page (0-9)");
    puts(" write(page)            - write virtual page (0-9)");
    puts(" setbit(page,a,m)       - set reference bit a and modification bit m");
    puts(" show                   - display frames, hand, and statistics");
    puts(" reset                  - reset simulation");
    puts(" help                   - show commands");
    puts(" exit                   - quit");
}

int main(void)
{
    char line[INPUT_SIZE];
    int page, a, m;
    int scanned, used;

    reset_sim();
    puts("Experiment 3.6 - Enhanced Clock Page Replacement");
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
            reset_sim();
        } else if (strcmp(line, "show") == 0) {
            show_frames();
        } else if (strncmp(line, "read", 4) == 0) {
            used = 0;
            scanned = sscanf(line, "read(%d) %n", &page, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                access_page(page, 0);
            } else {
                puts("Usage: read(page)  Example: read(4)");
            }
        } else if (strncmp(line, "write", 5) == 0) {
            used = 0;
            scanned = sscanf(line, "write(%d) %n", &page, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                access_page(page, 1);
            } else {
                puts("Usage: write(page)  Example: write(2)");
            }
        } else if (strncmp(line, "setbit", 6) == 0) {
            used = 0;
            scanned = sscanf(line, "setbit(%d,%d,%d) %n", &page, &a, &m, &used);
            if (scanned == 3 && used > 0 && line[used] == '\0') {
                set_bits(page, a, m);
            } else {
                puts("Usage: setbit(page,a,m)  Example: setbit(3,0,1)");
            }
        } else if (line[0] != '\0') {
            puts("Unknown command. Type help.");
        }
    }

    puts("Simulation finished.");
    return 0;
}
/* Experiment 3.7 - SCAN Disk Scheduling Simulation */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_REQ 64
#define MAX_TRACK 199
#define INPUT_SIZE 128

static int requests[MAX_REQ];
static int req_count = 0;
static int head_pos = 0;
static int direction = 1;      /* +1 outward (increasing), -1 inward */
static int ms_per_track = 1;   /* seek time per unit of head movement */

static void show_state(void)
{
    int i;
    puts("\n--- Disk Request Queue ---");
    if (req_count == 0) {
        puts("(empty)");
    } else {
        printf("Requests (%d):", req_count);
        for (i = 0; i < req_count; ++i) {
            printf(" %d", requests[i]);
        }
        putchar('\n');
    }
    printf("Initial head: %d | Direction: %s | Seek time: %d ms/track\n\n",
           head_pos,
           (direction > 0) ? "OUTWARD (increasing)" : "INWARD (decreasing)",
           ms_per_track);
}

static void add_request(int track)
{
    if (track < 0 || track > MAX_TRACK) {
        printf("Error: track %d out of range (0-%d).\n", track, MAX_TRACK);
        return;
    }
    if (req_count >= MAX_REQ) {
        puts("Error: request queue is full.");
        return;
    }
    requests[req_count++] = track;
    printf("Added request: track %d (queue size %d).\n", track, req_count);
}

static void del_request(int track)
{
    int i, j;
    for (i = 0; i < req_count; ++i) {
        if (requests[i] == track) {
            for (j = i; j < req_count - 1; ++j) {
                requests[j] = requests[j + 1];
            }
            req_count--;
            printf("Removed request: track %d (queue size %d).\n", track, req_count);
            return;
        }
    }
    printf("Error: track %d not found in queue.\n", track);
}

static void do_scan(void)
{
    int pending[MAX_REQ];
    int i;
    int remaining;
    int current;
    int dir;
    int movement;
    int served_count;
    int found;
    int next_idx;
    int target;
    int step_move;
    int reversals;

    if (req_count == 0) {
        puts("No requests in queue. Add requests first.");
        return;
    }

    remaining = req_count;
    for (i = 0; i < req_count; ++i) pending[i] = requests[i];

    current = head_pos;
    dir = direction;
    movement = 0;
    served_count = 0;
    reversals = 0;

    printf("\nSCAN Scheduling (head=%d, direction=%s, %d ms/track)\n",
           head_pos,
           (direction > 0) ? "OUTWARD" : "INWARD",
           ms_per_track);
    puts("Service sequence:");

    while (remaining > 0) {
        found = 0;
        next_idx = -1;
        target = 0;
        for (i = 0; i < remaining; ++i) {
            if (dir > 0) {
                if (pending[i] >= current) {
                    if (!found || pending[i] < target) {
                        target = pending[i];
                        next_idx = i;
                        found = 1;
                    }
                }
            } else {
                if (pending[i] <= current) {
                    if (!found || pending[i] > target) {
                        target = pending[i];
                        next_idx = i;
                        found = 1;
                    }
                }
            }
        }

        if (!found) {
            dir = -dir;
            reversals++;
            continue;
        }

        step_move = abs(target - current);
        movement += step_move;
        current = target;
        served_count++;
        printf("  %2d. track %3d  (move %3d tracks)\n",
               served_count, target, step_move);

        pending[next_idx] = pending[remaining - 1];
        remaining--;
    }

    printf("Total head movement: %d tracks\n", movement);
    printf("Direction reversals: %d\n", reversals);
    printf("Requests served: %d\n", served_count);
    printf("Total seek time: %d ms\n", movement * ms_per_track);
    printf("Average movement per request: %.2f tracks\n",
           (double)movement / (double)served_count);
    printf("Average seek time per request: %.2f ms\n\n",
           (double)(movement * ms_per_track) / (double)served_count);
}

static void show_help(void)
{
    puts("Commands:");
    puts(" add(track)     - add a request for track (0-199)");
    puts(" del(track)     - remove a request from the queue");
    puts(" sethead(track) - set the initial head position");
    puts(" setdir(out)    - set initial direction outward (increasing)");
    puts(" setdir(in)     - set initial direction inward (decreasing)");
    puts(" settime(ms)    - seek time per unit movement (ms/track)");
    puts(" scan           - run SCAN scheduling and print the sequence");
    puts(" show           - display queue, head, direction, seek time");
    puts(" reset          - clear queue and reset settings");
    puts(" help           - show commands");
    puts(" exit           - quit");
}

int main(void)
{
    char line[INPUT_SIZE];
    int track, ms;
    int scanned, used;

    puts("Experiment 3.7 - SCAN Disk Scheduling Simulation");
    show_help();

    for (;;) {
        printf("cmd>");
        if (fgets(line, sizeof(line), stdin) == NULL) break;
        line[strcspn(line, "\r\n")] = '\0';

        if (strcmp(line, "exit") == 0) {
            break;
        } else if (strcmp(line, "help") == 0) {
            show_help();
        } else if (strcmp(line, "show") == 0) {
            show_state();
        } else if (strcmp(line, "scan") == 0) {
            do_scan();
        } else if (strcmp(line, "reset") == 0) {
            req_count = 0;
            head_pos = 0;
            direction = 1;
            ms_per_track = 1;
            puts("Reset: queue cleared, head=0, direction=OUTWARD, 1 ms/track.");
        } else if (strncmp(line, "add(", 4) == 0) {
            used = 0;
            scanned = sscanf(line, "add(%d) %n", &track, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                add_request(track);
            } else {
                puts("Usage: add(track)  Example: add(98)");
            }
        } else if (strncmp(line, "del(", 4) == 0) {
            used = 0;
            scanned = sscanf(line, "del(%d) %n", &track, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                del_request(track);
            } else {
                puts("Usage: del(track)  Example: del(37)");
            }
        } else if (strncmp(line, "sethead(", 8) == 0) {
            used = 0;
            scanned = sscanf(line, "sethead(%d) %n", &track, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                if (track < 0 || track > MAX_TRACK) {
                    printf("Error: track %d out of range (0-%d).\n", track, MAX_TRACK);
                } else {
                    head_pos = track;
                    printf("Initial head set to %d.\n", head_pos);
                }
            } else {
                puts("Usage: sethead(track)  Example: sethead(53)");
            }
        } else if (strcmp(line, "setdir(out)") == 0) {
            direction = 1;
            puts("Direction set to OUTWARD (increasing track).");
        } else if (strcmp(line, "setdir(in)") == 0) {
            direction = -1;
            puts("Direction set to INWARD (decreasing track).");
        } else if (strncmp(line, "settime(", 8) == 0) {
            used = 0;
            scanned = sscanf(line, "settime(%d) %n", &ms, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                if (ms <= 0) {
                    puts("Error: seek time must be positive.");
                } else {
                    ms_per_track = ms;
                    printf("Seek time set to %d ms per track.\n", ms_per_track);
                }
            } else {
                puts("Usage: settime(ms)  Example: settime(2)");
            }
        } else if (line[0] != '\0') {
            puts("Unknown command. Type help.");
        }
    }

    puts("Simulation finished.");
    return 0;
}
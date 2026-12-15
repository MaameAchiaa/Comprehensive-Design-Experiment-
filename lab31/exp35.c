/* Experiment 3.5 - Banker's Algorithm (Deadlock Avoidance) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_P 10
#define MAX_R 3
#define INPUT_SIZE 128

static int n_proc = 0;
static int m_res = MAX_R;
static int available[MAX_R];
static int max_claim[MAX_P][MAX_R];
static int allocation[MAX_P][MAX_R];
static int need[MAX_P][MAX_R];

static void load_example(void)
{
    int i, j;
    int total[MAX_R];
    int alloc_preset[MAX_P][MAX_R] = {
        {0, 1, 0},
        {2, 0, 0},
        {3, 0, 2},
        {2, 1, 1},
        {0, 0, 2}
    };
    int max_preset[MAX_P][MAX_R] = {
        {7, 5, 3},
        {3, 2, 2},
        {9, 0, 2},
        {2, 2, 2},
        {4, 3, 3}
    };

    n_proc = 5;
    m_res = 3;
    total[0] = 10;
    total[1] = 5;
    total[2] = 7;

    for (i = 0; i < n_proc; ++i) {
        for (j = 0; j < m_res; ++j) {
            allocation[i][j] = alloc_preset[i][j];
            max_claim[i][j] = max_preset[i][j];
            need[i][j] = max_claim[i][j] - allocation[i][j];
        }
    }

    for (j = 0; j < m_res; ++j) {
        int sum = 0;
        for (i = 0; i < n_proc; ++i) {
            sum += allocation[i][j];
        }
        available[j] = total[j] - sum;
    }

    puts("Loaded standard 5-process, 3-resource Banker's example.");
    puts("Total Resources = (10, 5, 7)");
}

static void show_state(void)
{
    int i, j;

    if (n_proc == 0) {
        puts("No system state loaded. Type 'load' first.");
        return;
    }

    puts("\nPID |  Allocation   |      Max      |     Need");
    puts("    |  A   B   C    |  A    B    C  |  A    B    C");
    puts("----+---------------+---------------+---------------");
    for (i = 0; i < n_proc; ++i) {
        printf("P%-2d | %2d  %2d  %2d    | %2d   %2d   %2d   | %2d   %2d   %2d\n",
               i,
               allocation[i][0], allocation[i][1], allocation[i][2],
               max_claim[i][0], max_claim[i][1], max_claim[i][2],
               need[i][0], need[i][1], need[i][2]);
    }
    puts("---------------------------------------------------------");
    printf("Available: A=%d, B=%d, C=%d\n\n",
           available[0], available[1], available[2]);
}

static int check_safety(int print_result)
{
    int work[MAX_R];
    int finish[MAX_P];
    int safe_seq[MAX_P];
    int seq_count = 0;
    int i, j, found, done;

    for (j = 0; j < m_res; ++j) {
        work[j] = available[j];
    }
    for (i = 0; i < n_proc; ++i) {
        finish[i] = 0;
    }

    do {
        found = 0;
        for (i = 0; i < n_proc; ++i) {
            if (!finish[i]) {
                int can_alloc = 1;
                for (j = 0; j < m_res; ++j) {
                    if (need[i][j] > work[j]) {
                        can_alloc = 0;
                        break;
                    }
                }
                if (can_alloc) {
                    for (j = 0; j < m_res; ++j) {
                        work[j] += allocation[i][j];
                    }
                    finish[i] = 1;
                    safe_seq[seq_count++] = i;
                    found = 1;
                }
            }
        }
    } while (found);

    done = (seq_count == n_proc);

    if (print_result) {
        if (done) {
            printf("System is in a SAFE state.\nSafe sequence: < ");
            for (i = 0; i < seq_count; ++i) {
                printf("P%d ", safe_seq[i]);
            }
            puts(">\n");
        } else {
            printf("System is in an UNSAFE state (no complete safe sequence).\n");
            printf("Processes unable to finish: ");
            for (i = 0; i < n_proc; ++i) {
                if (!finish[i]) printf("P%d ", i);
            }
            puts("\n");
        }
    }

    return done;
}

static void handle_request(int pid, int a, int b, int c)
{
    int req[MAX_R];
    int i, j;
    int need_ok = 1;
    int avail_ok = 1;

    if (n_proc == 0) {
        puts("No system state loaded. Type 'load' first.");
        return;
    }
    if (pid < 0 || pid >= n_proc) {
        puts("Error: Invalid PID.");
        return;
    }

    req[0] = a;
    req[1] = b;
    req[2] = c;

    for (j = 0; j < m_res; ++j) {
        if (req[j] < 0) {
            puts("Error: Resource request cannot be negative.");
            return;
        }
        if (req[j] > need[pid][j]) need_ok = 0;
        if (req[j] > available[j]) avail_ok = 0;
    }

    if (!need_ok) {
        printf("Error: Request by P%d exceeds its maximum claim (Need).\n", pid);
        return;
    }
    if (!avail_ok) {
        printf("Request by P%d must wait: not enough resources currently available.\n", pid);
        return;
    }

    /* Pretend to allocate */
    for (j = 0; j < m_res; ++j) {
        available[j] -= req[j];
        allocation[pid][j] += req[j];
        need[pid][j] -= req[j];
    }

    printf("Provisional allocation for P%d: (%d, %d, %d)\n", pid, a, b, c);
    if (check_safety(1)) {
        printf("Request by P%d GRANTED.\n\n", pid);
    } else {
        /* Rollback */
        for (j = 0; j < m_res; ++j) {
            available[j] += req[j];
            allocation[pid][j] -= req[j];
            need[pid][j] += req[j];
        }
        printf("Request by P%d DENIED (would lead to unsafe state).\n", pid);
        printf("Rolled back: P%d allocation unchanged.\n\n", pid);
    }
}

static void show_help(void)
{
    puts("Commands:");
    puts(" load                    - load standard 5-process, 3-resource example");
    puts(" show                    - display Available, Allocation, Max, Need");
    puts(" safe                    - check whether current state is safe");
    puts(" request(pid,a,b,c)      - request (a,b,c) for process pid");
    puts(" help                    - show commands");
    puts(" exit                    - quit");
}

int main(void)
{
    char line[INPUT_SIZE];
    int pid, a, b, c;
    int scanned, used;

    puts("Experiment 3.5 - Banker's Algorithm Simulation");
    show_help();

    for (;;) {
        printf("cmd>");
        if (fgets(line, sizeof(line), stdin) == NULL) break;
        line[strcspn(line, "\r\n")] = '\0';

        if (strcmp(line, "exit") == 0) {
            break;
        } else if (strcmp(line, "help") == 0) {
            show_help();
        } else if (strcmp(line, "load") == 0) {
            load_example();
        } else if (strcmp(line, "show") == 0) {
            show_state();
        } else if (strcmp(line, "safe") == 0) {
            if (n_proc > 0) check_safety(1);
            else puts("No system state loaded. Type 'load' first.");
        } else if (strncmp(line, "request", 7) == 0) {
            used = 0;
            scanned = sscanf(line, "request(%d,%d,%d,%d) %n", &pid, &a, &b, &c, &used);
            if (scanned == 4 && used > 0 && line[used] == '\0') {
                handle_request(pid, a, b, c);
            } else {
                puts("Usage: request(pid,a,b,c)");
                puts("Example: request(1,1,0,2)");
            }
        } else if (line[0] != '\0') {
            puts("Unknown command. Type help.");
        }
    }

    puts("Simulation finished.");
    return 0;
}
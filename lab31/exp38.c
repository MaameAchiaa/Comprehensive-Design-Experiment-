/* Experiment 3.8 - Comprehensive Process Management
   Creation + Priority/Time-Slice Scheduling + Cascade Termination */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PROC 40
#define INPUT_SIZE 160

typedef struct {
    int pid;
    int ppid;
    int priority;      /* 0 highest .. 8 lowest */
    int arrival;
    int service;
    int remaining;
    int start;
    int finish;
    int state;         /* 0 READY, 1 RUNNING, 2 DONE */
    int enqueued;
} PCB;

typedef struct Process {
    PCB pcb;
    int marked;
    struct Process *child;
    struct Process *sibling;
    struct Process *next;
} Process;

typedef struct {
    int pid;
    int arrival;
    int service;
    int priority;
    int start;
    int finish;
    int wait;
    int turnaround;
} Result;

static Process *root = NULL;
static Process *head = NULL;
static Process *tail = NULL;
static int total = 0;
static int time_slice = 2;

static Result results[MAX_PROC];
static int result_count = 0;
static int last_total_time = 0;
static double last_avg_wait = 0.0;
static double last_avg_turn = 0.0;

static Process *ready_q[9][MAX_PROC];
static int q_count[9];

static const char *state_str(int s)
{
    if (s == 0) return "READY";
    if (s == 1) return "RUNNING";
    if (s == 2) return "DONE";
    return "?";
}

static Process *find_process(int pid)
{
    Process *p;
    for (p = head; p != NULL; p = p->next) {
        if (p->pcb.pid == pid) return p;
    }
    return NULL;
}

static Process *new_process(int pid, int ppid, int priority,
                            int arrival, int service)
{
    Process *p;
    p = (Process *)malloc(sizeof(Process));
    if (p == NULL) return NULL;
    p->pcb.pid = pid;
    p->pcb.ppid = ppid;
    p->pcb.priority = priority;
    p->pcb.arrival = arrival;
    p->pcb.service = service;
    p->pcb.remaining = service;
    p->pcb.start = -1;
    p->pcb.finish = -1;
    p->pcb.state = 0;
    p->pcb.enqueued = 0;
    p->marked = 0;
    p->child = NULL;
    p->sibling = NULL;
    p->next = NULL;
    return p;
}

static void append_to_list(Process *p)
{
    if (tail == NULL) head = p;
    else tail->next = p;
    tail = p;
    total++;
}

static int createpc(int pid, int ppid, int priority,
                    int arrival, int service)
{
    Process *parent;
    Process *child;
    Process *last;

    if (pid <= 0 || ppid < 0 || priority < 0 || priority > 8 ||
        arrival < 0 || service <= 0) {
        puts("Error: invalid PID, PPID, priority, arrival, or service.");
        return -1;
    }
    if (find_process(pid) != NULL) {
        puts("Error: PID already exists.");
        return -1;
    }
    parent = find_process(ppid);
    if (parent == NULL) {
        puts("Error: parent PID does not exist.");
        return -1;
    }

    child = new_process(pid, ppid, priority, arrival, service);
    if (child == NULL) {
        puts("Error: cannot allocate a PCB.");
        return -1;
    }

    if (parent->child == NULL) {
        parent->child = child;
    } else {
        last = parent->child;
        while (last->sibling != NULL) last = last->sibling;
        last->sibling = child;
    }
    append_to_list(child);
    printf("Created PID=%d, PPID=%d, prio=%d, arrival=%d, service=%d\n",
           pid, ppid, priority, arrival, service);
    return 0;
}

static int mark_subtree(Process *p)
{
    Process *c;
    int count;
    count = 1;
    if (p == NULL) return 0;
    p->marked = 1;
    for (c = p->child; c != NULL; c = c->sibling) {
        count += mark_subtree(c);
    }
    return count;
}

static int terminatepc(int pid)
{
    Process *target;
    Process *parent;
    Process *p;
    Process *prev;
    Process *next;
    Process *s;
    int count;

    target = find_process(pid);
    if (target == NULL) {
        puts("Error: PID does not exist.");
        return -1;
    }

    parent = find_process(target->pcb.ppid);
    count = mark_subtree(target);

    if (target == root) {
        root = NULL;
    } else if (parent != NULL) {
        if (parent->child == target) {
            parent->child = target->sibling;
        } else {
            s = parent->child;
            while (s != NULL && s->sibling != target) {
                s = s->sibling;
            }
            if (s != NULL) s->sibling = target->sibling;
        }
    }

    prev = NULL;
    p = head;
    while (p != NULL) {
        next = p->next;
        if (p->marked) {
            if (prev == NULL) head = next;
            else prev->next = next;
            if (tail == p) tail = prev;
            free(p);
            total--;
        } else {
            prev = p;
        }
        p = next;
    }

    printf("Terminated %d process(es) rooted at PID=%d\n", count, pid);
    return 0;
}

static void setprio(int pid, int priority)
{
    Process *p;
    if (priority < 0 || priority > 8) {
        puts("Error: priority must be 0..8.");
        return;
    }
    p = find_process(pid);
    if (p == NULL) {
        puts("Error: PID does not exist.");
        return;
    }
    p->pcb.priority = priority;
    printf("Set PID=%d priority=%d\n", pid, priority);
}

static void setarrival(int pid, int arrival)
{
    Process *p;
    if (arrival < 0) {
        puts("Error: arrival must be >= 0.");
        return;
    }
    p = find_process(pid);
    if (p == NULL) {
        puts("Error: PID does not exist.");
        return;
    }
    p->pcb.arrival = arrival;
    printf("Set PID=%d arrival=%d\n", pid, arrival);
}

static void setslice(int s)
{
    if (s <= 0) {
        puts("Error: time slice must be positive.");
        return;
    }
    time_slice = s;
    printf("Set time slice=%d\n", time_slice);
}

static void showdetail(void)
{
    Process *p;
    Process *c;

    puts("\nPID PPID PRIO ARR SERV STATE   CHILDREN");
    puts("------------------------------------------------");
    for (p = head; p != NULL; p = p->next) {
        printf("%-3d %-4d %-4d %-3d %-4d %-7s ",
               p->pcb.pid, p->pcb.ppid, p->pcb.priority,
               p->pcb.arrival, p->pcb.service,
               state_str(p->pcb.state));
        if (p->child == NULL) {
            printf("(none)");
        } else {
            for (c = p->child; c != NULL; c = c->sibling) {
                printf("%d(prio%d) ", c->pcb.pid, c->pcb.priority);
            }
        }
        putchar('\n');
    }
    printf("Total processes (including root): %d\n\n", total);
}

static int show_subtree(const Process *p, int depth)
{
    const Process *c;
    int i;
    int levels;
    int child_levels;

    if (p == NULL) return depth;

    for (i = 0; i < depth; ++i) printf("  ");
    printf("%d (PPID=%d, prio=%d, arr=%d, serv=%d)\n",
           p->pcb.pid, p->pcb.ppid, p->pcb.priority,
           p->pcb.arrival, p->pcb.service);

    levels = depth + 1;
    for (c = p->child; c != NULL; c = c->sibling) {
        child_levels = show_subtree(c, depth + 1);
        if (child_levels > levels) levels = child_levels;
    }
    return levels;
}

static void showtree(void)
{
    int levels;
    puts("\nPROCESS TREE");
    if (root == NULL) {
        puts("Tree is empty.");
        puts("");
        return;
    }
    levels = show_subtree(root, 0);
    printf("Tree levels (root is level 1): %d\n\n", levels);
}

static void save_results(void)
{
    FILE *fp;
    int i;
    fp = fopen("result.txt", "w");
    if (fp == NULL) {
        puts("Error: cannot open result.txt for writing.");
        return;
    }
    fprintf(fp, "Experiment 3.8 - Process Management Results\n");
    fprintf(fp, "Time slice: %d\n", time_slice);
    fprintf(fp, "Processes in system: %d\n", total);
    fprintf(fp, "PID ARR SERV PRIO START FINISH WAIT TURN\n");
    for (i = 0; i < result_count; ++i) {
        fprintf(fp, "%-4d %-4d %-5d %-5d %-6d %-7d %-5d %-5d\n",
                results[i].pid, results[i].arrival, results[i].service,
                results[i].priority, results[i].start, results[i].finish,
                results[i].wait, results[i].turnaround);
    }
    fprintf(fp, "Processes scheduled: %d\n", result_count);
    fprintf(fp, "Total time: %d\n", last_total_time);
    fprintf(fp, "Average waiting time: %.2f\n", last_avg_wait);
    fprintf(fp, "Average turnaround time: %.2f\n", last_avg_turn);
    fclose(fp);
    puts("Results saved to result.txt.");
}

static void schedule(void)
{
    Process *p;
    Process *pr;
    Result *r;
    int i;
    int active_count;
    int completed;
    int current;
    int min_arr;
    int pidx;
    int quantum;
    int prio;
    int wait_sum;
    int turn_sum;

    for (p = head; p != NULL; p = p->next) {
        p->pcb.remaining = p->pcb.service;
        p->pcb.start = -1;
        p->pcb.finish = -1;
        p->pcb.state = 0;
        p->pcb.enqueued = 0;
        p->marked = 0;
    }
    for (i = 0; i < 9; ++i) q_count[i] = 0;
    result_count = 0;
    last_total_time = 0;
    last_avg_wait = 0.0;
    last_avg_turn = 0.0;

    active_count = 0;
    for (p = head; p != NULL; p = p->next) {
        if (p->pcb.service > 0) active_count++;
    }
    if (active_count == 0) {
        puts("No processes to schedule.");
        return;
    }

    current = 0;
    completed = 0;

    while (completed < active_count) {
        for (p = head; p != NULL; p = p->next) {
            if (p->pcb.state != 2 && p->pcb.enqueued == 0 &&
                p->pcb.arrival <= current) {
                prio = p->pcb.priority;
                if (prio < 0) prio = 0;
                if (prio > 8) prio = 8;
                if (q_count[prio] < MAX_PROC) {
                    ready_q[prio][q_count[prio]] = p;
                    q_count[prio]++;
                    p->pcb.enqueued = 1;
                }
            }
        }

        pidx = -1;
        for (i = 0; i < 9; ++i) {
            if (q_count[i] > 0) { pidx = i; break; }
        }
        if (pidx == -1) {
            min_arr = -1;
            for (p = head; p != NULL; p = p->next) {
                if (p->pcb.state != 2 && p->pcb.arrival > current) {
                    if (min_arr == -1 || p->pcb.arrival < min_arr)
                        min_arr = p->pcb.arrival;
                }
            }
            if (min_arr == -1) break;
            current = min_arr;
            continue;
        }

        pr = ready_q[pidx][0];
        for (i = 1; i < q_count[pidx]; ++i) {
            ready_q[pidx][i - 1] = ready_q[pidx][i];
        }
        q_count[pidx]--;
        pr->pcb.enqueued = 0;

        if (pr->pcb.start == -1) pr->pcb.start = current;
        pr->pcb.state = 1;

        quantum = time_slice;
        if (quantum <= 0) quantum = 1;
        if (quantum > pr->pcb.remaining) quantum = pr->pcb.remaining;
        if (quantum <= 0) quantum = 1;

        pr->pcb.remaining -= quantum;
        current += quantum;

        if (pr->pcb.remaining <= 0) {
            pr->pcb.remaining = 0;
            pr->pcb.finish = current;
            pr->pcb.state = 2;
            completed++;

            r = &results[result_count];
            r->pid = pr->pcb.pid;
            r->arrival = pr->pcb.arrival;
            r->service = pr->pcb.service;
            r->priority = pr->pcb.priority;
            r->start = pr->pcb.start;
            r->finish = pr->pcb.finish;
            r->turnaround = r->finish - r->arrival;
            r->wait = r->turnaround - r->service;
            result_count++;
        } else {
            pr->pcb.state = 0;
            for (p = head; p != NULL; p = p->next) {
                if (p->pcb.state != 2 && p->pcb.enqueued == 0 &&
                    p->pcb.arrival <= current) {
                    prio = p->pcb.priority;
                    if (prio < 0) prio = 0;
                    if (prio > 8) prio = 8;
                    if (q_count[prio] < MAX_PROC) {
                        ready_q[prio][q_count[prio]] = p;
                        q_count[prio]++;
                        p->pcb.enqueued = 1;
                    }
                }
            }
            prio = pr->pcb.priority;
            if (prio < 0) prio = 0;
            if (prio > 8) prio = 8;
            if (q_count[prio] < MAX_PROC) {
                ready_q[prio][q_count[prio]] = pr;
                q_count[prio]++;
                pr->pcb.enqueued = 1;
            }
        }
    }

    last_total_time = current;
    wait_sum = 0;
    turn_sum = 0;
    for (i = 0; i < result_count; ++i) {
        wait_sum += results[i].wait;
        turn_sum += results[i].turnaround;
    }
    if (result_count > 0) {
        last_avg_wait = (double)wait_sum / (double)result_count;
        last_avg_turn = (double)turn_sum / (double)result_count;
    }

    printf("\n--- Scheduling Run (time slice=%d) ---\n", time_slice);
    puts("PID  ARR  SERV  PRIO  START  FINISH  WAIT  TURN");
    puts("------------------------------------------------");
    for (i = 0; i < result_count; ++i) {
        printf("%-4d %-4d %-5d %-5d %-6d %-7d %-5d %-5d\n",
               results[i].pid, results[i].arrival, results[i].service,
               results[i].priority, results[i].start, results[i].finish,
               results[i].wait, results[i].turnaround);
    }
    puts("------------------------------------------------");
    printf("Processes scheduled: %d\n", result_count);
    printf("Total time: %d\n", last_total_time);
    printf("Average waiting time: %.2f\n", last_avg_wait);
    printf("Average turnaround time: %.2f\n\n", last_avg_turn);

    save_results();
}

static void show_help(void)
{
    puts("Commands:");
    puts(" createpc(pid,ppid,prio,arrival,service) - create process");
    puts(" terminatepc(pid)      - terminate process and descendants");
    puts(" setprio(pid,prio)     - change priority (0..8)");
    puts(" setarrival(pid,arr)   - change arrival time");
    puts(" setslice(n)           - set time slice");
    puts(" schedule              - run priority + time-slice scheduling");
    puts(" showdetail            - show PCBs and children");
    puts(" showtree              - show process tree");
    puts(" save                  - save scheduling results to result.txt");
    puts(" help                  - show commands");
    puts(" exit                  - quit");
}

int main(void)
{
    char line[INPUT_SIZE];
    int pid, ppid, prio, arrival, service;
    int scanned, used;
    int slice;

    root = new_process(0, -1, 0, 0, 1);
    if (root == NULL) {
        puts("Error: cannot create root PCB.");
        return 1;
    }
    append_to_list(root);

    puts("Experiment 3.8 - Comprehensive Process Management");
    puts("Root process: PID 0 (arrival=0, service=1, priority=0)");
    show_help();

    for (;;) {
        printf("cmd>");
        if (fgets(line, sizeof(line), stdin) == NULL) break;
        line[strcspn(line, "\r\n")] = '\0';

        if (strcmp(line, "exit") == 0) {
            break;
        } else if (strcmp(line, "help") == 0) {
            show_help();
        } else if (strcmp(line, "showdetail") == 0) {
            showdetail();
        } else if (strcmp(line, "showtree") == 0) {
            showtree();
        } else if (strcmp(line, "schedule") == 0) {
            schedule();
        } else if (strcmp(line, "save") == 0) {
            save_results();
        } else if (strncmp(line, "createpc", 8) == 0) {
            used = 0;
            scanned = sscanf(line, "createpc(%d,%d,%d,%d,%d) %n",
                             &pid, &ppid, &prio, &arrival, &service, &used);
            if (scanned == 5 && used > 0 && line[used] == '\0') {
                createpc(pid, ppid, prio, arrival, service);
            } else {
                puts("Usage: createpc(pid,ppid,prio,arrival,service)");
            }
        } else if (strncmp(line, "terminatepc", 11) == 0) {
            used = 0;
            scanned = sscanf(line, "terminatepc(%d) %n", &pid, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                terminatepc(pid);
            } else {
                puts("Usage: terminatepc(pid)");
            }
        } else if (strncmp(line, "setprio", 7) == 0) {
            used = 0;
            scanned = sscanf(line, "setprio(%d,%d) %n", &pid, &prio, &used);
            if (scanned == 2 && used > 0 && line[used] == '\0') {
                setprio(pid, prio);
            } else {
                puts("Usage: setprio(pid,prio)");
            }
        } else if (strncmp(line, "setarrival", 10) == 0) {
            used = 0;
            scanned = sscanf(line, "setarrival(%d,%d) %n",
                             &pid, &arrival, &used);
            if (scanned == 2 && used > 0 && line[used] == '\0') {
                setarrival(pid, arrival);
            } else {
                puts("Usage: setarrival(pid,arrival)");
            }
        } else if (strncmp(line, "setslice", 8) == 0) {
            used = 0;
            scanned = sscanf(line, "setslice(%d) %n", &slice, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                setslice(slice);
            } else {
                puts("Usage: setslice(n)");
            }
        } else if (line[0] != '\0') {
            puts("Unknown command. Type help.");
        }
    }

    puts("Simulation finished.");
    return 0;
}
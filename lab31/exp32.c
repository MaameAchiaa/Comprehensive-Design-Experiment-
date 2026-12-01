/* Experiment 3.2 - Process Termination Simulation */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define INPUT_SIZE 128

typedef struct {
    int pid;
    int ppid;
    int priority;
    char state[8];
} PCB;

typedef struct Process {
    PCB pcb;
    int marked;             /* Used for termination sweep */
    struct Process *child;
    struct Process *sibling;
    struct Process *next;
} Process;

static Process *root = NULL;
static Process *head = NULL;
static Process *tail = NULL;
static int total = 0;

static Process *find_process(int pid) {
    Process *p;
    for (p = head; p != NULL; p = p->next) {
        if (p->pcb.pid == pid) return p;
    }
    return NULL;
}

static Process *new_process(int pid, int ppid, int priority) {
    Process *p = (Process *)malloc(sizeof(Process));
    if (p == NULL) return NULL;
    p->pcb.pid = pid;
    p->pcb.ppid = ppid;
    p->pcb.priority = priority;
    strcpy(p->pcb.state, "READY");
    p->marked = 0;
    p->child = NULL;
    p->sibling = NULL;
    p->next = NULL;
    return p;
}

static void append_to_list(Process *p) {
    if (tail == NULL) head = p;
    else tail->next = p;
    tail = p;
    ++total;
}

static int createpc(int pid, int ppid, int priority) {
    Process *parent;
    Process *child;
    Process *last;

    if (pid <= 0 || ppid < 0 || priority < 0) {
        puts("Error: invalid PID, parent PID, or priority.");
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

    child = new_process(pid, ppid, priority);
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
    printf("Created PID=%d, PPID=%d, priority=%d\n", pid, ppid, priority);
    return 0;
}

/* Recursively mark a process and all its descendants for deletion */
static int mark_subtree(Process *p) {
    Process *c;
    int count = 1;
    if (p == NULL) return 0;
    p->marked = 1;
    for (c = p->child; c != NULL; c = c->sibling) {
        count += mark_subtree(c);
    }
    return count;
}

static int terminatepc(int pid) {
    Process *target = find_process(pid);
    Process *parent;
    Process *p, *prev, *next;
    int count;

    if (target == NULL) {
        puts("Error: PID does not exist.");
        return -1;
    }

    parent = find_process(target->pcb.ppid);

    /* 1. Mark all nodes in the subtree */
    count = mark_subtree(target);

    /* 2. Detach the subtree from the main tree */
    if (target == root) {
        root = NULL;
    } else if (parent != NULL) {
        if (parent->child == target) {
            parent->child = target->sibling;
        } else {
            Process *s = parent->child;
            while (s != NULL && s->sibling != target) {
                s = s->sibling;
            }
            if (s != NULL) {
                s->sibling = target->sibling;
            }
        }
    }

    /* 3. Sweep the global list: remove and free all marked processes */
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

static void showdetail(void) {
    Process *p;
    Process *c;
    puts("\nPID  PPID  PRIO  STATE    CHILDREN");
    puts("-----------------------------------");
    for (p = head; p != NULL; p = p->next) {
        printf("%-4d %-5d %-5d %-8s ", p->pcb.pid, p->pcb.ppid, p->pcb.priority, p->pcb.state);
        if (p->child == NULL) printf("(none)");
        for (c = p->child; c != NULL; c = c->sibling) {
            printf("%d(prio%d) ", c->pcb.pid, c->pcb.priority);
        }
        putchar('\n');
    }
    printf("Total processes (including root): %d\n\n", total);
}

static int show_subtree(const Process *p, int depth) {
    const Process *c;
    int i;
    int levels;
    int child_levels;

    if (p == NULL) return depth;

    for (i = 0; i < depth; ++i) printf("  ");
    printf("%d (PPID=%d, prio=%d)\n", p->pcb.pid, p->pcb.ppid, p->pcb.priority);
    
    levels = depth + 1;
    for (c = p->child; c != NULL; c = c->sibling) {
        child_levels = show_subtree(c, depth + 1);
        if (child_levels > levels) levels = child_levels;
    }
    return levels;
}

static void showtree(void) {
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

static void showhelp(void) {
    puts("Commands:");
    puts(" createpc(pid,ppid,priority) - create a child process");
    puts(" terminatepc(pid)            - terminate a process and descendants");
    puts(" showdetail                  - show PCBs and children");
    puts(" showtree                    - show process hierarchy");
    puts(" help                        - show commands");
    puts(" exit                        - quit");
}

int main(void) {
    char line[INPUT_SIZE];
    int pid, ppid, priority;
    int scanned, used;
    Process *p, *next;

    root = new_process(0, -1, 0);
    if (root == NULL) {
        puts("Error: cannot create root PCB.");
        return 1;
    }
    append_to_list(root);

    puts("Experiment 3.2 - Process Termination Simulation");
    puts("Root process: PID 0");
    showhelp();

    for (;;) {
        printf("cmd>");
        if (fgets(line, sizeof(line), stdin) == NULL) break;
        line[strcspn(line, "\r\n")] = '\0';

        if (strcmp(line, "exit") == 0) {
            break;
        } else if (strcmp(line, "showdetail") == 0) {
            showdetail();
        } else if (strcmp(line, "showtree") == 0) {
            showtree();
        } else if (strcmp(line, "help") == 0) {
            showhelp();
        } else if (strncmp(line, "createpc", 8) == 0) {
            used = 0;
            scanned = sscanf(line, "createpc(%d,%d,%d) %n", &pid, &ppid, &priority, &used);
            if (scanned == 3 && used > 0 && line[used] == '\0') {
                createpc(pid, ppid, priority);
            } else {
                puts("Usage: createpc(pid,ppid,priority)");
            }
        } else if (strncmp(line, "terminatepc", 11) == 0) {
            used = 0;
            scanned = sscanf(line, "terminatepc(%d) %n", &pid, &used);
            if (scanned == 1 && used > 0 && line[used] == '\0') {
                terminatepc(pid);
            } else {
                puts("Usage: terminatepc(pid)");
            }
        } else if (line[0] != '\0') {
            puts("Unknown command. Type help.");
        }
    }

    /* Final cleanup */
    p = head;
    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
    puts("Simulation finished.");
    return 0;
}
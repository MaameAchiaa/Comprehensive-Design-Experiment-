
/* Experiment 3.1 - Process Creation Simulation
 * ANSI C (C89), compatible with Open Watcom DOS compiler.
 * This is a simulation: no real OS processes are created.
 */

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
    struct Process *child;    /* First child in process tree */
    struct Process *sibling;  /* Next child of same parent */
    struct Process *next;     /* Next PCB in global process list */
} Process;

static Process *root = NULL;
static Process *head = NULL;
static Process *tail = NULL;
static int total = 0;

static Process *find_process(int pid)
{
    Process *p;
    for (p = head; p != NULL; p = p->next) {
        if (p->pcb.pid == pid) return p;
    }
    return NULL;
}

static Process *new_process(int pid, int ppid, int priority)
{
    Process *p = (Process *)malloc(sizeof(Process));
    if (p == NULL) return NULL;

    p->pcb.pid = pid;
    p->pcb.ppid = ppid;
    p->pcb.priority = priority;
    strcpy(p->pcb.state, "READY");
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
    ++total;
}

/* Create a PCB, insert it into the tree and the global PCB list. */
static int createpc(int pid, int ppid, int priority)
{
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
    printf("Created PID=%d, PPID=%d, priority=%d\n",
           pid, ppid, priority);
    return 0;
}

/* Print every PCB and its direct children. */
static void showdetail(void)
{
    Process *p;
    Process *c;

    puts("\nPID  PPID  PRIO  STATE   CHILDREN");
    puts("-----------------------------------------");
    for (p = head; p != NULL; p = p->next) {
        printf("%-4d %-5d %-5d %-7s ", p->pcb.pid,
               p->pcb.ppid, p->pcb.priority, p->pcb.state);
        if (p->child == NULL) printf("(none)");
        for (c = p->child; c != NULL; c = c->sibling) {
            printf("%d(prio%d) ", c->pcb.pid, c->pcb.priority);
        }
        putchar('\n');
    }
    printf("Total processes (including root): %d\n\n", total);
}

/* Print process hierarchy and return its deepest level. */
static int show_subtree(const Process *p, int depth)
{
    const Process *c;
    int i;
    int levels;
    int child_levels;

    for (i = 0; i < depth; ++i) printf("  ");
    printf("PID %d (PPID=%d, prio=%d)\n",
           p->pcb.pid, p->pcb.ppid, p->pcb.priority);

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
    levels = show_subtree(root, 0);
    printf("Tree levels (root is level 1): %d\n\n", levels);
}

static void showhelp(void)
{
    puts("Commands:");
    puts("  createpc(pid,ppid,priority) - create a child process");
    puts("  showdetail                 - show PCBs and children");
    puts("  showtree                   - show process hierarchy");
    puts("  help                       - show commands");
    puts("  exit                       - quit");
}

int main(void)
{
    char line[INPUT_SIZE];
    int pid;
    int ppid;
    int priority;
    int scanned;
    int used;
    Process *p;
    Process *next;

    root = new_process(0, -1, 0);
    if (root == NULL) {
        puts("Error: cannot create root PCB.");
        return 1;
    }
    append_to_list(root);

    puts("Experiment 3.1 - Process Creation Simulation");
    puts("Root process: PID 0");
    showhelp();

    for (;;) {
        printf("cmd> ");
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
            scanned = sscanf(line, "createpc(%d,%d,%d) %n",
                             &pid, &ppid, &priority, &used);
            if (scanned == 3 && used > 0 && line[used] == '\0') {
                createpc(pid, ppid, priority);
            } else {
                puts("Usage: createpc(pid,ppid,priority)");
                puts("Example: createpc(1,0,2)");
            }
        } else if (line[0] != '\0') {
            puts("Unknown command. Type help.");
        }
    }

    p = head;
    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
    puts("Simulation finished.");
    return 0;
}

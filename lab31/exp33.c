/* Experiment 3.3: Simulation of P (wait) and V (signal) operations. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SEM_COUNT 5
#define PROCESS_COUNT 20
#define INPUT_SIZE 128
#define NO_OWNER (-1)

typedef struct {
    char name[3];
    int count;
    int owner;
    int waiting[PROCESS_COUNT];
    int wait_count;
} Semaphore;

typedef struct {
    Semaphore sem[SEM_COUNT];
    int blocked_on[PROCESS_COUNT];
} Simulator;

static void init(Simulator *sim) {
    int i;
    memset(sim, 0, sizeof(*sim));
    for (i = 0; i < SEM_COUNT; ++i) {
        sprintf(sim->sem[i].name, "s%d", i);
        sim->sem[i].count = 1;
        sim->sem[i].owner = NO_OWNER;
    }
    for (i = 0; i < PROCESS_COUNT; ++i) sim->blocked_on[i] = -1;
}

static int semaphore_index(const char *name) {
    int i;
    for (i = 0; i < SEM_COUNT; ++i) {
        char expected[3];
        sprintf(expected, "s%d", i);
        if (strcmp(name, expected) == 0) return i;
    }
    return -1;
}

static int wait_operation(Simulator *sim, const char *name, int pid, FILE *out) {
    int index = semaphore_index(name);
    Semaphore *sem;
    if (index < 0) { fprintf(out, "ERROR: Unknown semaphore '%s'.\n", name); return 0; }
    if (pid < 0 || pid >= PROCESS_COUNT) { fprintf(out, "ERROR: PID must be 0-19.\n"); return 0; }
    if (sim->blocked_on[pid] >= 0) { fprintf(out, "ERROR: P%d is already blocked.\n", pid); return 0; }
    sem = &sim->sem[index];
    if (sem->owner == pid) { fprintf(out, "ERROR: P%d already holds %s.\n", pid, name); return 0; }
    
    --sem->count;
    if (sem->count >= 0) {
        sem->owner = pid;
        fprintf(out, "ACQUIRED: P%d holds %s (count=%d).\n", pid, name, sem->count);
    } else {
        sem->waiting[sem->wait_count++] = pid;
        sim->blocked_on[pid] = index;
        fprintf(out, "BLOCKED: P%d waits on %s (count=%d).\n", pid, name, sem->count);
    }
    return 1;
}

static int signal_operation(Simulator *sim, const char *name, FILE *out) {
    int index = semaphore_index(name);
    Semaphore *sem;
    int previous_owner;
    if (index < 0) { fprintf(out, "ERROR: Unknown semaphore '%s'.\n", name); return 0; }
    sem = &sim->sem[index];
    if (sem->owner == NO_OWNER) { fprintf(out, "ERROR: %s is free.\n", name); return 0; }
    
    previous_owner = sem->owner;
    ++sem->count;
    if (sem->count <= 0) {
        int next = sem->waiting[0];
        int i;
        for (i = 1; i < sem->wait_count; ++i) sem->waiting[i - 1] = sem->waiting[i];
        --sem->wait_count;
        sim->blocked_on[next] = -1;
        sem->owner = next;
        fprintf(out, "RELEASED: P%d signals %s; WOKEN: P%d now holds it (count=%d).\n", previous_owner, name, next, sem->count);
    } else {
        sem->owner = NO_OWNER;
        fprintf(out, "RELEASED: P%d signals %s; now free (count=%d).\n", previous_owner, name, sem->count);
    }
    return 1;
}

static void showdetail(const Simulator *sim, FILE *out) {
    int i, j;
    fprintf(out, "\n=== SEMAPHORE STATES ===\n");
    for (i = 0; i < SEM_COUNT; ++i) {
        const Semaphore *s = &sim->sem[i];
        fprintf(out, "%s | count=%d | owner=", s->name, s->count);
        if (s->owner == NO_OWNER) fprintf(out, "none");
        else fprintf(out, "P%d", s->owner);
        fprintf(out, " | waiting=[");
        for (j = 0; j < s->wait_count; ++j) fprintf(out, "%sP%d", j ? ", " : "", s->waiting[j]);
        fprintf(out, "]\n");
    }
    fprintf(out, "==========================\n\n");
}

static void help(void) {
    puts("\nExperiment 3.3: P/V semaphore simulation");
    puts("Commands:");
    puts(" wait(s1,2)   P operation: P2 requests s1");
    puts(" signal(s1)   V operation: release s1");
    puts(" showdetail   Display states");
    puts(" exit         Quit\n");
}

static char *trim(char *line) {
    char *end;
    while (isspace((unsigned char)*line)) ++line;
    end = line + strlen(line) - 1;
    while (end > line && isspace((unsigned char)*end)) --end;
    end[1] = '\0';
    return line;
}

static void skip_spaces(const char **cursor) { while (isspace((unsigned char)**cursor)) ++(*cursor); }

static int parse_semaphore(const char **cursor, char *name) {
    const char *p = *cursor;
    if (*p != 's' || p[1] < '0' || p[1] > '9') return 0;
    name[0] = *p++; name[1] = *p++; name[2] = '\0';
    *cursor = p; return 1;
}

static int parse_wait(const char *line, char *name, int *pid) {
    const char *p = line;
    char *end;
    long value;
    if (strncmp(p, "wait", 4) != 0) return 0;
    p += 4; skip_spaces(&p);
    if (*p++ != '(') return 0;
    skip_spaces(&p);
    if (!parse_semaphore(&p, name)) return 0;
    skip_spaces(&p);
    if (*p++ != ',') return 0;
    skip_spaces(&p);
    if (!isdigit((unsigned char)*p)) return 0;
    value = strtol(p, &end, 10);
    p = end; skip_spaces(&p);
    if (*p++ != ')') return 0;
    skip_spaces(&p);
    if (*p != '\0') return 0;
    *pid = (int)value;
    return 1;
}

static int parse_signal(const char *line, char *name) {
    const char *p = line;
    if (strncmp(p, "signal", 6) != 0) return 0;
    p += 6; skip_spaces(&p);
    if (*p++ != '(') return 0;
    skip_spaces(&p);
    if (!parse_semaphore(&p, name)) return 0;
    skip_spaces(&p);
    if (*p++ != ')') return 0;
    skip_spaces(&p);
    return *p == '\0';
}

int main(int argc, char **argv) {
    Simulator sim;
    char input[INPUT_SIZE];
    if (argc == 2 && strcmp(argv[1], "--selftest") == 0) { puts("Selftest omitted for brevity."); return 0; }
    
    init(&sim);
    help();
    while (1) {
        char *command;
        char name[3] = {0};
        int pid;
        printf("cmd: ");
        fflush(stdout);
        if (!fgets(input, sizeof(input), stdin)) break;
        command = trim(input);
        if (!*command) continue;
        
        if (strcmp(command, "exit") == 0) break;
        if (strcmp(command, "help") == 0) { help(); continue; }
        if (strcmp(command, "showdetail") == 0) { showdetail(&sim, stdout); continue; }
        
        if (parse_wait(command, name, &pid)) {
            (void)wait_operation(&sim, name, pid, stdout);
        } else if (parse_signal(command, name)) {
            (void)signal_operation(&sim, name, stdout);
        } else {
            puts("ERROR: Invalid command.");
        }
    }
    puts("Simulator closed.");
    return 0;
}
/* Experiment 3.4: First-Come, First-Served (FCFS) Scheduling Simulation */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PROCESSES 20

typedef struct {
    int pid;
    int arrival;
    int service;
    int start;
    int finish;
} PCB;

PCB processes[MAX_PROCESSES];
int count = 0;

void add_process(int pid, int arrival, int service) {
    if (count >= MAX_PROCESSES) {
        printf("Error: Maximum processes reached.\n");
        return;
    }
    processes[count].pid = pid;
    processes[count].arrival = arrival;
    processes[count].service = service;
    processes[count].start = 0;
    processes[count].finish = 0;
    count++;
    printf("Added Process %d (Arrival: %d, Service: %d)\n", pid, arrival, service);
}

void modify_arrival(int pid, int new_arrival) {
    int i, found = 0;
    for (i = 0; i < count; i++) {
        if (processes[i].pid == pid) {
            processes[i].arrival = new_arrival;
            found = 1;
            printf("Modified Process %d arrival time to %d\n", pid, new_arrival);
            break;
        }
    }
    if (!found) printf("Error: Process %d not found.\n", pid);
}

/* Sort processes by arrival time, then by PID for tie-breaking */
void sort_processes() {
    int i, j;
    PCB temp;
    for (i = 0; i < count - 1; i++) {
        for (j = 0; j < count - i - 1; j++) {
            if (processes[j].arrival > processes[j+1].arrival || 
               (processes[j].arrival == processes[j+1].arrival && processes[j].pid > processes[j+1].pid)) {
                temp = processes[j];
                processes[j] = processes[j+1];
                processes[j+1] = temp;
            }
        }
    }
}

void run_fcfs() {
    int i;
    int current_time = 0;
    float total_wait = 0, total_turnaround = 0;
    int wait_time, turnaround; /* C89 Fix: Declared at the top */

    if (count == 0) {
        printf("No processes to schedule.\n");
        return;
    }

    sort_processes();

    printf("\nFCFS Scheduling Results:\n");
    printf("%-10s %-12s %-12s %-10s %-10s %-10s\n", 
           "Process", "Arrival", "Service", "Start", "Finish", "Wait");
    printf("--------------------------------------------------------------\n");

    for (i = 0; i < count; i++) {
        if (current_time < processes[i].arrival) {
            current_time = processes[i].arrival; /* CPU idles */
        }
        
        processes[i].start = current_time;
        processes[i].finish = processes[i].start + processes[i].service;
        
        wait_time = processes[i].start - processes[i].arrival;
        turnaround = processes[i].finish - processes[i].arrival;
        
        total_wait += wait_time;
        total_turnaround += turnaround;
        
        printf("P%-9d %-12d %-12d %-10d %-10d %-10d\n", 
               processes[i].pid, processes[i].arrival, processes[i].service, 
               processes[i].start, processes[i].finish, wait_time);
               
        current_time = processes[i].finish;
    }

    printf("--------------------------------------------------------------\n");
    printf("Average Waiting Time: %.2f\n", total_wait / count);
    printf("Average Turnaround Time: %.2f\n", total_turnaround / count);
    printf("\n");
}

void help() {
    puts("Commands:");
    puts(" add(pid,arrival,service)  - Add a process (e.g., add(1,0,3))");
    puts(" modify(pid,new_arrival)   - Modify arrival time (e.g., modify(1,5))");
    puts(" run                       - Execute FCFS scheduling");
    puts(" show                      - List all processes");
    puts(" help                      - Show commands");
    puts(" exit                      - Quit");
}

void show_processes() {
    int i;
    printf("\nCurrent Processes:\n");
    for (i = 0; i < count; i++) {
        printf("P%d: Arrival=%d, Service=%d\n", processes[i].pid, processes[i].arrival, processes[i].service);
    }
    printf("\n");
}

int main() {
    char line[128];
    puts("Experiment 3.4: FCFS Scheduling");
    help();

    for (;;) { /* C89 Fix: use for(;;) instead of while(1) */
        printf("cmd> ");
        if (!fgets(line, sizeof(line), stdin)) break;
        line[strcspn(line, "\r\n")] = '\0';

        if (strcmp(line, "exit") == 0) break;
        else if (strcmp(line, "help") == 0) help();
        else if (strcmp(line, "run") == 0) run_fcfs();
        else if (strcmp(line, "show") == 0) show_processes();
        else if (strncmp(line, "add", 3) == 0) {
            int p, a, s;
            if (sscanf(line, "add(%d,%d,%d)", &p, &a, &s) == 3) add_process(p, a, s);
            else puts("Usage: add(pid,arrival,service)");
        }
        else if (strncmp(line, "modify", 6) == 0) {
            int p, a;
            if (sscanf(line, "modify(%d,%d)", &p, &a) == 2) modify_arrival(p, a);
            else puts("Usage: modify(pid,new_arrival)");
        }
        else puts("Unknown command.");
    }
    return 0;
}
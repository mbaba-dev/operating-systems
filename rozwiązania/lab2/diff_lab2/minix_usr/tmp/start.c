#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <lib.h>
#include <fcntl.h>


void work_loop() {
    while (1) {
    }
}

int main(int argc, char *argv[]) {
    int i, pid;
    int n_int, n_comp, n_io;
    FILE *fp;

    if (argc != 4) {
        printf("Usage: %s <inter> <comp> <io>\n", argv[0]);
        return 1;
    }

    n_int = atoi(argv[1]);
    n_comp = atoi(argv[2]);
    n_io = atoi(argv[3]);

    fp = fopen("/tmp/pid_list.txt", "w");
    if (fp == NULL) {
        perror("Nie mozna otworzyc pliku /tmp/pid_list.txt");
        return 1;
    }

    printf("Starting test...\n");

    for (i = 0; i < n_int; i++) {
        if ((pid = fork()) == 0) {
            changegroup(getpid(), 0);
            work_loop();
        }
        fprintf(fp, "%d 0\n", pid); 
        printf("Start PID %d [Interactive]\n", pid);
    }

    for (i = 0; i < n_comp; i++) {
        if ((pid = fork()) == 0) {
            changegroup(getpid(), 1);
            work_loop();
        }
        fprintf(fp, "%d 1\n", pid);
        printf("Start PID %d [Computational]\n", pid);
    }

    for (i = 0; i < n_io; i++) {
        if ((pid = fork()) == 0) {
            changegroup(getpid(), 2);
            work_loop();
        }
        fprintf(fp, "%d 2\n", pid);
        printf("Start PID %d [I/O]\n", pid);
    }

    fclose(fp);
    printf("Wszystkie procesy uruchomione w tle.\n");
    printf("Uruchom './stop' aby zakonczyc i zobaczyc wyniki.\n");
    
    return 0;
}

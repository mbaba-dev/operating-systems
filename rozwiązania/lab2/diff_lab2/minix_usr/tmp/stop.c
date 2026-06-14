#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <lib.h>
#include <signal.h>


int main() {
    FILE *fp;
    int pid, grp;
    int ticks;
    
    long sum_inter = 0;
    long sum_comp = 0;
    long sum_io = 0;

    float avg_inter, avg_comp, avg_io; 

    fp = fopen("/tmp/pid_list.txt", "r");
    if (fp == NULL) {
        printf("Nie znaleziono pliku /tmp/pid_list.txt. Uruchom najpierw start_test.\n");
        return 1;
    }

    printf("\nZbieranie danych i konczenie procesow...\n");
    printf("PID\tGrupa\tKwanty\n");
    printf("------------------------\n");

    while (fscanf(fp, "%d %d", &pid, &grp) != EOF) {
        ticks = gettime(pid);
        
        kill(pid, SIGKILL);

        printf("%d\t%d\t%d\n", pid, grp, ticks);

        if (grp == 0) {
            sum_inter += ticks;
        } else if (grp == 1) {
            sum_comp += ticks;
        } else if (grp == 2) {
            sum_io += ticks;
        }
    }

    fclose(fp);
    /* Usun plik tymczasowy */
    unlink("/tmp/pid_list.txt");

    printf("------------------------\n");
    printf("WYNIKI ZBIORCZE:\n");
    
    printf("Grupa Interaktywna (0): %ld kwantow\n", sum_inter);
    printf("Grupa Obliczeniowa (1): %ld kwantow\n", sum_comp);
    printf("Grupa Wej/Wyj      (2): %ld kwantow\n", sum_io);

    printf("\nSTOSUNEK CZASU (Inter : Obl : IO):\n");

    if (sum_io > 0) {
        printf("Wynik:       %.2f : %.2f : 1.00\n", 
            (float)sum_inter / sum_io, 
            (float)sum_comp / sum_io);
        printf("Oczekiwano:  4.00 : 2.00 : 1.00\n");
    } 
    else if (sum_comp > 0) {
        printf("Wynik:       %.2f : 1.00 : 0.00\n", 
            (float)sum_inter / sum_comp);
        printf("Oczekiwano:  2.00 : 1.00 : 0.00\n");
    } 
    else if (sum_inter > 0) {
        printf("Wynik:       1.00 : 0.00 : 0.00\n");
    } 
    else {
        printf("Brak danych (wszystkie sumy = 0).\n");
    }
    return 0;
}

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <string.h>
#include <semaphore.h>
#include <fcntl.h>

// ==================== Constants ====================
#define LOG_FILENAME_SIZE 50
#define LOG_MSG_SIZE 256
#define SLEEP_TIME_US 1000000
// 1s

// ==================== Global Variables ====================
int n_producers, m_consumers;
int a, b;   
int c, d;   
int k;      

sem_t mainMutex;
sem_t producerSem;
sem_t consumerSem;

int waitingProducers = 0;
int waitingConsumers = 0;

const char* WAREHOUSE_FILE = "magazyn.txt";

// ==================== Silly Functions ====================
int read_warehouse_state() {
    FILE* f = fopen(WAREHOUSE_FILE, "r");
    int state = 0;
    if (f) {
        if (fscanf(f, "%d", &state) != 1) state = 0;
        fclose(f);
    }
    return state;
}

void write_warehouse_state(int state) {
    FILE* f = fopen(WAREHOUSE_FILE, "w");
    if (f) {
        fprintf(f, "%d", state);
        fflush(f);        
        fsync(fileno(f)); 
        fclose(f);
    }
}

void logging_function(const char* filename, const char* message) {
    time_t now = time(NULL);
    char* timeStr = ctime(&now);
    size_t len = strlen(timeStr);
    
    if (len > 0 && timeStr[len-1] == '\n') {
        timeStr[len-1] = '\0';
    }

    FILE* f = fopen(filename, "a");
    if (f) {
        fprintf(f, "[%s] %s\n", timeStr, message);
        fclose(f);
    }

    printf("[%s] [%s] %s\n", timeStr, filename, message);
    fflush(stdout); 
}

// ==================== Passing the Baton ====================
int baton_pass(int currentLevel) {
    int priorityConsumers = (currentLevel >= k / 2);

    // usleep(SLEEP_TIME_US); 

    if (priorityConsumers) {
        if (waitingConsumers > 0) {
            sem_post(&consumerSem);
            return 1;
        }
        if (waitingProducers > 0 && currentLevel < k) {
            sem_post(&producerSem);
            return 1;
        }
    } else {
        if (waitingProducers > 0 && currentLevel < k) {
            sem_post(&producerSem);
            return 1;
        }
    }
    return 0; 
}

// ==================== Producer Thread ====================
void* producer(void* arg) {
    int id = *(int*)arg;
    char logFile[LOG_FILENAME_SIZE];
    
    snprintf(logFile, sizeof(logFile), "producent%dlog.txt", id);
    FILE* f = fopen(logFile, "w"); if(f) fclose(f); 

    while (1) {
        usleep(SLEEP_TIME_US); 
        
        int amount = rand() % (b - a + 1) + a;

        sem_wait(&mainMutex);
        
        while (1) {
            int currentAmmount = read_warehouse_state(); 
            char msg[LOG_MSG_SIZE]; 

            int underHalf = (currentAmmount <= k / 2);

            if ((currentAmmount + amount <= k) && underHalf){
                // --- Success ---
                currentAmmount += amount;
                write_warehouse_state(currentAmmount);

                snprintf(msg, sizeof(msg), "Sukces. Wyprodukowano: %d. Nowy stan: %d", amount, currentAmmount);
                logging_function(logFile, msg);

                if (!baton_pass(currentAmmount)) {
                    sem_post(&mainMutex);
                }
                break;

            } else {
                // --- Failed ---
                if (!underHalf) {
                    snprintf(msg, sizeof(msg), "Blokada. Stan > 50%% (%d/%d). Priorytet Konsumenta. Zasypiam.", currentAmmount, k);
                } else {
                    snprintf(msg, sizeof(msg), "Blokada. Brak miejsca na: %d. Stan: %d. Zasypiam.", amount, currentAmmount);
                }
            
                logging_function(logFile, msg);
                waitingProducers++;

                if (waitingConsumers > 0) {
                    // usleep(SLEEP_TIME_US); 
                    sem_post(&consumerSem);
                } else {
                    // usleep(SLEEP_TIME_US); 
                    sem_post(&mainMutex);  
                }
                
                sem_wait(&producerSem);

                waitingProducers--;
                logging_function(logFile, "Obudzony. Ponawiam probe.");
            }
        }
    }
    return NULL;
}

// ==================== Consumer Thread ====================
void* consumer(void* arg) {
    int id = *(int*)arg;
    char logFile[LOG_FILENAME_SIZE]; 
    
    snprintf(logFile, sizeof(logFile), "konsument%dlog.txt", id);
    FILE* f = fopen(logFile, "w"); if(f) fclose(f); 

    while (1) {
        usleep(SLEEP_TIME_US); 
        
        int amount = rand() % (d - c + 1) + c;

        sem_wait(&mainMutex);

        while (1) {
            int currentAmmount = read_warehouse_state();
            char msg[LOG_MSG_SIZE]; 

            int overHalf = (currentAmmount >= k / 2);

            if ((currentAmmount - amount >= 0) && overHalf) {
                // --- Success ---
                currentAmmount -= amount;
                write_warehouse_state(currentAmmount);

                snprintf(msg, sizeof(msg), "Sukces. Pobrano: %d. Nowy stan: %d", amount, currentAmmount);
                logging_function(logFile, msg);

                if (!baton_pass(currentAmmount)) {
                    sem_post(&mainMutex);
                }
                break;

            } else {
                // --- Failed ---
                if (!overHalf) {
                    snprintf(msg, sizeof(msg), "Blokada. Stan < 50%% (%d/%d). Priorytet Producenta. Zasypiam.", currentAmmount, k);
                } else {
                    snprintf(msg, sizeof(msg), "Blokada. Brak towaru na: %d. Stan: %d. Zasypiam.", amount, currentAmmount);
                }
                
                logging_function(logFile, msg);

                waitingConsumers++;

                if (waitingProducers > 0) {
                    // usleep(SLEEP_TIME_US); 
                    sem_post(&producerSem);
                } else {
                    // usleep(SLEEP_TIME_US); 
                    sem_post(&mainMutex);  
                }

                sem_wait(&consumerSem);

                waitingConsumers--;
                logging_function(logFile, "Obudzony. Ponawiam probe.");
            }
        }
    }
    return NULL;
}

// ==================== Main Function ====================
int main(int argc, char* argv[]) {
    srand(time(NULL));

    if (argc != 8) {
        fprintf(stderr, "Usage: %s <n_prod> <m_cons> <a> <b> <c> <d> <k>\n", argv[0]);
        return 1;
    }

    n_producers = atoi(argv[1]);
    m_consumers = atoi(argv[2]);
    a = atoi(argv[3]);
    b = atoi(argv[4]);
    c = atoi(argv[5]);
    d = atoi(argv[6]);
    k = atoi(argv[7]);

    write_warehouse_state(0);
    printf("--- Start symulacji. Magazyn: 0/%d ---\n\n", k);

    // --- Init Semaphores (Standard POSIX) ---
    // 0 = shared between threads, second value = initial value
    sem_init(&mainMutex, 0, 1);
    sem_init(&producerSem, 0, 0);
    sem_init(&consumerSem, 0, 0);

    // --- Thread Allocation ---
    pthread_t* prodThreads = malloc(sizeof(pthread_t) * n_producers);
    pthread_t* consThreads = malloc(sizeof(pthread_t) * m_consumers);
    int* prodIds = malloc(sizeof(int) * n_producers);
    int* consIds = malloc(sizeof(int) * m_consumers);

    // --- Thread Creation ---
    for (int i = 0; i < n_producers; i++) {
        prodIds[i] = i + 1;
        pthread_create(&prodThreads[i], NULL, producer, &prodIds[i]);
    }

    for (int i = 0; i < m_consumers; i++) {
        consIds[i] = i + 1;
        pthread_create(&consThreads[i], NULL, consumer, &consIds[i]);
    }

    // --- Waiting for Threads ---
    for (int i = 0; i < n_producers; i++) pthread_join(prodThreads[i], NULL);
    for (int i = 0; i < m_consumers; i++) pthread_join(consThreads[i], NULL);

    // --- Cleanup ---
    free(prodThreads); 
    free(consThreads);
    free(prodIds); 
    free(consIds);
    
    sem_destroy(&mainMutex);
    sem_destroy(&producerSem);
    sem_destroy(&consumerSem);

    return 0;
}
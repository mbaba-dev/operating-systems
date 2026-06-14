#include <iostream>
#include <fstream>
#include <thread>
#include <vector>
#include <ctime>
#include <cstring>
#include <unistd.h>
#include <random>
#include "monitor.h"


std::string filename = "magazyn.txt";

// --- Silly Methods ---
int read_state() {
    std::ifstream f(filename);
    int state = 0;
    if (f.is_open()) {
        f >> state;
    }
    return state;
}

void write_state(int state) {
    std::ofstream f(filename, std::ios::trunc);
    if (f.is_open()) {
        f << state;
    }
}

// --- Time Getter ---
std::string get_timestamp() {
    time_t t = time(0); 
    char* ts = ctime(&t); 
    ts[strlen(ts)-1] = 0;
    return std::string(ts);
}


// ==================== Monitor Class ====================
class WarehouseMonitor : public Monitor {
private:
    int K; 
    
    int waitingProducers = 0; 
    int waitingConsumers = 0; 
    
    Condition spaceAvailable;
    Condition dataAvailable; 

    // --- Passing the Baton Logic ---
    void signal_others(int s) {
        if (s > K/2 && waitingConsumers > 0)      signal(dataAvailable);
        else if (waitingProducers > 0)            signal(spaceAvailable);
        else if (waitingConsumers > 0)            signal(dataAvailable);
    }

    // --- Waiting Logic ---
    void super_wait(bool isProd) {

        // Anti-deadlock
        if (isProd && waitingConsumers > 0) signal(dataAvailable);
        if (!isProd && waitingProducers > 0) signal(spaceAvailable);

        // Sleep
        if (isProd) { 
            waitingProducers++; wait(spaceAvailable); waitingProducers--; 
        } else { 
            waitingConsumers++; wait(dataAvailable); waitingConsumers--; 
        }
    }

public:
    WarehouseMonitor(int cap) : K(cap) { 
        write_state(0); 
    }

    void Produce(int id, int amount, std::ostream& logger) {
        enter();
        while (true) {
            int s = read_state();
            
            if ((s + amount <= K) && (s <= K/2)) {
                write_state(s + amount);
                logger << "[" << get_timestamp() << "] " << s << " -> Produkuje " << amount << " -> " << s + amount << "\n";
                signal_others(s + amount);
                break;
            }

            super_wait(true);
        }
        leave();
    }

    void Consume(int id, int amount, std::ostream& logger) {
        enter();
        while (true) {
            int s = read_state();
            
            if ((s - amount >= 0) && (s >= K/2)) {
                write_state(s - amount);
                logger << "[" << get_timestamp() << "] Sukces. " << s << " -> Konsumuje " << amount << " -> " << s - amount << "\n";
                signal_others(s - amount);
                break;
            }
            
            super_wait(false);
        }
        leave();
    }
};

// ==================== Threads & Main ====================
int A, B, C, D;

void run_thread(int id, WarehouseMonitor& mon, bool isProd) {
    // Clear Logs
    char fn[50]; 
    snprintf(fn, 50, "%s%dlog.txt", isProd ? "producent" : "konsument", id);
    std::ofstream(fn, std::ios::trunc).close();

    // Prepare RNG
    std::mt19937 rng(time(0) + id * (isProd ? 123 : 456));
    std::uniform_int_distribution<int> dist(isProd ? A : C, isProd ? B : D);

    while (true) {
        usleep(500000); // 1s
        int amount = dist(rng);
        
        // Open File
        std::ofstream logger(fn, std::ios::app);
        
        if (isProd) mon.Produce(id, amount, logger);
        else        mon.Consume(id, amount, logger);
    }
}

int main(int argc, char* argv[]) {
    if (argc != 8) {
        std::cerr << "Uzycie: " << argv[0] << " <n_prod> <m_cons> <a> <b> <c> <d> <k>\n";
        return 1;
    }

    int n_prod = atoi(argv[1]);
    int m_cons = atoi(argv[2]);
    A=atoi(argv[3]); 
    B=atoi(argv[4]); 
    C=atoi(argv[5]); 
    D=atoi(argv[6]);
    int K = atoi(argv[7]);
    
    WarehouseMonitor mon(K);
    std::vector<std::thread> threads;

    for(int i=0; i<n_prod; i++) threads.emplace_back(run_thread, i+1, std::ref(mon), true);
    for(int i=0; i<m_cons; i++) threads.emplace_back(run_thread, i+1, std::ref(mon), false);
    
    for(auto& t : threads) t.join();

    return 0;
}

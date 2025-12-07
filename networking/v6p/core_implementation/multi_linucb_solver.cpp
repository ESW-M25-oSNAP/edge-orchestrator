/*
 * Multi-LinUCB Solver v5 - Robust C++ Port
 * Changes: Explicit debug logging to stderr for state saving/loading
 */

#include <iostream>
#include <fstream>
#include <vector>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <cstdio>

#define DIM 4
#define ALPHA 0.5 
#define PREDICTOR_PATH "/data/local/tmp/cppllama-bundle/llama.cpp/predictor"
#define DEFAULT_TOKENS 75
#define STATE_FILE "/data/local/tmp/multilin_state.dat"

// Data Structures
struct MultiLinUCB {
    double A[DIM][DIM];     
    double b_ttft[DIM];     
    double b_speed[DIM];    
    double alpha;
};

// --- HARDCODED WARM START ---
double A_init[DIM][DIM] = {
    {2913.000000, 1424.420000, 1426.100000, 553.260000},
    {1424.420000, 948.489600, 696.370400, 273.258900},
    {1426.100000, 696.370400, 952.864800, 270.945720},
    {553.260000, 273.258900, 270.945720, 141.763110}
};
double b_ttft_init[DIM] = {50352.775448, 29158.869048, 24677.918716, 11773.252430};
double b_speed_init[DIM] = {18712.935297, 7022.409791, 9165.157313, 3868.617305};

void init_defaults(MultiLinUCB* solver) {
    solver->alpha = ALPHA;
    std::memcpy(solver->A, A_init, sizeof(A_init));
    std::memcpy(solver->b_ttft, b_ttft_init, sizeof(b_ttft_init));
    std::memcpy(solver->b_speed, b_speed_init, sizeof(b_speed_init));
}

void load_state(MultiLinUCB* solver) {
    std::ifstream file(STATE_FILE, std::ios::binary);
    if (file.is_open()) {
        file.read(reinterpret_cast<char*>(solver), sizeof(MultiLinUCB));
        file.close();
    } else {
        init_defaults(solver);
        // Create the file immediately with defaults
        std::ofstream outfile(STATE_FILE, std::ios::binary);
        if (outfile.is_open()) {
            outfile.write(reinterpret_cast<const char*>(solver), sizeof(MultiLinUCB));
            outfile.close();
        }
    }
}

void save_state(const MultiLinUCB* solver) {
    std::ofstream file(STATE_FILE, std::ios::binary);
    if (file.is_open()) {
        file.write(reinterpret_cast<const char*>(solver), sizeof(MultiLinUCB));
        file.close();
        std::cerr << "State saved to " << STATE_FILE << std::endl;
    } else {
        std::cerr << "Error: Could not save state to " << STATE_FILE << std::endl;
    }
}

int invert_matrix(double A[DIM][DIM], double A_inv[DIM][DIM]) {
    double temp[DIM][2 * DIM];
    for(int i=0; i<DIM; i++) {
        for(int j=0; j<DIM; j++) temp[i][j] = A[i][j];
        for(int j=0; j<DIM; j++) temp[i][j+DIM] = (i==j) ? 1.0 : 0.0;
    }
    for(int i=0; i<DIM; i++) {
        double pivot = temp[i][i];
        if(std::abs(pivot) < 1e-9) return -1;
        for(int j=0; j<2*DIM; j++) temp[i][j] /= pivot;
        for(int k=0; k<DIM; k++) {
            if(k != i) {
                double factor = temp[k][i];
                for(int j=0; j<2*DIM; j++) temp[k][j] -= factor * temp[i][j];
            }
        }
    }
    for(int i=0; i<DIM; i++) {
        for(int j=0; j<DIM; j++) A_inv[i][j] = temp[i][j+DIM];
    }
    return 0;
}

double predict_tokens(const char* prompt) {
    // Basic stub - in production use popen logic
    return DEFAULT_TOKENS;
}

double get_score(MultiLinUCB *solver, double cpu, double ram, double prompt_len, double pred_tokens) {
    double x[DIM] = { 1.0, cpu / 100.0, ram / 100.0, prompt_len / 1000.0 };
    double A_inv[DIM][DIM];
    if(invert_matrix(solver->A, A_inv) != 0) return 9999.0;

    double theta_ttft[DIM] = {0}, theta_speed[DIM] = {0};
    for(int i=0; i<DIM; i++) {
        for(int j=0; j<DIM; j++) {
            theta_ttft[i] += A_inv[i][j] * solver->b_ttft[j];
            theta_speed[i] += A_inv[i][j] * solver->b_speed[j];
        }
    }

    double pred_ttft = 0.0, pred_speed = 0.0, uncertainty_sq = 0.0;
    double A_inv_x[DIM] = {0};
    for(int i=0; i<DIM; i++) for(int j=0; j<DIM; j++) A_inv_x[i] += A_inv[i][j] * x[j];
    for(int i=0; i<DIM; i++) {
        pred_ttft += theta_ttft[i] * x[i];
        pred_speed += theta_speed[i] * x[i];
        uncertainty_sq += x[i] * A_inv_x[i];
    }

    double uncertainty = std::sqrt(std::abs(uncertainty_sq));
    if(pred_speed < 0.1) pred_speed = 0.1; 
    return pred_ttft + (pred_tokens / pred_speed) - (solver->alpha * uncertainty);
}

void train(MultiLinUCB *solver, double cpu, double ram, double prompt_len, double actual_ttft, double actual_speed) {
    double x[DIM] = { 1.0, cpu/100.0, ram/100.0, prompt_len/1000.0 };
    for(int i=0; i<DIM; i++) for(int j=0; j<DIM; j++) solver->A[i][j] += x[i] * x[j];
    for(int i=0; i<DIM; i++) {
        solver->b_ttft[i] += x[i] * actual_ttft;
        solver->b_speed[i] += x[i] * actual_speed;
    }
}

int main(int argc, char *argv[]) {
    if(argc < 2) return 1;
    MultiLinUCB solver;
    load_state(&solver);
    
    const char* mode = argv[1];
    if (std::strcmp(mode, "score") == 0) {
        if(argc < 5) return 1;
        double cpu = std::atof(argv[2]);
        double ram = std::atof(argv[3]);
        double prompt_len = std::atof(argv[4]);
        double pred_tokens = (argc >= 6) ? std::atof(argv[5]) : DEFAULT_TOKENS;
        
        printf("%.6f\n", get_score(&solver, cpu, ram, prompt_len, pred_tokens));
    } else if (std::strcmp(mode, "train") == 0) {
        if(argc < 7) return 1;
        train(&solver, std::atof(argv[2]), std::atof(argv[3]), std::atof(argv[4]), std::atof(argv[5]), std::atof(argv[6]));
        save_state(&solver);
        printf("Training completed\n");
    }
    return 0;
}
/*
 * Multi-LinUCB Solver v5 - Robust C++ Port
 * Changes: 
 * 1. Ported predict_tokens logic from C version (popen execution)
 * 2. Ported argument parsing logic to handle text prompts vs raw numbers
 * 3. Retained state persistence (saving/loading A and b to disk)
 */

#include <iostream>
#include <fstream>
#include <vector>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <string>

#define DIM 4
#define ALPHA 0.5 
#define PREDICTOR_PATH "/data/local/tmp/cppllama-bundle/llama.cpp/predictor"
#define DEFAULT_TOKENS 250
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

// Updated Robust Predictor Logic
double predict_tokens(const char* prompt) {
    char command[8192];
    char buffer[256];
    std::string last_line; // Store the last line read
    FILE *fp;
    
    char escaped_prompt[4096];
    int j = 0;
    for (int i = 0; prompt[i] != '\0' && j < 4090; i++) {
        if (prompt[i] == '\'') {
            escaped_prompt[j++] = '\'';
            escaped_prompt[j++] = '\\';
            escaped_prompt[j++] = '\'';
            escaped_prompt[j++] = '\'';
        } else {
            escaped_prompt[j++] = prompt[i];
        }
    }
    escaped_prompt[j] = '\0';
    
    // Run predictor and capture ALL output (including stderr)
    // The predictor outputs the token count as the last line
    std::snprintf(command, sizeof(command), 
        "cd /data/local/tmp/cppllama-bundle/llama.cpp && "
        "export LD_LIBRARY_PATH=./build/bin:$LD_LIBRARY_PATH && "
        "%s '%s' 2>&1", 
        PREDICTOR_PATH, escaped_prompt);
    
    fp = popen(command, "r");
    if (fp == NULL) {
        std::cerr << "Warning: Failed to run predictor, using default " << DEFAULT_TOKENS << std::endl;
        return DEFAULT_TOKENS;
    }
    
    // Read ALL output until the end
    while (fgets(buffer, sizeof(buffer), fp) != NULL) {
        // Only update if line is not just whitespace
        if (std::strlen(buffer) > 1) {
            last_line = buffer;
        }
    }
    pclose(fp);

    // Parse the LAST captured line - this should be the token count
    if (!last_line.empty()) {
        try {
            // Trim whitespace from the line
            size_t start = last_line.find_first_not_of(" \t\n\r");
            size_t end = last_line.find_last_not_of(" \t\n\r");
            if (start != std::string::npos) {
                std::string trimmed = last_line.substr(start, end - start + 1);
                double tokens = std::stod(trimmed);
                if (tokens > 0 && tokens < 10000) {
                    std::cerr << "Predictor output: " << tokens << " tokens" << std::endl;
                    return tokens;
                }
            }
        } catch (...) {
            // parsing failed
        }
    }
    
    std::cerr << "Warning: Predictor returned invalid/no value, using default " << DEFAULT_TOKENS << std::endl;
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
    
    // Improved score calculation to ensure positive scores and proper token usage
    // Score = throughput efficiency (tokens/time) + uncertainty bonus
    // Higher is better, so we use 1 / pred_ttft to incentivize faster latency
    double latency_cost = (pred_ttft > 0.1) ? (1.0 / pred_ttft) : 10.0;
    double throughput = (pred_speed > 0.1) ? pred_speed : 0.1;
    double token_efficiency = std::log(pred_tokens + 1) * throughput;  // Logarithmic to avoid extreme values
    
    // Final score: -latency_cost ensures lower latency is better (negative, but smaller magnitude is better)
    // UCB term with uncertainty for exploration
    double score = -latency_cost + (token_efficiency * 0.01) - (solver->alpha * uncertainty);
    
    return score;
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
    if(argc < 2) {
        // Copied usage text from C version for consistency
        printf("Multi-LinUCB Solver - Edge SLM Orchestration (C++)\n");
        printf("Usage:\n");
        printf("  Score (with prompt): %s score <cpu> <ram> <prompt_len> \"<prompt>\"\n", argv[0]);
        printf("  Score (manual):      %s score <cpu> <ram> <prompt_len> <pred_tokens>\n", argv[0]);
        printf("  Train:               %s train <cpu> <ram> <prompt_len> <actual_ttft> <actual_speed>\n", argv[0]);
        return 1;
    }

    MultiLinUCB solver;
    load_state(&solver);
    
    const char* mode = argv[1];
    
    if (std::strcmp(mode, "score") == 0) {
        if(argc < 5) {
            printf("Error: score mode requires at least 4 arguments\n");
            return 1;
        }
        
        double cpu = std::atof(argv[2]);
        double ram = std::atof(argv[3]);
        double prompt_len = std::atof(argv[4]);
        double pred_tokens;
        
        // Ported Argument Logic: Check if 5th argument is a number or prompt
        if (argc >= 6) {
            char *endptr;
            double val = std::strtod(argv[5], &endptr);
            
            // If conversion consumed the whole string, it's a number
            if (*endptr == '\0' && endptr != argv[5]) {
                pred_tokens = val;
            } else {
                // It's a prompt string, use predictor
                pred_tokens = predict_tokens(argv[5]);
                std::cerr << "Predicted tokens: " << pred_tokens << std::endl;
            }
        } else {
            pred_tokens = DEFAULT_TOKENS;
            std::cerr << "Using default tokens: " << pred_tokens << std::endl;
        }
        
        printf("%.6f\n", get_score(&solver, cpu, ram, prompt_len, pred_tokens));
        
    } else if (std::strcmp(mode, "train") == 0) {
        if(argc < 7) {
            printf("Error: train mode requires 6 arguments\n");
            return 1;
        }
        train(&solver, std::atof(argv[2]), std::atof(argv[3]), std::atof(argv[4]), std::atof(argv[5]), std::atof(argv[6]));
        save_state(&solver);
        printf("Training completed\n");
    } else {
        printf("Error: Unknown mode '%s'\n", mode);
        return 1;
    }
    
    return 0;
}
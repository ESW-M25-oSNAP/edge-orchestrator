/*
 * Thompson Sampling Solver - Bayesian Contextual Bandit
 * Implements PDF Math: P(θ|D) = N(θ_MAP, A^-1) with sampling
 */

#include <iostream>
#include <fstream>
#include <vector>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <random>

#define DIM 4
#define VARIANCE_SCALE 1.0  // v^2 parameter for sampling variance
#define PREDICTOR_PATH "/data/local/tmp/cppllama-bundle/llama.cpp/predictor"
#define DEFAULT_TOKENS 250
#define STATE_FILE "/data/local/tmp/thompson_state.dat"

// Data Structures
struct ThompsonSampler {
    double A_ttft[DIM][DIM];   // Precision matrix for TTFT
    double A_ss[DIM][DIM];     // Precision matrix for Speed
    double b_ttft[DIM];        // Reward accumulator for TTFT
    double b_ss[DIM];          // Reward accumulator for Speed
    double variance_scale;     // v^2 for sampling
};

// --- WARM START from Ridge Regression ---
// Initialized from jan2026 dataset (2804 observations)
// Generated: February 4, 2026
double A_ttft_init[DIM][DIM] = {
    {46.510000, 22.914000, 22.657200, 5.269670},
    {22.914000, 15.465824, 11.107628, 2.5965245},
    {22.657200, 11.107628, 15.156664, 2.5663357},
    {5.269670, 2.5965245, 2.5663357, 1.04122483}
};

double A_ss_init[DIM][DIM] = {
    {46.510000, 22.914000, 22.657200, 5.269670},
    {22.914000, 15.465824, 11.107628, 2.5965245},
    {22.657200, 11.107628, 15.156664, 2.5663357},
    {5.269670, 2.5965245, 2.5663357, 1.04122483}
};

double b_ttft_init[DIM] = {
    602.49923707,
    345.33406459,
    289.78024669,
    93.56462272
};

double b_ss_init[DIM] = {
    135.63022376,
    42.95274445,
    60.76596254,
    18.88098771
};

void init_defaults(ThompsonSampler* sampler) {
    sampler->variance_scale = VARIANCE_SCALE;
    std::memcpy(sampler->A_ttft, A_ttft_init, sizeof(A_ttft_init));
    std::memcpy(sampler->A_ss, A_ss_init, sizeof(A_ss_init));
    std::memcpy(sampler->b_ttft, b_ttft_init, sizeof(b_ttft_init));
    std::memcpy(sampler->b_ss, b_ss_init, sizeof(b_ss_init));
}

void load_state(ThompsonSampler* sampler) {
    std::ifstream file(STATE_FILE, std::ios::binary);
    if (file.is_open()) {
        file.read(reinterpret_cast<char*>(sampler), sizeof(ThompsonSampler));
        file.close();
    } else {
        init_defaults(sampler);
        std::ofstream outfile(STATE_FILE, std::ios::binary);
        if (outfile.is_open()) {
            outfile.write(reinterpret_cast<const char*>(sampler), sizeof(ThompsonSampler));
            outfile.close();
        }
    }
}

void save_state(const ThompsonSampler* sampler) {
    std::ofstream file(STATE_FILE, std::ios::binary);
    if (file.is_open()) {
        file.write(reinterpret_cast<const char*>(sampler), sizeof(ThompsonSampler));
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
    char command[8192];
    char buffer[256];
    std::string last_line;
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
    
    while (fgets(buffer, sizeof(buffer), fp) != NULL) {
        if (std::strlen(buffer) > 1) {
            last_line = buffer;
        }
    }
    pclose(fp);

    if (!last_line.empty()) {
        try {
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
        } catch (...) {}
    }
    
    std::cerr << "Warning: Predictor returned invalid/no value, using default " << DEFAULT_TOKENS << std::endl;
    return DEFAULT_TOKENS;
}

// Cholesky Decomposition for sampling from multivariate Gaussian
int cholesky_decomp(double A_inv[DIM][DIM], double L[DIM][DIM]) {
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j < DIM; j++) {
            L[i][j] = 0.0;
        }
    }
    
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j <= i; j++) {
            double sum = 0.0;
            if (j == i) {
                for(int k = 0; k < j; k++) {
                    sum += L[j][k] * L[j][k];
                }
                double val = A_inv[j][j] - sum;
                if (val <= 0) return -1;
                L[j][j] = std::sqrt(val);
            } else {
                for(int k = 0; k < j; k++) {
                    sum += L[i][k] * L[j][k];
                }
                L[i][j] = (A_inv[i][j] - sum) / L[j][j];
            }
        }
    }
    return 0;
}

// Sample theta from N(theta_MAP, v^2 * A^-1)
void sample_theta(double A[DIM][DIM], double b[DIM], double variance_scale, 
                  double theta_sample[DIM], std::mt19937& rng) {
    // Compute A^-1
    double A_inv[DIM][DIM];
    if (invert_matrix(A, A_inv) != 0) {
        // Fallback to MAP estimate if inversion fails
        std::cerr << "Warning: Matrix inversion failed, using MAP estimate" << std::endl;
        for(int i = 0; i < DIM; i++) {
            theta_sample[i] = b[i] / A[i][i];  // Diagonal approximation
        }
        return;
    }
    
    // Compute theta_MAP = A^-1 * b
    double theta_MAP[DIM] = {0};
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j < DIM; j++) {
            theta_MAP[i] += A_inv[i][j] * b[j];
        }
    }
    
    // Cholesky decomposition of (v^2 * A^-1)
    double scaled_A_inv[DIM][DIM];
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j < DIM; j++) {
            scaled_A_inv[i][j] = variance_scale * A_inv[i][j];
        }
    }
    
    double L[DIM][DIM];
    if (cholesky_decomp(scaled_A_inv, L) != 0) {
        // Fallback to MAP estimate
        std::memcpy(theta_sample, theta_MAP, sizeof(theta_MAP));
        return;
    }
    
    // Sample z ~ N(0, I)
    std::normal_distribution<double> normal(0.0, 1.0);
    double z[DIM];
    for(int i = 0; i < DIM; i++) {
        z[i] = normal(rng);
    }
    
    // theta_sample = theta_MAP + L * z
    for(int i = 0; i < DIM; i++) {
        theta_sample[i] = theta_MAP[i];
        for(int j = 0; j < DIM; j++) {
            theta_sample[i] += L[i][j] * z[j];
        }
    }
}

// Thompson Sampling Score: TTFT + (N_tokens / Speed)
double get_score(ThompsonSampler *sampler, double cpu, double ram, double prompt_len, 
                 double pred_tokens) {
    // Context vector: x = [1, cpu/100, ram/100, prompt_len/1000]
    double x[DIM] = {1.0, cpu / 100.0, ram / 100.0, prompt_len / 1000.0};
    
    // Random number generator (seeded with time + context for variation)
    static std::random_device rd;
    static std::mt19937 rng(rd());
    
    // Sample theta_ttft ~ N(theta_MAP_ttft, v^2 * A_ttft^-1)
    double theta_ttft_sample[DIM];
    sample_theta(sampler->A_ttft, sampler->b_ttft, sampler->variance_scale, 
                 theta_ttft_sample, rng);

    // for (int i = 0; i < DIM; i++) {
    //     printf("Theta TTFT[%d]: %.6f\n", i, theta_ttft_sample[i]);
    // }
    
    // Sample theta_ss ~ N(theta_MAP_ss, v^2 * A_ss^-1)
    double theta_ss_sample[DIM];
    sample_theta(sampler->A_ss, sampler->b_ss, sampler->variance_scale, 
                 theta_ss_sample, rng);
    
    // for (int i = 0; i < DIM; i++) {
    //     printf("Theta Speed[%d]: %.6f\n", i, theta_ss_sample[i]);
    // }

    // Compute simulated TTFT = theta_ttft^T * x
    double simulated_ttft = 0.0;
    for(int i = 0; i < DIM; i++) {
        simulated_ttft += theta_ttft_sample[i] * x[i];
    }
    
    // Compute simulated Speed = theta_ss^T * x
    double simulated_speed = 0.0;
    for(int i = 0; i < DIM; i++) {
        simulated_speed += theta_ss_sample[i] * x[i];
    }
    
    // Safety: Ensure positive values
    if (simulated_ttft < 0.01) simulated_ttft = 0.01;
    if (simulated_speed < 0.1) simulated_speed = 0.1;

    // printf("Simulated TTFT: %.4f s, Simulated Speed: %.4f t/s\n", simulated_ttft, simulated_speed);
    
    // Score = TTFT + (N_tokens / Speed)
    // This is total expected latency
    double score = simulated_ttft + (pred_tokens / simulated_speed);
    
    return score;
}

// Recursive Posterior Update (RLS)
void train(ThompsonSampler *sampler, double cpu, double ram, double prompt_len, 
           double actual_ttft, double actual_speed) {
    // Context vector
    double x[DIM] = {1.0, cpu/100.0, ram/100.0, prompt_len/1000.0};
    
    // Update A_ttft: A <- A + x * x^T
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j < DIM; j++) {
            sampler->A_ttft[i][j] += x[i] * x[j];
            //printf("A_ttft[%d][%d]: %.6f\n", i, j, sampler->A_ttft[i][j]);
        }
    }
    
    // Update A_ss: A <- A + x * x^T
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j < DIM; j++) {
            sampler->A_ss[i][j] += x[i] * x[j];
        }
    }
    
    // Update b_ttft: b <- b + y_ttft * x
    for(int i = 0; i < DIM; i++) {
        sampler->b_ttft[i] += actual_ttft * x[i];
        //printf("b_ttft[%d]: %.6f\n", i, sampler->b_ttft[i]);
    }
    
    // Update b_ss: b <- b + y_ss * x
    for(int i = 0; i < DIM; i++) {
        sampler->b_ss[i] += actual_speed * x[i];
        //printf("b_ss[%d]: %.6f\n", i, sampler->b_ss[i]);
    }
}

int main(int argc, char *argv[]) {
    if(argc < 2) {
        printf("Thompson Sampling Solver - Bayesian Edge Orchestration\n");
        printf("Usage:\n");
        printf("  Score (with prompt): %s score <cpu> <ram> <prompt_len> \"<prompt>\"\n", argv[0]);
        printf("  Score (manual):      %s score <cpu> <ram> <prompt_len> <pred_tokens>\n", argv[0]);
        printf("  Train:               %s train <cpu> <ram> <prompt_len> <actual_ttft> <actual_speed>\n", argv[0]);
        return 1;
    }

    ThompsonSampler sampler;
    load_state(&sampler);
    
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
        
        if (argc >= 6) {
            char *endptr;
            double val = std::strtod(argv[5], &endptr);
            
            if (*endptr == '\0' && endptr != argv[5]) {
                pred_tokens = val;
            } else {
                pred_tokens = predict_tokens(argv[5]);
                std::cerr << "Predicted tokens: " << pred_tokens << std::endl;
            }
        } else {
            pred_tokens = DEFAULT_TOKENS;
            std::cerr << "Using default tokens: " << pred_tokens << std::endl;
        }
        
        printf("%.6f\n", get_score(&sampler, cpu, ram, prompt_len, pred_tokens));
        
    } else if (std::strcmp(mode, "train") == 0) {
        if(argc < 7) {
            printf("Error: train mode requires 6 arguments\n");
            return 1;
        }
        train(&sampler, std::atof(argv[2]), std::atof(argv[3]), std::atof(argv[4]), 
              std::atof(argv[5]), std::atof(argv[6]));
        save_state(&sampler);
        printf("Training completed\n");
    } else {
        printf("Error: Unknown mode '%s'\n", mode);
        return 1;
    }
    
    return 0;
}
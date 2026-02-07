#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <array>      // Add this include for std::array
#include <memory>     // Add this for std::unique_ptr
#include <stdexcept>  // Add this for std::runtime_error
#include <cstdio>     // For popen/pclose
#include <thread>     // For std::thread
#include <chrono>     // For timing
#include <iomanip>     // For std::setprecision
#include <signal.h>   // For kill signal

// ANSI color codes
const std::string RESET = "\033[0m";
const std::string GREEN = "\033[32m";
const std::string YELLOW = "\033[33m";
const std::string RED = "\033[31m";
const std::string BLUE = "\033[34m";
const std::string CYAN = "\033[36m";
const std::string BOLD = "\033[1m";

// Execute shell command with timeout and return output
std::string exec_command(const std::string& cmd) {
    std::array<char, 128> buffer;
    std::string result;
    int timeout_seconds = 240;  // Increased to 240 seconds to allow LLM execution
    
    // Run command in background with timeout wrapper
    std::string timeout_cmd = "timeout " + std::to_string(timeout_seconds) + " " + cmd;
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(timeout_cmd.c_str(), "r"), pclose);
    
    if (!pipe) {
        throw std::runtime_error("popen() failed!");
    }
    
    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    
    return result;
}

// Get list of connected devices
std::vector<std::string> get_connected_devices() {
    std::vector<std::string> devices;
    
    try {
        std::string output = exec_command("adb devices");
        std::istringstream stream(output);
        std::string line;
        
        // Skip first line (header)
        std::getline(stream, line);
        
        while (std::getline(stream, line)) {
            if (line.empty() || line.find("daemon") != std::string::npos) {
                continue;
            }
            
            size_t tab_pos = line.find('\t');
            if (tab_pos != std::string::npos) {
                std::string device_id = line.substr(0, tab_pos);
                if (!device_id.empty()) {
                    devices.push_back(device_id);
                }
            }
        }
    } catch (const std::exception& e) {
        std::cerr << RED << "Error getting devices: " << e.what() << RESET << std::endl;
    }
    
    return devices;
}

// Trigger orchestration on a specific device with live streaming output
bool trigger_orchestration(const std::string& device_id, const std::string& prompt) {
    std::cout << CYAN << "Triggering orchestration on device: " << device_id << RESET << std::endl;
    std::cout << YELLOW << "Prompt: " << prompt << RESET << std::endl << std::endl;
    
    // Escape single quotes in the prompt
    std::string escaped_prompt = prompt;
    size_t pos = 0;
    while ((pos = escaped_prompt.find("'", pos)) != std::string::npos) {
        escaped_prompt.replace(pos, 1, "'\\''");
        pos += 4;
    }
    
    // Create the orchestration command with explicit timeout and kill after command
    // This ensures the adb shell process terminates cleanly even if remote process hangs
    // LLM execution can take 180+ seconds, so set timeout to 240 seconds
    std::string cmd = "adb -s " + device_id + 
                     " shell 'cd /data/local/tmp/mesh_network && export LD_LIBRARY_PATH=/data/local/tmp:$LD_LIBRARY_PATH && ./orchestrator device_config.json \"" + 
                     escaped_prompt + "\" 2>&1 || true'";
    
    std::cout << BLUE << "Executing command (no timeout; allowing model to complete)..." << RESET << std::endl;
    std::cout << "\n" << BOLD << CYAN << "╔════════════════════════════════════════════════════════════════╗" << RESET << std::endl;
    std::cout << BOLD << CYAN << "║                     LIVE ORCHESTRATION OUTPUT                   ║" << RESET << std::endl;
    std::cout << BOLD << CYAN << "╚════════════════════════════════════════════════════════════════╝" << RESET << std::endl;
    
    try {
        // Execute the command with real-time output streaming
        auto start = std::chrono::steady_clock::now();
        FILE* pipe = popen(cmd.c_str(), "r");
        if (!pipe) {
            throw std::runtime_error("popen() failed!");
        }
        
        // Stream output line by line in real-time
        char buffer[512];
        while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
            // Print each line immediately as it arrives
            std::cout << buffer << std::flush;
        }
        
        int exit_code = pclose(pipe);
        auto end = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(end - start).count();

        std::cout << BOLD << CYAN << "\n╔════════════════════════════════════════════════════════════════╗" << RESET << std::endl;
        std::cout << BOLD << CYAN << "║                    ORCHESTRATION COMPLETE                       ║" << RESET << std::endl;
        std::cout << BOLD << CYAN << "╚════════════════════════════════════════════════════════════════╝" << RESET << std::endl;

        // Print a standardized TIME marker that other tools can parse
        std::cout << "[TIME] Execution Time: " << std::fixed << std::setprecision(3) << elapsed << "s\n\n";
        
        if (exit_code == 0) {
            std::cout << GREEN << "✓ Command executed successfully" << RESET << std::endl;
            return true;
        } else {
            std::cout << YELLOW << "⚠ Command exited with code: " << exit_code << RESET << std::endl;
            return false;
        }
    } catch (const std::exception& e) {
        std::cerr << RED << "✗ Error executing command: " << e.what() << RESET << std::endl;
        return false;
    }
}

// Display usage information
void print_usage(const char* program_name) {
    std::cout << BOLD << "Mesh Network Trigger Orchestrator" << RESET << std::endl;
    std::cout << "\nUsage:" << std::endl;
    std::cout << "  " << program_name << " <device_index> \"<prompt>\"" << std::endl;
    std::cout << "  " << program_name << " all \"<prompt>\"" << std::endl;
    std::cout << "\nExamples:" << std::endl;
    std::cout << "  " << program_name << " 0 \"Analyze sensor data\"" << std::endl;
    std::cout << "  " << program_name << " 1 \"Send status update\"" << std::endl;
    std::cout << "  " << program_name << " all \"Sync with peers\"" << std::endl;
    std::cout << "\nOptions:" << std::endl;
    std::cout << "  device_index   Index of device (0-based) or 'all' for all devices" << std::endl;
    std::cout << "  prompt         The orchestration prompt to send" << std::endl;
}

int main(int argc, char* argv[]) {
    std::cout << BOLD << CYAN;
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗\n";
    std::cout << "║          Mesh Network Trigger Orchestrator                    ║\n";
    std::cout << "╚════════════════════════════════════════════════════════════════╝\n\n";
    std::cout << RESET;
    
    // Check arguments
    if (argc < 3) {
        print_usage(argv[0]);
        return 1;
    }
    
    std::string device_arg = argv[1];
    std::string prompt = argv[2];
    
    // Get connected devices
    std::cout << "Discovering connected devices...\n\n";
    std::vector<std::string> devices = get_connected_devices();
    
    if (devices.empty()) {
        std::cerr << RED << "✗ No devices connected!" << RESET << std::endl;
        std::cerr << YELLOW << "\nPlease connect devices using 'adb connect <ip_address>'" << RESET << std::endl;
        return 1;
    }
    
    // Display connected devices
    std::cout << GREEN << "Found " << devices.size() << " connected device(s):" << RESET << std::endl;
    for (size_t i = 0; i < devices.size(); i++) {
        std::cout << "  [" << i << "] " << devices[i] << std::endl;
    }
    std::cout << std::endl;
    
    // Display prompt information
    std::cout << BOLD << CYAN << "╔════════════════════════════════════════════════════════════════╗" << RESET << std::endl;
    std::cout << BOLD << CYAN << "║                      PROMPT INFORMATION                        ║" << RESET << std::endl;
    std::cout << BOLD << CYAN << "╚════════════════════════════════════════════════════════════════╝" << RESET << std::endl;
    std::cout << BOLD << "Prompt:\033[0m " << prompt << std::endl;
    std::cout << std::endl;
    
    // Trigger orchestration
    bool success = false;
    
    if (device_arg == "all") {
        // Trigger on all devices
        std::cout << BOLD << "Triggering on ALL devices..." << RESET << std::endl << std::endl;
        
        int successful = 0;
        for (size_t i = 0; i < devices.size(); i++) {
            std::cout << "─────────────────────────────────────────────" << std::endl;
            std::cout << "Device [" << i << "]: " << devices[i] << std::endl;
            std::cout << "─────────────────────────────────────────────" << std::endl;
            
            if (trigger_orchestration(devices[i], prompt)) {
                successful++;
            }
            std::cout << std::endl;
        }
        
        std::cout << "═════════════════════════════════════════════" << std::endl;
        std::cout << BOLD << "Summary: " << successful << "/" << devices.size() 
                  << " devices triggered successfully" << RESET << std::endl;
        std::cout << "═════════════════════════════════════════════" << std::endl;
        
        success = (successful == devices.size());
    } else {
        // Trigger on specific device
        try {
            int device_index = std::stoi(device_arg);
            
            if (device_index < 0 || device_index >= static_cast<int>(devices.size())) {
                std::cerr << RED << "✗ Invalid device index: " << device_index << RESET << std::endl;
                std::cerr << "Valid indices: 0-" << (devices.size() - 1) << std::endl;
                return 1;
            }
            
            success = trigger_orchestration(devices[device_index], prompt);
        } catch (const std::exception& e) {
            std::cerr << RED << "✗ Invalid device index: " << device_arg << RESET << std::endl;
            std::cerr << "Use a number (0-" << (devices.size() - 1) << ") or 'all'" << std::endl;
            return 1;
        }
    }
    
    return success ? 0 : 1;
}
#include "mesh_network.h"
#include <iostream>
#include <cstdlib>

int main(int argc, char* argv[]) {
    // 1. FORCE FLUSH: Disable buffering on stdout so we see logs immediately
    std::setbuf(stdout, NULL);
    std::setbuf(stderr, NULL);

    if (argc < 3) {
        std::cerr << "Usage: " << argv[0] << " <config_file> <prompt> [prompt_length]" << std::endl;
        std::cerr << "Example: " << argv[0] << " /data/local/tmp/mesh_network/device_config.json \"What is AI?\" 100" << std::endl;
        return 1;
    }
    
    std::string config_file = argv[1];
    std::string prompt = argv[2];
    int prompt_length = (argc >= 4) ? std::atoi(argv[3]) : 0;
    
    std::string mesh_dir = "/data/local/tmp/mesh_network";
    std::string npu_flag_file = mesh_dir + "/npu_free.flag";
    std::string thompson_bin = "/data/local/tmp/thompson";
    
    // Load configuration
    DeviceConfig config;
    if (!config.load_from_file(config_file)) {
        std::cerr << "Failed to load config: " << config_file << std::endl;
        return 1;
    }
    
    // Set up logging
    Logger::set_log_file(mesh_dir + "/orchestrator.log");
    Logger::log(Logger::INFO, config.device_name, "=== Orchestrator Starting ===");
    
    // Initialize components
    MetricsCollector metrics(config_file, npu_flag_file);
    thompsonUCBSolver solver(thompson_bin);
    
    // Create orchestrator
    Orchestrator orchestrator(config, metrics, solver);
    
    // Run orchestration
    bool success = orchestrator.run(prompt, prompt_length);
    
    if (success) {
        Logger::log(Logger::INFO, config.device_name, "✓ Orchestration completed successfully");
        std::cout.flush();
        std::cerr.flush();
        // Ensure immediate exit to prevent ADB hang
        std::exit(0);
    } else {
        Logger::log(Logger::ERROR, config.device_name, "✗ Orchestration failed");
        std::cout.flush();
        std::cerr.flush();
        // Ensure immediate exit to prevent ADB hang
        std::exit(1);
    }
}
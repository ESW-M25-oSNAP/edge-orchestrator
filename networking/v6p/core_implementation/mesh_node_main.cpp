// mesh_node_main.cpp - Main program to run bid and feedback listeners
#include "mesh_network.h"
#include <iostream>
#include <csignal>
#include <atomic>

std::atomic<bool> g_running(true);

void signal_handler(int signal) {
    if (signal == SIGINT || signal == SIGTERM) {
        g_running = false;
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <config_file>" << std::endl;
        std::cerr << "Example: " << argv[0] << " /data/local/tmp/mesh_network/device_config.json" << std::endl;
        return 1;
    }
    
    std::string config_file = argv[1];
    std::string mesh_dir = "/data/local/tmp/mesh_network";
    std::string npu_flag_file = mesh_dir + "/npu_free.flag";
    std::string multilin_bin = "/data/local/tmp/multilin";
    
    // Load configuration
    DeviceConfig config;
    if (!config.load_from_file(config_file)) {
        std::cerr << "Failed to load config: " << config_file << std::endl;
        return 1;
    }
    
    // Set up logging
    Logger::set_log_file(mesh_dir + "/mesh_node.log");
    Logger::log(Logger::INFO, config.device_name, "=== Mesh Node Starting ===");
    Logger::log(Logger::INFO, config.device_name, "Device: " + config.device_name);
    Logger::log(Logger::INFO, config.device_name, "Has NPU: " + std::string(config.has_npu ? "true" : "false"));
    Logger::log(Logger::INFO, config.device_name, "Peers: " + std::to_string(config.peers.size()));
    
    // Initialize components
    MetricsCollector metrics(config_file, npu_flag_file);
    MultiLinUCBSolver solver(multilin_bin);
    
    // Create and start listeners
    BidListener bid_listener(config, metrics, solver);
    FeedbackListener feedback_listener(config, solver);
    
    // Set up signal handlers
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);
    
    // Start listeners
    bid_listener.start();
    feedback_listener.start();
    
    Logger::log(Logger::INFO, config.device_name, "✓ All listeners started");
    Logger::log(Logger::INFO, config.device_name, "Press Ctrl+C to stop");
    
    // Main loop
    while (g_running) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    
    // Graceful shutdown
    Logger::log(Logger::INFO, config.device_name, "Shutting down...");
    bid_listener.stop();
    feedback_listener.stop();
    
    Logger::log(Logger::INFO, config.device_name, "=== Mesh Node Stopped ===");
    
    return 0;
}
#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <array>
#include <memory>
#include <stdexcept>
#include <cstdio>

// Device information structure
struct DeviceInfo {
    std::string device_id;
    std::string ip_address;
    std::string status;
    std::string last_seen;
    int message_count;
    std::string latest_message;
    std::string color;
};

// ANSI color codes
const std::string RESET = "\033[0m";
const std::string GREEN = "\033[32m";
const std::string YELLOW = "\033[33m";
const std::string RED = "\033[31m";
const std::string BLUE = "\033[34m";
const std::string CYAN = "\033[36m";
const std::string MAGENTA = "\033[35m";
const std::string WHITE = "\033[37m";
const std::string BOLD = "\033[1m";

// Device color mapping
std::string get_device_color(int index) {
    const std::string colors[] = {GREEN, CYAN, YELLOW, MAGENTA, BLUE};
    return colors[index % 5];
}

// Clear screen
void clear_screen() {
    std::cout << "\033[2J\033[1;1H";
}

// Get current timestamp
std::string get_timestamp() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%H:%M:%S");
    return ss.str();
}

// Execute shell command and return output
std::string exec_command(const std::string& cmd) {
    std::array<char, 128> buffer;
    std::string result;
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd.c_str(), "r"), pclose);
    
    if (!pipe) {
        throw std::runtime_error("popen() failed!");
    }
    
    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    
    return result;
}

// Parse device information from ADB devices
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

// Get device IP address
std::string get_device_ip(const std::string& device_id) {
    try {
        std::string cmd = "adb -s " + device_id + " shell ip addr show wlan0 2>/dev/null | grep 'inet ' | awk '{print $2}' | cut -d/ -f1";
        std::string ip = exec_command(cmd);
        
        // Trim whitespace
        ip.erase(0, ip.find_first_not_of(" \n\r\t"));
        ip.erase(ip.find_last_not_of(" \n\r\t") + 1);
        
        return ip.empty() ? "N/A" : ip;
    } catch (const std::exception& e) {
        return "N/A";
    }
}

// Get latest log entry for device
// FIX: Checks both mesh_node.log and orchestrator.log
std::string get_latest_log(const std::string& device_id) {
    try {
        // Concatenate logs and take the last line
        std::string cmd = "adb -s " + device_id + " shell 'cat /data/local/tmp/mesh_network/mesh_node.log /data/local/tmp/mesh_network/orchestrator.log 2>/dev/null | tail -1'";
        std::string log = exec_command(cmd);
        
        // Trim whitespace
        log.erase(0, log.find_first_not_of(" \n\r\t"));
        log.erase(log.find_last_not_of(" \n\r\t") + 1);
        
        return log.empty() ? "No logs" : log;
    } catch (const std::exception& e) {
        return "Error reading log";
    }
}

// Get message count for device
// FIX: Counts lines in both log files
int get_message_count(const std::string& device_id) {
    try {
        std::string cmd = "adb -s " + device_id + " shell 'cat /data/local/tmp/mesh_network/mesh_node.log /data/local/tmp/mesh_network/orchestrator.log 2>/dev/null | wc -l'";
        std::string count_str = exec_command(cmd);
        
        count_str.erase(0, count_str.find_first_not_of(" \n\r\t"));
        count_str.erase(count_str.find_last_not_of(" \n\r\t") + 1);
        
        return count_str.empty() ? 0 : std::stoi(count_str);
    } catch (const std::exception&) {
        return 0;
    }
}

// Display device information
void display_devices(const std::vector<DeviceInfo>& devices) {
    clear_screen();
    
    std::cout << BOLD << CYAN;
    std::cout << "╔════════════════════════════════════════════════════════════════════════════════╗\n";
    std::cout << "║                      MESH NETWORK DEVICE MONITOR                              ║\n";
    std::cout << "╚════════════════════════════════════════════════════════════════════════════════╝\n";
    std::cout << RESET;
    
    std::cout << YELLOW << "Last Update: " << get_timestamp() << RESET;
    std::cout << " | " << GREEN << "Connected Devices: " << devices.size() << RESET << "\n\n";
    
    if (devices.empty()) {
        std::cout << RED << "No devices connected. Please connect devices via ADB.\n" << RESET;
        std::cout << YELLOW << "\nPlease connect devices using 'adb connect <ip_address>'" << RESET << std::endl;
        return;
    }
    
    // Table header
    std::cout << BOLD;
    std::cout << std::left 
              << std::setw(20) << "DEVICE ID"
              << std::setw(18) << "IP ADDRESS"
              << std::setw(10) << "STATUS"
              << std::setw(10) << "MESSAGES"
              << "LATEST LOG\n";
    std::cout << std::string(100, '-') << "\n";
    std::cout << RESET;
    
    // Device rows
    for (const auto& device : devices) {
        std::string status_color = device.status == "online" ? GREEN : RED;
        
        std::cout << device.color << std::left
                  << std::setw(20) << device.device_id
                  << std::setw(18) << device.ip_address << RESET
                  << status_color << std::setw(10) << device.status << RESET
                  << std::setw(10) << device.message_count
                  << device.color << device.latest_message.substr(0, 50) << RESET;
        
        if (device.latest_message.length() > 50) {
            std::cout << "...";
        }
        std::cout << "\n";
    }
    
    std::cout << "\n" << CYAN;
    std::cout << "Press Ctrl+C to exit | Refreshing every 2 seconds...\n";
    std::cout << RESET;
}

// Main monitoring loop
void monitor_devices() {
    while (true) {
        std::vector<std::string> device_ids = get_connected_devices();
        std::vector<DeviceInfo> devices;
        
        int device_index = 0;
        for (const auto& device_id : device_ids) {
            DeviceInfo info;
            info.device_id = device_id;
            info.ip_address = get_device_ip(device_id);
            info.status = "online";
            info.last_seen = get_timestamp();
            info.message_count = get_message_count(device_id);
            info.latest_message = get_latest_log(device_id);
            info.color = get_device_color(device_index++);
            
            devices.push_back(info);
        }
        
        display_devices(devices);
        
        std::this_thread::sleep_for(std::chrono::seconds(2));
    }
}

int main() {
    std::cout << BOLD << GREEN;
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗\n";
    std::cout << "║     Mesh Network Live Monitor - Starting...                   ║\n";
    std::cout << "╚════════════════════════════════════════════════════════════════╝\n\n";
    std::cout << RESET;
    
    std::cout << "Checking for connected devices...\n\n";
    
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    try {
        monitor_devices();
    } catch (const std::exception& e) {
        std::cerr << RED << "Error: " << e.what() << RESET << std::endl;
        return 1;
    }
    
    return 0;
}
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
#include <map>
#include <mutex>
#include <atomic>
#include <csignal>

// Device information structure
struct DeviceInfo {
    std::string device_id;
    std::string ip_address;
    std::string status;
    std::string last_seen;
    int message_count;
    int last_line_read;  // Track which line we last read
    std::string latest_message;
    std::string color;
    float cpu_load;
    float ram_usage;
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
const std::string BRIGHT_GREEN = "\033[92m";
const std::string BRIGHT_CYAN = "\033[96m";
const std::string BRIGHT_YELLOW = "\033[93m";
const std::string BRIGHT_MAGENTA = "\033[95m";
const std::string BRIGHT_BLUE = "\033[94m";
const std::string DIM = "\033[2m";

// Global state for streaming logs
std::mutex log_mutex;
std::atomic<bool> keep_running(true);

// Device color mapping (brighter colors for better visibility)
std::string get_device_color(int index) {
    const std::string colors[] = {BRIGHT_GREEN, BRIGHT_CYAN, BRIGHT_YELLOW, BRIGHT_MAGENTA, BRIGHT_BLUE};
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

// Get CPU load from device
float get_cpu_load(const std::string& device_id) {
    try {
        std::string cmd = "adb -s " + device_id + " shell 'cat /proc/stat 2>/dev/null | head -1'";
        std::string stat = exec_command(cmd);
        
        // Parse cpu line: cpu user nice system idle ...
        std::istringstream iss(stat);
        std::string cpu_label;
        long user, nice, system, idle;
        iss >> cpu_label >> user >> nice >> system >> idle;
        
        long total = user + nice + system + idle;
        if (total > 0) {
            return ((float)(total - idle) / total) * 100.0f;
        }
    } catch (const std::exception&) {}
    return 0.0f;
}

// Get RAM usage from device
float get_ram_usage(const std::string& device_id) {
    try {
        std::string cmd = "adb -s " + device_id + " shell 'cat /proc/meminfo 2>/dev/null | head -3'";
        std::string meminfo = exec_command(cmd);
        
        long total = 0, free = 0, available = 0;
        std::istringstream iss(meminfo);
        std::string line;
        
        while (std::getline(iss, line)) {
            if (line.find("MemTotal") != std::string::npos) {
                sscanf(line.c_str(), "MemTotal: %ld", &total);
            } else if (line.find("MemFree") != std::string::npos) {
                sscanf(line.c_str(), "MemFree: %ld", &free);
            } else if (line.find("MemAvailable") != std::string::npos) {
                sscanf(line.c_str(), "MemAvailable: %ld", &available);
            }
        }
        
        if (total > 0) {
            long used = total - available;
            return ((float)used / total) * 100.0f;
        }
    } catch (const std::exception&) {}
    return 0.0f;
}

// Stream new log lines from device
std::vector<std::string> get_new_log_lines(const std::string& device_id, int& last_line_read) {
    std::vector<std::string> new_lines;
    
    try {
        // Get total line count
        int total_lines = get_message_count(device_id);
        
        if (total_lines > last_line_read) {
            // Read only new lines (from last_line_read+1 onwards)
            int lines_to_read = total_lines - last_line_read;
            std::string cmd = "adb -s " + device_id + " shell 'cat /data/local/tmp/mesh_network/mesh_node.log /data/local/tmp/mesh_network/orchestrator.log 2>/dev/null | tail -" + std::to_string(lines_to_read) + "'";
            std::string output = exec_command(cmd);
            
            std::istringstream stream(output);
            std::string line;
            
            while (std::getline(stream, line)) {
                if (!line.empty()) {
                    new_lines.push_back(line);
                }
            }
            
            last_line_read = total_lines;
        }
    } catch (const std::exception& e) {
        // Ignore errors
    }
    
    return new_lines;
}

// Parse and format log line with enhancements
std::string format_log_line(const std::string& line, const std::string& device_color, const std::string& device_id) {
    std::ostringstream formatted;
    
    // Extract timestamp if present
    std::string timestamp = "";
    std::string rest = line;
    
    if (line.length() > 19 && line[4] == '-' && line[7] == '-' && line[10] == ' ') {
        timestamp = line.substr(0, 19);  // "YYYY-MM-DD HH:MM:SS"
        rest = line.substr(20);
    }
    
    formatted << DIM << timestamp << RESET << " ";
    formatted << device_color << "[" << device_id << "]" << RESET << " ";
    
    // Highlight different log types
    if (rest.find("[BID]") != std::string::npos || rest.find("Bid") != std::string::npos || 
        rest.find("score:") != std::string::npos || rest.find("bid") != std::string::npos) {
        formatted << YELLOW << rest << RESET;
    } else if (rest.find("[ORCH]") != std::string::npos || rest.find("Orchestrat") != std::string::npos ||
               rest.find("Winner") != std::string::npos || rest.find("WINNER") != std::string::npos) {
        formatted << CYAN << rest << RESET;
    } else if (rest.find("[NPU EXEC]") != std::string::npos || rest.find("NPU") != std::string::npos) {
        formatted << MAGENTA << rest << RESET;
    } else if (rest.find("[CPU EXEC]") != std::string::npos) {
        formatted << BLUE << rest << RESET;
    } else if (rest.find("[FDBK]") != std::string::npos || rest.find("Feedback") != std::string::npos) {
        formatted << GREEN << rest << RESET;
    } else if (rest.find("[ERROR]") != std::string::npos || rest.find("Error") != std::string::npos || 
               rest.find("Failed") != std::string::npos) {
        formatted << RED << rest << RESET;
    } else if (rest.find("CPU Load:") != std::string::npos || rest.find("cpu_load") != std::string::npos ||
               rest.find("RAM") != std::string::npos || rest.find("ram") != std::string::npos) {
        formatted << BRIGHT_YELLOW << rest << RESET;
    } else {
        formatted << rest;
    }
    
    return formatted.str();
}

// Display device information in header (once)
void display_full_header(const std::vector<DeviceInfo>& devices) {
    std::cout << BOLD << CYAN;
    std::cout << "╔════════════════════════════════════════════════════════════════════════════════╗\n";
    std::cout << "║                   MESH NETWORK LIVE STREAM MONITOR                            ║\n";
    std::cout << "╚════════════════════════════════════════════════════════════════════════════════╝\n";
    std::cout << RESET;
    
    std::cout << YELLOW << "Time: " << get_timestamp() << RESET;
    std::cout << " | " << GREEN << "Devices: " << devices.size() << RESET;
    
    // Show device status with CPU/RAM
    std::cout << " | ";
    for (size_t i = 0; i < devices.size(); i++) {
        if (i > 0) std::cout << ", ";
        std::cout << devices[i].color << devices[i].device_id.substr(0, 8) << RESET;
        std::cout << " (CPU:" << std::fixed << std::setprecision(0) << devices[i].cpu_load << "%";
        std::cout << " RAM:" << std::fixed << std::setprecision(0) << devices[i].ram_usage << "%)";
    }
    
    std::cout << "\n" << std::string(90, '-') << "\n" << std::flush;
}

// Update only the status line (no full header)
void update_status_line(const std::vector<DeviceInfo>& devices) {
    std::cout << "\r" << YELLOW << "Time: " << get_timestamp() << RESET;
    std::cout << " | " << GREEN << "Devices: " << devices.size() << RESET;
    
    // Show device status with CPU/RAM
    std::cout << " | ";
    for (size_t i = 0; i < devices.size(); i++) {
        if (i > 0) std::cout << ", ";
        std::cout << devices[i].color << devices[i].device_id.substr(0, 8) << RESET;
        std::cout << " (CPU:" << std::fixed << std::setprecision(0) << devices[i].cpu_load << "%";
        std::cout << " RAM:" << std::fixed << std::setprecision(0) << devices[i].ram_usage << "%)";
    }
    
    std::cout << "          " << std::flush;  // Clear any trailing characters
}

// Main monitoring loop with live streaming
void monitor_devices() {
    std::map<std::string, int> device_line_trackers;  // Track last line read per device
    bool first_run = true;
    
    while (keep_running) {
        std::vector<std::string> device_ids = get_connected_devices();
        std::vector<DeviceInfo> devices;
        
        if (device_ids.empty()) {
            if (first_run) {
                std::cout << RED << "No devices connected. Please connect devices via ADB.\n" << RESET;
                std::cout << YELLOW << "Waiting for devices...\n" << RESET << std::flush;
                first_run = false;
            }
            std::this_thread::sleep_for(std::chrono::seconds(2));
            continue;
        }
        
        // Update header every 10 iterations (~10 seconds)
        static int iteration_counter = 0;
        if (first_run || iteration_counter % 10 == 0) {
            int device_index = 0;
            for (const auto& device_id : device_ids) {
                DeviceInfo info;
                info.device_id = device_id;
                info.ip_address = get_device_ip(device_id);
                info.status = "online";
                info.cpu_load = get_cpu_load(device_id);
                info.ram_usage = get_ram_usage(device_id);
                info.color = get_device_color(device_index++);
                
                // Initialize tracker if new device
                if (device_line_trackers.find(device_id) == device_line_trackers.end()) {
                    device_line_trackers[device_id] = 0;
                }
                
                devices.push_back(info);
            }
            
            if (first_run) {
                clear_screen();
                display_full_header(devices);
                first_run = false;
            } else {
                // Just update the status line
                update_status_line(devices);
            }
        } else {
            // Update status line on non-header iterations
            int device_index = 0;
            for (const auto& device_id : device_ids) {
                DeviceInfo info;
                info.device_id = device_id;
                info.cpu_load = get_cpu_load(device_id);
                info.ram_usage = get_ram_usage(device_id);
                info.color = get_device_color(device_index++);
                devices.push_back(info);
            }
            update_status_line(devices);
        }
        iteration_counter++;
        
        // Stream new log lines from all devices
        int device_index = 0;
        bool printed_newline = false;
        for (const auto& device_id : device_ids) {
            std::string color = get_device_color(device_index++);
            std::vector<std::string> new_lines = get_new_log_lines(device_id, device_line_trackers[device_id]);
            
            std::lock_guard<std::mutex> lock(log_mutex);
            for (const auto& line : new_lines) {
                if (!printed_newline) {
                    std::cout << "\n";  // Move to new line after status update
                    printed_newline = true;
                }
                std::cout << format_log_line(line, color, device_id.substr(0, 8)) << "\n" << std::flush;
            }
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

int main() {
    // Setup signal handler for graceful exit
    signal(SIGINT, [](int) { keep_running = false; });
    
    std::cout << BOLD << GREEN;
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗\n";
    std::cout << "║     Mesh Network Live Stream Monitor - Starting...            ║\n";
    std::cout << "║     Streaming ALL device logs in real-time...                 ║\n";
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
    
    std::cout << "\n" << YELLOW << "Monitor stopped gracefully.\n" << RESET;
    return 0;
}
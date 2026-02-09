// mesh_network.cpp - Core implementation
#include "mesh_network.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cstring>
#include <ctime>
#include <chrono>
#include <algorithm>
#include <array>
#include <vector>
#include <memory>
#include <cfloat> 
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <csignal>
#include <sys/wait.h>

// JSON parsing helper
namespace json {
    std::string get_string(const std::string& json, const std::string& key) {
        size_t pos = json.find("\"" + key + "\"");
        if (pos == std::string::npos) return "";
        pos = json.find(":", pos);
        if (pos == std::string::npos) return "";
        pos = json.find("\"", pos);
        if (pos == std::string::npos) return "";
        size_t end = json.find("\"", pos + 1);
        return json.substr(pos + 1, end - pos - 1);
    }
    
    bool get_bool(const std::string& json, const std::string& key) {
        size_t pos = json.find("\"" + key + "\"");
        if (pos == std::string::npos) return false;
        pos = json.find(":", pos);
        if (pos == std::string::npos) return false;
        return json.find("true", pos) != std::string::npos && 
               json.find("true", pos) < json.find(",", pos);
    }
    
    int get_int(const std::string& json, const std::string& key, int default_val = 0) {
        size_t pos = json.find("\"" + key + "\"");
        if (pos == std::string::npos) return default_val;
        pos = json.find(":", pos);
        if (pos == std::string::npos) return default_val;
        
        // Skip whitespace
        while (pos < json.length() && (json[pos] == ':' || json[pos] == ' ' || json[pos] == '\t')) pos++;
        
        size_t end = pos;
        while (end < json.length() && json[end] >= '0' && json[end] <= '9') end++;
        
        if (end > pos) {
            try {
                return std::stoi(json.substr(pos, end - pos));
            } catch (...) {
                return default_val;
            }
        }
        return default_val;
    }
}

// ============================================================================
// DeviceConfig Implementation
// ============================================================================

bool DeviceConfig::load_from_file(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        Logger::log(Logger::ERROR, "", "Failed to open config: " + filepath);
        return false;
    }
    
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string json_str = buffer.str();
    
    device_name = json::get_string(json_str, "device_name");
    has_npu = json::get_bool(json_str, "has_npu");
    
    // Load listening ports for this device (with defaults)
    bid_listen_port = json::get_int(json_str, "bid_listen_port", 5001);
    response_listen_port = json::get_int(json_str, "response_listen_port", 5002);
    feedback_listen_port = json::get_int(json_str, "feedback_listen_port", 5003);
    exec_listen_port = json::get_int(json_str, "exec_listen_port", 5004);
    
    size_t peers_pos = json_str.find("\"peers\"");
    if (peers_pos != std::string::npos) {
        size_t start = json_str.find("[", peers_pos);
        size_t end = json_str.find("]", start);
        std::string peers_str = json_str.substr(start, end - start);
        
        size_t pos = 0;
        while ((pos = peers_str.find("{", pos)) != std::string::npos) {
            size_t obj_end = peers_str.find("}", pos);
            std::string peer_obj = peers_str.substr(pos, obj_end - pos);
            
            PeerInfo peer;
            peer.name = json::get_string(peer_obj, "name");
            peer.ip = json::get_string(peer_obj, "ip");
            
            // Load peer ports (with defaults)
            peer.bid_port = json::get_int(peer_obj, "bid_port", 5001);
            peer.response_port = json::get_int(peer_obj, "response_port", 5002);
            peer.feedback_port = json::get_int(peer_obj, "feedback_port", 5003);
            peer.exec_port = json::get_int(peer_obj, "exec_port", 5004);
            
            if (!peer.name.empty() && !peer.ip.empty()) {
                peers.push_back(peer);
            }
            
            pos = obj_end + 1;
        }
    }
    
    return true;
}

// ============================================================================
// BidRequest/Response Serialization
// ============================================================================

std::string BidRequest::serialize() const {
    std::ostringstream oss;
    oss << "BID_REQUEST|from:" << from_device 
        << "|prompt_length:" << prompt_length
        << "|prompt:" << prompt;
    return oss.str();
}

BidRequest BidRequest::parse(const std::string& data) {
    BidRequest req;
    size_t pos;
    
    if ((pos = data.find("from:")) != std::string::npos) {
        size_t end = data.find("|", pos);
        req.from_device = data.substr(pos + 5, end - pos - 5);
    }
    
    if ((pos = data.find("prompt_length:")) != std::string::npos) {
        size_t end = data.find("|", pos);
        req.prompt_length = std::stoi(data.substr(pos + 14, end - pos - 14));
    }
    
    if ((pos = data.find("prompt:")) != std::string::npos) {
        req.prompt = data.substr(pos + 7);
    }
    
    return req;
}

std::string BidResponse::serialize() const {
    std::ostringstream oss;
    oss << "BID_RESPONSE|device:" << device_name
        << "|bid_id:" << bid_id
        << "|score:" << score
        << "|has_npu:" << (has_npu ? "true" : "false")
        << "|free_npu:" << (free_npu ? "true" : "false")
        << "|pred_tokens:" << pred_tokens;
    return oss.str();
}

BidResponse BidResponse::parse(const std::string& data) {
    BidResponse resp;
    size_t pos;
    
    if ((pos = data.find("device:")) != std::string::npos) {
        size_t end = data.find("|", pos);
        resp.device_name = data.substr(pos + 7, end - pos - 7);
    }
    
    if ((pos = data.find("bid_id:")) != std::string::npos) {
        size_t end = data.find("|", pos);
        resp.bid_id = data.substr(pos + 7, end - pos - 7);
    }
    
    if ((pos = data.find("score:")) != std::string::npos) {
        size_t end = data.find("|", pos);
        resp.score = std::stof(data.substr(pos + 6, end - pos - 6));
    }
    
    if ((pos = data.find("has_npu:")) != std::string::npos) {
        resp.has_npu = data.find("true", pos) != std::string::npos &&
                       data.find("true", pos) < data.find("|", pos);
    }
    
    if ((pos = data.find("free_npu:")) != std::string::npos) {
        resp.free_npu = data.find("true", pos) != std::string::npos &&
                        data.find("true", pos) < data.find("|", pos);
    }
    
    if ((pos = data.find("pred_tokens:")) != std::string::npos) {
        size_t end = data.find("|", pos);
        if (end == std::string::npos) end = data.length();
        resp.pred_tokens = std::stoi(data.substr(pos + 12, end - pos - 12));
    }
    
    return resp;
}

std::string FeedbackPacket::serialize() const {
    std::ostringstream oss;
    oss << "FEEDBACK|bid_id:" << bid_id
        << "|latency:" << latency
        << "|ttft:" << ttft
        << "|speed:" << speed;
    return oss.str();
}

FeedbackPacket FeedbackPacket::parse(const std::string& data) {
    FeedbackPacket fb;
    size_t pos;
    
    if ((pos = data.find("bid_id:")) != std::string::npos) {
        size_t end = data.find("|", pos);
        fb.bid_id = data.substr(pos + 7, end - pos - 7);
    }
    
    if ((pos = data.find("latency:")) != std::string::npos) {
        size_t end = data.find("|", pos);
        if (end == std::string::npos) end = data.length();
        fb.latency = std::stof(data.substr(pos + 8, end - pos - 8));
    }
    
    if ((pos = data.find("ttft:")) != std::string::npos) {
        size_t end = data.find("|", pos);
        if (end == std::string::npos) end = data.length();
        fb.ttft = std::stof(data.substr(pos + 5, end - pos - 5));
    }
    
    if ((pos = data.find("speed:")) != std::string::npos) {
        size_t end = data.find("|", pos);
        if (end == std::string::npos) end = data.length();
        fb.speed = std::stof(data.substr(pos + 6, end - pos - 6));
    }
    
    return fb;
}

// ============================================================================
// thompsonUCBSolver Implementation
// ============================================================================

thompsonUCBSolver::thompsonUCBSolver(const std::string& bin_path) 
    : bin_path_(bin_path) {}

std::string thompsonUCBSolver::execute_command(const std::string& cmd) {
    std::array<char, 128> buffer;
    std::string result;
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd.c_str(), "r"), pclose);
    
    if (!pipe) {
        return "";
    }
    
    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    
    return result;
}

// Helper to trim strings
static std::string trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (std::string::npos == first) return str;
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, (last - first + 1));
}

float thompsonUCBSolver::score(float cpu_norm, float ram_norm, float prompt_norm,
                               const std::string& prompt, int& pred_tokens) {
    std::ostringstream cmd;
    // IMPORTANT: Pass the prompt to the thompson solver so it can predict tokens
    // LD_LIBRARY_PATH must be correct for the binary to run
    cmd << "export LD_LIBRARY_PATH=/data/local/tmp:$LD_LIBRARY_PATH && "
        << bin_path_ << " score " << cpu_norm << " " << ram_norm << " " 
        << prompt_norm << " \"" << prompt << "\" 2>&1";
    
    std::string output = execute_command(cmd.str());
    
    // Debug logging to see what the binary actually output
    // Logger::log(Logger::DEBUG, "Solver", "Raw output: " + output);

    // Robust Parsing Logic
    std::stringstream ss(output);
    std::string line;
    float last_valid_score = 999999.0f;
    int predicted_tokens = 0;
    bool found_score = false;
    bool found_tokens = false;

    while (std::getline(ss, line)) {
        std::string trimmed = trim(line);
        if (trimmed.empty()) continue;
        
        // Extract predicted tokens from stderr output (e.g., "Predicted tokens: 250")
        if (trimmed.find("Predicted tokens:") != std::string::npos) {
            try {
                size_t pos = trimmed.find(":");
                if (pos != std::string::npos) {
                    std::string token_str = trimmed.substr(pos + 1);
                    predicted_tokens = std::stoi(token_str);
                    found_tokens = true;
                    Logger::log(Logger::DEBUG, "Solver", "Extracted predicted_tokens: " + std::to_string(predicted_tokens));
                }
            } catch (...) {}
        }
        
        // Robustness: Skip warnings AND linker messages
        if (trimmed.find("Warning") != std::string::npos) continue;
        if (trimmed.find("linker") != std::string::npos) continue;
        if (trimmed.find("State saved") != std::string::npos) continue;
        if (trimmed.find("Predicted tokens") != std::string::npos) continue;  // Skip this line from score parsing
        if (trimmed.find("Using default tokens") != std::string::npos) continue;
        if (trimmed.find("Error:") != std::string::npos) continue;

        try {
            size_t pos;
            float val = std::stof(trimmed, &pos);
            if (pos == trimmed.length()) {
                last_valid_score = val;
                found_score = true;
            }
        } catch (...) {}
    }
    
    // Set output parameter with predicted tokens (default 250 if not found)
    pred_tokens = found_tokens ? predicted_tokens : 250;
    // Ensure pred_tokens is never zero
    if (pred_tokens <= 0) {
        pred_tokens = std::max(64, (int)(prompt.length() / 4));
        Logger::log(Logger::WARNING, "Solver", "pred_tokens was zero or invalid; using heuristic fallback: " + std::to_string(pred_tokens));
    }
    if (!found_tokens) {
        Logger::log(Logger::DEBUG, "Solver", "Raw output did not include Predicted tokens; Solver output:\n" + output);
    }
    
    if (found_score) {
        Logger::log(Logger::DEBUG, "Solver", "Score: " + std::to_string(last_valid_score) + ", pred_tokens: " + std::to_string(pred_tokens));
        return last_valid_score;
    }
    
    // If we get here, parsing failed completely, but we still have pred_tokens
    Logger::log(Logger::ERROR, "Solver", "Failed to parse score from output: " + output);
    return 999999.0f;
}

bool thompsonUCBSolver::train(float cpu_norm, float ram_norm, float prompt_norm,
                              float actual_ttft, float actual_speed) {
    std::ostringstream cmd;
    cmd << "export LD_LIBRARY_PATH=/data/local/tmp:$LD_LIBRARY_PATH && "
        << bin_path_ << " train " << cpu_norm << " " << ram_norm << " "
        << prompt_norm << " " << actual_ttft << " " << actual_speed;
    
    std::string output = execute_command(cmd.str());
    return !output.empty();
}

// ============================================================================
// MetricsCollector Implementation
// ============================================================================

MetricsCollector::MetricsCollector(const std::string& config_file,
                                   const std::string& npu_flag_file)
    : config_file_(config_file), npu_flag_file_(npu_flag_file), npu_free_(false) {}

SystemMetrics MetricsCollector::collect() {
    SystemMetrics metrics;
    
    std::ifstream config(config_file_);
    if (config.is_open()) {
        std::stringstream buffer;
        buffer << config.rdbuf();
        std::string json_str = buffer.str();
        metrics.has_npu = json::get_bool(json_str, "has_npu");
    }
    
    std::ifstream flag_file(npu_flag_file_);
    if (flag_file.is_open()) {
        std::string flag_str;
        std::getline(flag_file, flag_str);
        metrics.free_npu = (flag_str == "true");
    } else {
        metrics.free_npu = false;
    }
    
    metrics.cpu_load = get_cpu_load();
    metrics.ram_percent = get_ram_percent();
    
    return metrics;
}

void MetricsCollector::set_npu_free(bool free) {
    std::lock_guard<std::mutex> lock(mutex_);
    npu_free_ = free;
    
    std::ofstream flag_file(npu_flag_file_);
    if (flag_file.is_open()) {
        flag_file << (free ? "true" : "false");
    }
}

bool MetricsCollector::get_npu_free() const {
    return npu_free_.load();
}

float MetricsCollector::get_cpu_load() {
    std::ifstream loadavg("/proc/loadavg");
    if (!loadavg.is_open()) return 0.0f;
    
    float load;
    loadavg >> load;
    
    std::ifstream cpuinfo("/proc/cpuinfo");
    int num_cpus = 0;
    std::string line;
    while (std::getline(cpuinfo, line)) {
        if (line.find("processor") == 0) {
            num_cpus++;
        }
    }
    
    if (num_cpus == 0) num_cpus = 1;
    
    return (load / num_cpus) * 100.0f;
}

float MetricsCollector::get_ram_percent() {
    std::ifstream meminfo("/proc/meminfo");
    if (!meminfo.is_open()) return 0.0f;
    
    long mem_total = 0, mem_available = 0;
    std::string line;
    
    while (std::getline(meminfo, line)) {
        if (line.find("MemTotal:") == 0) {
            std::istringstream iss(line.substr(9));
            iss >> mem_total;
        } else if (line.find("MemAvailable:") == 0) {
            std::istringstream iss(line.substr(13));
            iss >> mem_available;
        }
    }
    
    if (mem_total == 0) return 0.0f;
    
    long mem_used = mem_total - mem_available;
    return (float)mem_used * 100.0f / mem_total;
}

// ============================================================================
// Socket Implementation
// ============================================================================
Socket::Socket() : sockfd_(-1) {}
Socket::~Socket() { close(); }
bool Socket::create() { sockfd_ = socket(AF_INET, SOCK_STREAM, 0); return sockfd_ >= 0; }
bool Socket::set_reuse_addr(bool reuse) { if (!is_valid()) return false; int opt = reuse ? 1 : 0; return setsockopt(sockfd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) >= 0; }
bool Socket::bind(int port) { if (!is_valid()) return false; set_reuse_addr(true); struct sockaddr_in addr; memset(&addr, 0, sizeof(addr)); addr.sin_family = AF_INET; addr.sin_addr.s_addr = INADDR_ANY; addr.sin_port = htons(port); return ::bind(sockfd_, (struct sockaddr*)&addr, sizeof(addr)) >= 0; }
bool Socket::listen(int backlog) { if (!is_valid()) return false; return ::listen(sockfd_, backlog) >= 0; }
bool Socket::connect(const std::string& ip, int port, int timeout_sec) { if (!is_valid()) return false; struct sockaddr_in addr; memset(&addr, 0, sizeof(addr)); addr.sin_family = AF_INET; addr.sin_port = htons(port); if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) <= 0) return false; int flags = fcntl(sockfd_, F_GETFL, 0); fcntl(sockfd_, F_SETFL, flags | O_NONBLOCK); int result = ::connect(sockfd_, (struct sockaddr*)&addr, sizeof(addr)); if (result < 0 && errno != EINPROGRESS) { fcntl(sockfd_, F_SETFL, flags); return false; } struct pollfd pfd; pfd.fd = sockfd_; pfd.events = POLLOUT; int poll_result = poll(&pfd, 1, timeout_sec * 1000); fcntl(sockfd_, F_SETFL, flags); if (poll_result <= 0) return false; int error = 0; socklen_t len = sizeof(error); getsockopt(sockfd_, SOL_SOCKET, SO_ERROR, &error, &len); return error == 0; }
bool Socket::accept(Socket& client_sock) { if (!is_valid()) return false; struct sockaddr_in client_addr; socklen_t addr_len = sizeof(client_addr); int client_fd = ::accept(sockfd_, (struct sockaddr*)&client_addr, &addr_len); if (client_fd < 0) return false; client_sock.close(); client_sock.sockfd_ = client_fd; return true; }
bool Socket::set_timeout(int timeout_sec) { if (!is_valid()) return false; struct timeval tv; tv.tv_sec = timeout_sec; tv.tv_usec = 0; return setsockopt(sockfd_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) >= 0 && setsockopt(sockfd_, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) >= 0; }
bool Socket::send(const std::string& data) { if (!is_valid()) return false; std::string packet = data + "\n"; ssize_t sent = ::send(sockfd_, packet.c_str(), packet.length(), 0); return sent == (ssize_t)packet.length(); }
bool Socket::receive(std::string& data, int timeout_sec) { if (!is_valid()) return false; set_timeout(timeout_sec); char buffer[4096]; ssize_t received = recv(sockfd_, buffer, sizeof(buffer) - 1, 0); if (received <= 0) return false; buffer[received] = '\0'; data = buffer; if (!data.empty() && data.back() == '\n') data.pop_back(); return true; }
void Socket::close() { if (is_valid()) { ::close(sockfd_); sockfd_ = -1; } }

// ============================================================================
// Logger Implementation
// ============================================================================
std::mutex Logger::log_mutex_;
std::string Logger::log_file_;
void Logger::log(Level level, const std::string& device_name, const std::string& message) { std::lock_guard<std::mutex> lock(log_mutex_); auto now = std::chrono::system_clock::now(); std::time_t now_time = std::chrono::system_clock::to_time_t(now); char time_buf[64]; std::strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", std::localtime(&now_time)); const char* level_str[] = {"DEBUG", "INFO", "WARN", "ERROR"}; std::ostringstream oss; oss << time_buf << " [" << device_name << "] [" << level_str[level] << "] " << message << std::endl; std::cout << oss.str(); if (!log_file_.empty()) { std::ofstream log(log_file_, std::ios::app); if (log.is_open()) { log << oss.str(); } } }
void Logger::set_log_file(const std::string& filepath) { log_file_ = filepath; }

// ============================================================================
// BidListener Implementation
// ============================================================================
// (BidListener implementation mostly unchanged, except exec_listener)

BidListener::BidListener(const DeviceConfig& config, MetricsCollector& metrics, thompsonUCBSolver& solver) : config_(config), metrics_(metrics), solver_(solver), running_(false) {}
BidListener::~BidListener() { stop(); }
void BidListener::start() { running_ = true; listener_thread_ = std::thread(&BidListener::listener_loop, this); exec_listener_thread_ = std::thread(&BidListener::exec_listener_loop, this); Logger::log(Logger::INFO, config_.device_name, "Bid listener started on port " + std::to_string(config_.bid_listen_port)); Logger::log(Logger::INFO, config_.device_name, "Exec listener started on port " + std::to_string(config_.exec_listen_port)); }
void BidListener::stop() { running_ = false; if (listener_thread_.joinable()) listener_thread_.join(); if (exec_listener_thread_.joinable()) exec_listener_thread_.join(); Logger::log(Logger::INFO, config_.device_name, "Bid listener stopped"); }
void BidListener::listener_loop() { Socket server_sock; if (!server_sock.create() || !server_sock.bind(config_.bid_listen_port) || !server_sock.listen(5)) { Logger::log(Logger::ERROR, config_.device_name, "Failed to start bid listener on port " + std::to_string(config_.bid_listen_port)); return; } while (running_) { Socket client_sock; if (server_sock.accept(client_sock)) { std::string data; if (client_sock.receive(data, 3)) { if (data.find("BID_REQUEST") != std::string::npos) { BidRequest request = BidRequest::parse(data); handle_bid_request(request); } } client_sock.close(); } std::this_thread::sleep_for(std::chrono::milliseconds(50)); } }

void BidListener::exec_listener_loop() {
    Socket server_sock;
    if (!server_sock.create() || !server_sock.bind(config_.exec_listen_port) || !server_sock.listen(5)) {
        Logger::log(Logger::ERROR, config_.device_name, "Failed to start exec listener on port " + std::to_string(config_.exec_listen_port));
        return;
    }
    Logger::log(Logger::INFO, config_.device_name, "Exec listener successfully bound to port " + std::to_string(config_.exec_listen_port));
    while (running_) {
        Socket client_sock;
        if (server_sock.accept(client_sock)) {
            std::string data;
            if (client_sock.receive(data, 3)) {
                if (data.find("PROMPT_EXEC") != std::string::npos) {
                    // Pass the socket to the handler
                    handle_exec_request(data, client_sock);
                }
            }
            client_sock.close();
        }
    }
}

void BidListener::handle_bid_request(const BidRequest& request) {
    Logger::log(Logger::INFO, config_.device_name, "Received bid request from " + request.from_device);
    SystemMetrics metrics = metrics_.collect();
    auto now = std::chrono::system_clock::now();
    auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    std::string bid_id = "bid_" + std::to_string(millis) + "_" + config_.device_name;
    
    float cpu_norm = metrics.cpu_load / 100.0f;
    float ram_norm = metrics.ram_percent / 100.0f;
    float prompt_norm = request.prompt_length / 1000.0f;
    int pred_tokens = 0;
    float score = solver_.score(cpu_norm, ram_norm, prompt_norm, request.prompt, pred_tokens);
    // Ensure pred_tokens is never zero due to parser or runtime failures
    if (pred_tokens <= 0) {
        pred_tokens = std::max(64, (int)(request.prompt.length() / 4));
        Logger::log(Logger::WARNING, config_.device_name, "pred_tokens was zero; applied heuristic fallback: " + std::to_string(pred_tokens));
    }
    
    PendingBid pending;
    pending.bid_id = bid_id;
    pending.cpu_norm = cpu_norm;
    pending.ram_norm = ram_norm;
    pending.prompt_norm = prompt_norm;
    pending.timestamp = now;
    
    { std::lock_guard<std::mutex> lock(pending_bids_mutex_); pending_bids_[bid_id] = pending; }
    
    BidResponse response;
    response.device_name = config_.device_name;
    response.bid_id = bid_id;
    response.score = score;
    response.has_npu = metrics.has_npu;
    response.free_npu = metrics.free_npu;
    response.pred_tokens = pred_tokens;
    
    // Enhanced logging with CPU/RAM metrics
    std::ostringstream metrics_log;
    metrics_log << "[BID] Calculated score: " << std::fixed << std::setprecision(2) << score 
                << " | CPU: " << (metrics.cpu_load) << "% | RAM: " << (metrics.ram_percent) 
                << "% | Tokens: " << pred_tokens << " | NPU: " << (metrics.free_npu ? "Free" : "Busy");
    Logger::log(Logger::INFO, config_.device_name, metrics_log.str());
    
    std::string orchestrator_ip;
    int orchestrator_response_port = 5002; // default
    for (const auto& peer : config_.peers) { 
        if (peer.name == request.from_device) { 
            orchestrator_ip = peer.ip; 
            orchestrator_response_port = peer.response_port;
            break; 
        } 
    }
    if (orchestrator_ip.empty() && request.from_device == config_.device_name) { 
        orchestrator_ip = "127.0.0.1"; 
        orchestrator_response_port = config_.response_listen_port;
    }
    
    if (orchestrator_ip.empty()) { Logger::log(Logger::WARNING, config_.device_name, "Could not find IP for orchestrator: " + request.from_device); return; }
    
    if (send_bid_response(orchestrator_ip, orchestrator_response_port, response)) { Logger::log(Logger::INFO, config_.device_name, "Bid sent successfully to " + orchestrator_ip + ":" + std::to_string(orchestrator_response_port)); }
    else { Logger::log(Logger::ERROR, config_.device_name, "Failed to send bid"); }
}

// In mesh_network.cpp, update the signature and logic
void BidListener::handle_exec_request(const std::string& request, Socket& client_sock) {
    size_t pos;
    std::string mode, prompt;
    if ((pos = request.find("mode:")) != std::string::npos) { 
        size_t end = request.find("|", pos); 
        mode = request.substr(pos + 5, end - pos - 5); 
    }
    if ((pos = request.find("prompt:")) != std::string::npos) { 
        prompt = request.substr(pos + 7); 
    }
    
    std::cout << "\n\033[1;36m⚙ Execution started on " << config_.device_name << " (REMOTE VALIDATION)\033[0m\n";
    std::cout.flush();

    Logger::log(Logger::INFO, config_.device_name, "Executing prompt in " + mode + " mode (Validation Mode)");

    // REMOVE .detach() and execute synchronously
    if (mode == "NPU") { 
        execute_npu_prompt(prompt); 
    }
    else if (mode == "CPU") { 
        execute_cpu_prompt(prompt); 
    }

    // Send the completion signal before the socket is closed
    client_sock.send("EXEC_COMPLETE");
    Logger::log(Logger::INFO, config_.device_name, "Execution finished, sent EXEC_COMPLETE");
}

bool BidListener::send_bid_response(const std::string& orchestrator_ip, int port, const BidResponse& response) {
    Socket sock;
    if (!sock.create()) return false;
    if (!sock.connect(orchestrator_ip, port, 1)) return false;
    bool result = sock.send(response.serialize());
    sock.close();
    return result;
}

void BidListener::execute_npu_prompt(const std::string& prompt) {
    Logger::log(Logger::INFO, config_.device_name, "[NPU EXEC] Starting NPU execution...");
    metrics_.set_npu_free(false);
    std::string formatted = "<|begin_of_text|><|start_header_id|>user<|end_header_id|>\n\n" + prompt + "<|eot_id|><|start_header_id|>assistant<|end_header_id|>";
    std::ostringstream cmd;
    // FIX: Using absolute path to prevent dynamic linking errors
    cmd << "cd /data/local/tmp/genie-bundle && "
        << "export LD_LIBRARY_PATH=/data/local/tmp/genie-bundle && "
        << "export ADSP_LIBRARY_PATH=/data/local/tmp/genie-bundle/hexagon-v75/unsigned && "
        << "./genie-t2t-run -c genie_config.json -p \"" << formatted << "\" 2>&1";
    
    FILE* pipe = popen(cmd.str().c_str(), "r");
    if (pipe) { 
        char buffer[256];
        bool logged_generation = false;
        while (fgets(buffer, sizeof(buffer), pipe)) {
            // Log only key milestones, not every line of output
            if (!logged_generation) {
                std::string check(buffer);
                if (check.find("Generating") != std::string::npos) {
                    Logger::log(Logger::INFO, config_.device_name, "[NPU EXEC] Model loaded, generation started");
                    logged_generation = true;
                }
            }
        }
        pclose(pipe); 
        Logger::log(Logger::INFO, config_.device_name, "[NPU EXEC] ✓ Execution completed"); 
    }
    metrics_.set_npu_free(true);
}

void BidListener::execute_cpu_prompt(const std::string& prompt) {
    Logger::log(Logger::INFO, config_.device_name, "[CPU EXEC] Starting CPU execution...");

    // Run llama-cli directly (remove -no-cnv so we get better outputs).
    // Because interactive mode is used we will watch stdout/stderr and send SIGINT
    // after generation finishes (detected via inactivity after generation start).

    int pipefd[2];
    if (pipe(pipefd) != 0) {
        Logger::log(Logger::ERROR, config_.device_name, "[CPU EXEC] Failed to create pipe");
        return;
    }

    pid_t pid = fork();
    if (pid < 0) {
        Logger::log(Logger::ERROR, config_.device_name, "[CPU EXEC] Failed to fork");
        close(pipefd[0]); close(pipefd[1]);
        return;
    }

    if (pid == 0) {
        // Child: redirect stdout/stderr to pipe and exec the binary
        dup2(pipefd[1], STDOUT_FILENO);
        dup2(pipefd[1], STDERR_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);

        chdir("/data/local/tmp/cppllama-bundle/llama.cpp");
        setenv("LD_LIBRARY_PATH", "/data/local/tmp/cppllama-bundle/llama.cpp/build/bin", 1);

        // Build argv (pass prompt as a separate arg to avoid shell quoting issues)
        char* argv[] = {
            (char*)"./build/bin/llama-cli",
            (char*)"-m",
            (char*)"models/llama-3.2-3b-instruct-q4_k_m.gguf",
            (char*)"-p",
            const_cast<char*>(prompt.c_str()),
            (char*)"--temp",
            (char*)"0",
            NULL
        };

        execvp(argv[0], argv);
        _exit(127);
    }

    // Parent: read from pipe and monitor for generation completion
    close(pipefd[1]);
    int flags = fcntl(pipefd[0], F_GETFL, 0);
    fcntl(pipefd[0], F_SETFL, flags | O_NONBLOCK);

    std::string rem;
    char buf[4096];
    bool logged_generation = false;
    bool sent_sigint = false;
    auto last_activity = std::chrono::steady_clock::now();
    const auto inactivity_threshold = std::chrono::milliseconds(800);
    const auto overall_timeout = std::chrono::seconds(300);
    auto start_time = std::chrono::steady_clock::now();
    int status = 0;

    while (true) {
        ssize_t n = read(pipefd[0], buf, sizeof(buf));
        if (n > 0) {
            last_activity = std::chrono::steady_clock::now();
            rem.append(buf, buf + n);

            size_t pos;
            while ((pos = rem.find('\n')) != std::string::npos) {
                std::string line = rem.substr(0, pos);
                if (!line.empty() && line.back() == '\r') line.pop_back();

                // Log generation start milestone
                if (!logged_generation && line.rfind("generate:", 0) == 0) {
                    Logger::log(Logger::INFO, config_.device_name, "[CPU EXEC] Model loaded, generation started");
                    logged_generation = true;
                }

                rem.erase(0, pos + 1);
            }
            continue;
        }

        // Check if child has exited
        pid_t w = waitpid(pid, &status, WNOHANG);
        if (w == pid) break;

        auto now = std::chrono::steady_clock::now();

        // If we have seen generation start and there has been inactivity, send SIGINT
        if (logged_generation && !sent_sigint && (now - last_activity) > inactivity_threshold) {
            Logger::log(Logger::INFO, config_.device_name, "[CPU EXEC] Inactivity detected, sending SIGINT to llama-cli to terminate interactive mode");
            kill(pid, SIGINT);
            sent_sigint = true;
        }

        // Safety: overall timeout
        if ((now - start_time) > overall_timeout) {
            Logger::log(Logger::ERROR, config_.device_name, "[CPU EXEC] timeout reached, killing process");
            kill(pid, SIGKILL);
            waitpid(pid, &status, 0);
            break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // Drain remaining output
    while (true) {
        ssize_t n = read(pipefd[0], buf, sizeof(buf));
        if (n > 0) {
            rem.append(buf, buf + n);
            size_t pos;
            while ((pos = rem.find('\n')) != std::string::npos) {
                std::string line = rem.substr(0, pos);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                rem.erase(0, pos + 1);
            }
        } else break;
    }

    close(pipefd[0]);

    if (!logged_generation) {
        Logger::log(Logger::WARNING, config_.device_name, "[CPU EXEC] No generation start marker seen");
    }
    Logger::log(Logger::INFO, config_.device_name, "[CPU EXEC] ✓ Execution completed");
}

// ============================================================================
// FeedbackListener Implementation
// ============================================================================
FeedbackListener::FeedbackListener(const DeviceConfig& config, thompsonUCBSolver& solver) : config_(config), solver_(solver), running_(false) {}
FeedbackListener::~FeedbackListener() { stop(); }
void FeedbackListener::start() { running_ = true; listener_thread_ = std::thread(&FeedbackListener::listener_loop, this); Logger::log(Logger::INFO, config_.device_name, "Feedback listener started on port " + std::to_string(config_.feedback_listen_port)); }
void FeedbackListener::stop() { running_ = false; if (listener_thread_.joinable()) listener_thread_.join(); Logger::log(Logger::INFO, config_.device_name, "Feedback listener stopped"); }
void FeedbackListener::add_pending_bid(const PendingBid& bid) { std::lock_guard<std::mutex> lock(pending_bids_mutex_); pending_bids_[bid.bid_id] = bid; }
void FeedbackListener::listener_loop() { Socket server_sock; if (!server_sock.create() || !server_sock.bind(config_.feedback_listen_port) || !server_sock.listen(5)) { Logger::log(Logger::ERROR, config_.device_name, "Failed to start feedback listener on port " + std::to_string(config_.feedback_listen_port)); return; } while (running_) { Socket client_sock; if (server_sock.accept(client_sock)) { std::string data; if (client_sock.receive(data, 3)) { if (data.find("FEEDBACK") != std::string::npos) { FeedbackPacket feedback = FeedbackPacket::parse(data); handle_feedback(feedback); } } client_sock.close(); } std::this_thread::sleep_for(std::chrono::milliseconds(50)); } }
void FeedbackListener::handle_feedback(const FeedbackPacket& feedback) {
    Logger::log(Logger::INFO, config_.device_name, "Received feedback for bid: " + feedback.bid_id);
    PendingBid pending; bool found = false;
    { std::lock_guard<std::mutex> lock(pending_bids_mutex_); auto it = pending_bids_.find(feedback.bid_id); if (it != pending_bids_.end()) { pending = it->second; found = true; pending_bids_.erase(it); } }
    if (!found) { Logger::log(Logger::WARNING, config_.device_name, "BidID not found in pending bids: " + feedback.bid_id); return; }
    if (solver_.train(pending.cpu_norm, pending.ram_norm, pending.prompt_norm, feedback.ttft, feedback.speed)) Logger::log(Logger::INFO, config_.device_name, "✓ Multi-LinUCB model updated");
    else Logger::log(Logger::ERROR, config_.device_name, "✗ Multi-LinUCB training failed");
}

// ============================================================================
// Orchestrator Implementation
// ============================================================================

Orchestrator::Orchestrator(const DeviceConfig& config,
                           MetricsCollector& metrics,
                           thompsonUCBSolver& solver)
    : config_(config), metrics_(metrics), solver_(solver) {}

std::string Orchestrator::get_ip_from_peer_name(const std::string& name) {
    for (const auto& peer : config_.peers) {
        if (peer.name == name) {
            return peer.ip;
        }
    }
    // Fallback for self-referential bids
    if (name == config_.device_name) return "127.0.0.1";
    return "";
}

bool Orchestrator::execute_remote_validation(const BidResponse& bid, const std::string& prompt, float& latency) {
    std::string target_ip = get_ip_from_peer_name(bid.device_name);
    if (target_ip.empty()) return false;

    // Find the peer's exec port
    int exec_port = 5004; // default
    for (const auto& peer : config_.peers) {
        if (peer.name == bid.device_name) {
            exec_port = peer.exec_port;
            break;
        }
    }

    auto start_time = std::chrono::steady_clock::now();
    
    Socket sock;
    if (!sock.create()) return false;

    // Connect to exec port
    if (!sock.connect(target_ip, exec_port, 5)) {
        Logger::log(Logger::ERROR, config_.device_name, "Validation failed: Connection timeout to " + bid.device_name + " at " + target_ip + ":" + std::to_string(exec_port));
        return false;
    }

    std::ostringstream msg;
    msg << "PROMPT_EXEC|from:" << config_.device_name << "|mode:CPU|prompt:" << prompt;
    
    if (!sock.send(msg.str())) return false;

    // WAIT for the completion signal from the remote node
    std::string response;
    // High timeout (300s) to allow for full LLM generation
    if (sock.receive(response, 300)) {
        if (response.find("EXEC_COMPLETE") != std::string::npos) {
            auto end_time = std::chrono::steady_clock::now();
            latency = std::chrono::duration<float>(end_time - start_time).count();
            return true;
        }
    }

    Logger::log(Logger::ERROR, config_.device_name, "Validation timed out or failed for " + bid.device_name);
    return false;
}

bool Orchestrator::run(const std::string& prompt, int prompt_length) {
    bids_.clear();

    if (prompt_length == 0) {
        std::istringstream iss(prompt);
        int word_count = 0;
        std::string word;
        while (iss >> word) word_count++;
        prompt_length = word_count * 5;
    }
    
    Logger::log(Logger::INFO, config_.device_name, 
               "Orchestrator starting - prompt length: " + std::to_string(prompt_length));
    
    // 1. Check for Free NPU (Short Circuit) - Executes and Returns if True
    if (try_self_npu_execution(prompt)) {
        return true;
    }
    
    // ==============================================================================
    // LOGIC: Calculate Self-Score and add to bids (Matches orchestrator.sh)
    // ==============================================================================
    SystemMetrics self_metrics = metrics_.collect();
    float cpu_norm = self_metrics.cpu_load / 100.0f;
    float ram_norm = self_metrics.ram_percent / 100.0f;
    float prompt_norm = prompt_length / 1000.0f;
    int self_pred_tokens = 0;
    
    float self_score = solver_.score(cpu_norm, ram_norm, prompt_norm, prompt, self_pred_tokens);
    
    std::ostringstream self_metrics_log;
    self_metrics_log << "[ORCH] Self score calculated: " << std::fixed << std::setprecision(2) 
                     << self_score << " | CPU: " << self_metrics.cpu_load << "% | RAM: " 
                     << self_metrics.ram_percent << "% | Predicted tokens: " << self_pred_tokens;
    Logger::log(Logger::INFO, config_.device_name, self_metrics_log.str());

    BidResponse self_bid;
    self_bid.device_name = config_.device_name;
    self_bid.bid_id = "self";
    self_bid.score = self_score;
    self_bid.has_npu = self_metrics.has_npu;
    self_bid.free_npu = false; // We already checked for free NPU above
    self_bid.pred_tokens = self_pred_tokens;
    
    bids_.push_back(self_bid);

    // 2. Broadcast to peers
    BidRequest request;
    request.from_device = config_.device_name;
    request.prompt_length = prompt_length;
    request.prompt = prompt;
    
    broadcast_bid_requests(request);
    
    // 3. Collect responses
    int expected = config_.peers.size();
    
    if (expected > 0) {
        collect_bid_responses(2, expected);  // Reduced timeout from 10 to 2 seconds
    } else {
        Logger::log(Logger::INFO, config_.device_name, "No peers configured, relying on self-bid");
    }
    
    // 4. Select Winner
    BidResponse winner = select_best_device();
    
    if (winner.device_name.empty()) {
        Logger::log(Logger::ERROR, config_.device_name, "No suitable device found");
        return false;
    }
    
    // Add small delay to allow device to cool after scoring
    Logger::log(Logger::INFO, config_.device_name, "Allowing device to cool before execution (2s)...");
    std::this_thread::sleep_for(std::chrono::seconds(2));

    Logger::log(Logger::INFO, config_.device_name, "=== STARTING MULTI-NODE VALIDATION ===");

    for (const auto& bid : bids_) {
        float current_latency = 0;
        std::string result_text;
        bool exec_success = false;

        if (bid.device_name == config_.device_name) {
            // Measure local CPU execution time
            exec_success = execute_on_cpu(prompt, current_latency, result_text);
        } else {
            // Measure remote CPU execution time (waits for EXEC_COMPLETE)
            exec_success = execute_remote_validation(bid, prompt, current_latency);
        }

        if (exec_success) {
            std::cout << "\n[VALIDATION_RESULT] Node: " << bid.device_name 
                    << "\n  Predicted Score (sampled): " << std::fixed << std::setprecision(3) << bid.score << "s"
                    << "\n  Actual Full Latency:     " << current_latency << "s"
                    << "\n  Error Margin:            " << std::abs(current_latency - bid.score) << "s\n";
        }
    }
    
    // 5. Execution Logic
    if (winner.has_npu && winner.free_npu) {
        // NPU Path
        if (winner.device_name == config_.device_name) {
             // Should have been handled by try_self_npu_execution, but strictly safety fallthrough
             return true; 
        }
        return execute_on_npu_device(winner, prompt);
    } else {
        // CPU Path
        float latency = 0;
        std::string result_text; // To hold the actual text response
        
        if (execute_on_cpu(prompt, latency, result_text)) {
            // ==============================================================================
            // FIX: Print Output to Stdout to match Bash output format
            // ==============================================================================
            std::cout << "\n\033[1m\033[36m╔════════════════════════════════════════════════════════════════╗\033[0m\n";
            std::cout << "\033[1m\033[36m║              ✓ LLM EXECUTION COMPLETED SUCCESSFULLY             ║\033[0m\n";
            std::cout << "\033[1m\033[36m╚════════════════════════════════════════════════════════════════╝\033[0m\n\n";
            std::cout << "\033[1m[TIME]\033[0m Execution Time: " << latency << "s\n\n";
            std::cout << "\033[1m[RESPONSE]\033[0m Generated Response:\n";
            std::cout << "\033[33m" << std::string(66, '-') << "\033[0m\n";
            std::cout << result_text << "\n";
            std::cout << "\033[33m" << std::string(66, '-') << "\033[0m\n\n";
            std::cout.flush();

            if (winner.device_name == config_.device_name) {
                // Winner was self - Train local model
                Logger::log(Logger::INFO, config_.device_name, "Winner was self - Training local model");
                
                float actual_ttft = latency * 0.3f;
                float actual_speed = 100.0f / (latency * 0.7f); 
                
                bool train_success = solver_.train(cpu_norm, ram_norm, prompt_norm, actual_ttft, actual_speed);
                if (train_success) {
                    Logger::log(Logger::INFO, config_.device_name, "✓ Local Multi-LinUCB updated");
                }
            } else {
                // Winner was Remote - Send Feedback
                Logger::log(Logger::INFO, config_.device_name, 
                            "Winner was " + winner.device_name + " - Sending feedback based on local execution");
                send_feedback(winner, latency);
            }
            return true;
        }
        return false;
    }
}

// Modified to actually Execute if Self NPU is available (matching bash logic)
bool Orchestrator::try_self_npu_execution(const std::string& prompt) {
    SystemMetrics metrics = metrics_.collect();
    
    if (metrics.has_npu && metrics.free_npu) {
        Logger::log(Logger::INFO, config_.device_name, 
                   "[ORCH] ✓ Self has free NPU - executing locally");
        
        // Match Bash output format for NPU
        std::cout << "\n✓ Winner: " << config_.device_name << " (NPU - Local)\n\n";
        
        // Execution logic (Genie T2T)
        metrics_.set_npu_free(false);
        
        std::string formatted = "<|begin_of_text|><|start_header_id|>user<|end_header_id|>\n\n" +
                               prompt + "<|eot_id|><|start_header_id|>assistant<|end_header_id|>";
        
        std::ostringstream cmd;
        // FIX: Using absolute path to prevent dynamic linking errors
        cmd << "cd /data/local/tmp/genie-bundle && "
            << "export LD_LIBRARY_PATH=/data/local/tmp/genie-bundle && "
            << "export ADSP_LIBRARY_PATH=/data/local/tmp/genie-bundle/hexagon-v75/unsigned && "
            << "./genie-t2t-run -c genie_config.json -p \"" << formatted << "\" 2>&1";

        auto start = std::chrono::steady_clock::now();
        
        Logger::log(Logger::INFO, config_.device_name, "[NPU EXEC] Starting NPU execution...");
        
        std::cout << "\n\033[1m[RAW LIVE MODEL OUTPUT - Unfiltered]\033[0m\n";
        std::cout << std::string(66, '-') << "\n";
        std::cout << "\033[35m"; // Magenta color for NPU
        
        FILE* pipe = popen(cmd.str().c_str(), "r");
        std::string result = "";
        if (pipe) {
            char buffer[256];
            bool logged_generation = false;
            while (fgets(buffer, sizeof(buffer), pipe)) {
                // Print RAW output immediately - no processing
                std::cout << buffer << std::flush;
                
                result += buffer;
                
                // Log only key milestones to monitor, not every line
                if (!logged_generation && result.find("Generating") != std::string::npos) {
                    Logger::log(Logger::INFO, config_.device_name, "[NPU EXEC] Model loaded, generation started");
                    logged_generation = true;
                }
            }
            pclose(pipe);
        }
        
        std::cout << "\033[0m"; // Reset color
        std::cout << std::string(66, '-') << "\n";
        
        auto end = std::chrono::steady_clock::now();
        float latency = std::chrono::duration<float>(end - start).count();

        metrics_.set_npu_free(true);

        std::cout << "=========================================\n";
        std::cout << "✓ NPU execution completed (latency: " << latency << "s)\n";
        std::cout << "=========================================\n\n";
        
        Logger::log(Logger::INFO, config_.device_name, 
                   "[NPU EXEC] ✓ Execution completed in " + std::to_string(latency) + "s");
        
        return true;
    }
    
    return false;
}

void Orchestrator::broadcast_bid_requests(const BidRequest& request) {
    Logger::log(Logger::INFO, config_.device_name, "Broadcasting bid requests to " + std::to_string(config_.peers.size()) + " peer(s)");
    std::vector<std::thread> threads;
    for (const auto& peer : config_.peers) {
        threads.emplace_back([this, &request, &peer]() {
            for (int attempt = 0; attempt < 3; ++attempt) {
                Socket sock;
                if (sock.create() && sock.connect(peer.ip, peer.bid_port, 1)) {
                    if (sock.send(request.serialize())) {
                        Logger::log(Logger::INFO, config_.device_name, "✓ Bid request sent to " + peer.name + " (" + peer.ip + ":" + std::to_string(peer.bid_port) + ")");
                        break;
                    }
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
        });
    }
    for (auto& thread : threads) { thread.join(); }
}

bool Orchestrator::collect_bid_responses(int timeout_sec, int expected_count) {
    Socket listener;
    if (!listener.create() || !listener.bind(config_.response_listen_port) || !listener.listen(10)) {
        Logger::log(Logger::ERROR, config_.device_name, "Failed to bind listener on port " + std::to_string(config_.response_listen_port));
        return false;
    }
    
    Logger::log(Logger::INFO, config_.device_name, "[ORCH] Listening for bid responses on port " + std::to_string(config_.response_listen_port) + " (expecting " + std::to_string(expected_count) + " peer bid(s))");
    
    // Set socket timeout to 1 second so accept() doesn't block forever
    listener.set_timeout(1);
    
    auto start = std::chrono::steady_clock::now();
    auto end = start + std::chrono::seconds(timeout_sec);
    
    // Track number of peer bids received (excluding self bid which is already in bids_ count)
    int peer_bids_received = 0;
    auto early_exit = start + std::chrono::milliseconds(500);  // Wait at least 500ms for first response
    
    while (std::chrono::steady_clock::now() < end && peer_bids_received < expected_count) { 
        Socket client;
        if (listener.accept(client)) {
            std::string data;
            if (client.receive(data, 2)) {
                if (data.find("BID_RESPONSE") != std::string::npos) {
                    BidResponse bid = BidResponse::parse(data);
                    bids_.push_back(bid);
                    peer_bids_received++;
                    
                    std::ostringstream bid_log;
                    bid_log << "[ORCH] Received bid from " << bid.device_name << " | Score: " 
                            << std::fixed << std::setprecision(2) << bid.score 
                            << " | Tokens: " << bid.pred_tokens 
                            << " | NPU: " << (bid.has_npu ? (bid.free_npu ? "Free" : "Busy") : "No");
                    Logger::log(Logger::INFO, config_.device_name, bid_log.str());
                }
            }
        }
        
        // Early exit: if we've received all expected peer bids and waited 500ms since start, proceed
        if (std::chrono::steady_clock::now() > early_exit && peer_bids_received >= expected_count) {
            Logger::log(Logger::INFO, config_.device_name, "[ORCH] Early exit: received all " + std::to_string(peer_bids_received) + " peer bid(s)");
            break;
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    
    if (peer_bids_received == 0 && expected_count > 0) {
        Logger::log(Logger::WARNING, config_.device_name, "[ORCH] No peer bids received after " + std::to_string(timeout_sec) + "s, continuing with self bid only");
    }
    
    return true;
}

BidResponse Orchestrator::select_best_device() {
    BidResponse best;
    float best_score = FLT_MAX;  // Lower score is better
    
    std::cout << "\n\033[1m\033[35m[BIDS]\033[0m BID ANALYSIS (Thompson Sampling):\n";
    std::cout << "\033[35m" << std::string(66, '-') << "\033[0m\n";
    
    for (const auto& bid : bids_) {
        std::cout << "\033[1m  Device:\033[0m " << bid.device_name 
                  << " | \033[1mLatency Score:\033[0m " << std::fixed << std::setprecision(3) << bid.score 
                  << " | \033[1mTokens:\033[0m " << bid.pred_tokens
                  << " | \033[1mNPU:\033[0m " << (bid.has_npu ? "Yes" : "No")
                  << (bid.has_npu && bid.free_npu ? " (Free)" : "");
        
        if (bid.device_name == config_.device_name) {
            std::cout << " \033[32m[SELF]\033[0m";
        }
        std::cout << "\n";
        
        // Priority 1: Free NPU devices (instant win)
        if (bid.has_npu && bid.free_npu) {
            Logger::log(Logger::INFO, config_.device_name, "✓ NPU device found: " + bid.device_name);
            std::cout << "\033[35m" << std::string(66, '-') << "\033[0m\n";
            return bid;
        }
    }
    
    // Priority 2: Lowest latency score (TTFT + N_tokens/Speed)
    for (const auto& bid : bids_) {
        if (bid.score < best_score) {
            best_score = bid.score;
            best = bid;
        }
    }
    
    std::cout << "\033[35m" << std::string(66, '-') << "\033[0m\n";
    if (!best.device_name.empty()) {
        std::cout << "\033[1m\033[32m[WINNER]\033[0m " << best.device_name 
                  << " (latency score: " << std::fixed << std::setprecision(3) << best.score << "s)\n\n";
        Logger::log(Logger::INFO, config_.device_name, "✓ Winner: " + best.device_name + " (score: " + std::to_string(best.score) + ")");
    }
    
    return best;
}

bool Orchestrator::execute_on_npu_device(const BidResponse& winner, const std::string& prompt) {
    std::string target_ip;
    int exec_port = 5004; // default
    for (const auto& peer : config_.peers) {
        if (peer.name == winner.device_name) {
            target_ip = peer.ip;
            exec_port = peer.exec_port;
            break;
        }
    }
    if (target_ip.empty()) return false;
    
    std::ostringstream msg;
    msg << "PROMPT_EXEC|from:" << config_.device_name << "|mode:NPU|prompt:" << prompt;
    
    Socket sock;
    if (sock.create() && sock.connect(target_ip, exec_port, 2)) {
        bool sent = sock.send(msg.str());
        if (sent) {
             std::cout << "\n✓ Winner: " << winner.device_name << " (NPU)\n";
             std::cout << "✓ Prompt sent to NPU device at " << target_ip << ":" << exec_port << "\n\n";
        }
        return sent;
    }
    return false;
}

bool Orchestrator::execute_on_cpu(const std::string& prompt, float& latency, std::string& output_text) {
    auto start = std::chrono::steady_clock::now();
    Logger::log(Logger::INFO, config_.device_name, "[CPU EXEC] Starting CPU execution...");
    
    // Create a pipe for child output
    int pipefd[2];
    if (pipe(pipefd) != 0) return false;

    pid_t pid = fork();
    if (pid == 0) {
        // Child Process: Redirect output to pipe
        dup2(pipefd[1], STDOUT_FILENO);
        dup2(pipefd[1], STDERR_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);

        chdir("/data/local/tmp/cppllama-bundle/llama.cpp");
        setenv("LD_LIBRARY_PATH", "/data/local/tmp/cppllama-bundle/llama.cpp/build/bin", 1);

        char* argv[] = {
            (char*)"./build/bin/llama-cli",
            (char*)"-m", (char*)"models/llama-3.2-3b-instruct-q4_k_m.gguf",
            (char*)"-p", const_cast<char*>(prompt.c_str()),
            (char*)"--temp", (char*)"0",
            NULL
        };
        execvp(argv[0], argv);
        _exit(1);
    }

    // Parent Process
    close(pipefd[1]);
    
    // Set non-blocking read to allow periodic checks
    int flags = fcntl(pipefd[0], F_GETFL, 0);
    fcntl(pipefd[0], F_SETFL, flags | O_NONBLOCK);

    std::cout << "\n\033[1;36m⚙ Execution started on " << config_.device_name << "\033[0m\n";
    std::cout << "\033[36mLoading model";
    std::cout << std::flush;    

    std::vector<std::string> all_lines;
    char buffer[1024];
    bool in_generation = false;
    bool model_loaded = false;
    bool should_stop = false;
    int dot_count = 0;
    std::string line_accumulator;

    while (!should_stop) {
        ssize_t bytes_read = read(pipefd[0], buffer, sizeof(buffer) - 1);
        
        if (bytes_read > 0) {
            buffer[bytes_read] = '\0';
            line_accumulator += buffer;

            // Process full lines from the accumulator
            size_t pos;
            while ((pos = line_accumulator.find('\n')) != std::string::npos) {
                std::string line = line_accumulator.substr(0, pos);
                line_accumulator.erase(0, pos + 1);
                
                if (!line.empty() && line.back() == '\r') line.pop_back();

                // Model Loading Logic
                if (!model_loaded && line.find("sampler params:") != std::string::npos) {
                    model_loaded = true;
                    in_generation = true;
                    std::cout << "\r\033[K\033[1;32m✓ Model loaded, generation started\033[0m\n\n";
                    std::cout << "\033[1m[LIVE MODEL OUTPUT]\033[0m\n" << std::string(66, '-') << "\n\033[36m";
                    std::cout << std::flush;
                }

                if (!model_loaded) {
                    if (++dot_count % 20 == 0) std::cout << "." << std::flush;
                } else if (in_generation) {
                    std::cout << line << "\n" << std::flush;
                }
                all_lines.push_back(line);
            }

            // CHECK FOR INJECTION POINT: Interactive prompt ">"
            std::string current_view = line_accumulator;
            current_view.erase(current_view.find_last_not_of(" \t\r\n") + 1);
            if (current_view == ">") {
                should_stop = true;
            }
        } else if (bytes_read == 0) {
            break; // Pipe closed
        }

        // Check if process exited unexpectedly
        int status;
        if (waitpid(pid, &status, WNOHANG) != 0) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    // INJECT CTRL+C (SIGINT) to terminate the interactive session
    Logger::log(Logger::INFO, config_.device_name, "[CPU EXEC] Prompt detected. Injecting SIGINT (Ctrl+C)...");
    kill(pid, SIGINT);
    
    // Cleanup
    waitpid(pid, NULL, 0);
    close(pipefd[0]);
    
    std::cout << "\033[0m" << std::string(66, '-') << "\n";
    
    // --- Existing logic for building output_text follows ---
    std::vector<std::string> generated_output;
    in_generation = false;
    for (const auto& line : all_lines) {
        if (line.find("generate:") == 0) { in_generation = true; continue; }
        if (line.find("llama_perf_sampler") != std::string::npos) { in_generation = false; break; }
        if (in_generation) {
            if (line.find("llama_perf") == 0 || line.find("sampler") == 0 || line.find("common_") == 0 ||
                line.find("load:") == 0 || line.find("init:") == 0 || line.find("print_info") == 0 ||
                line.find("llama_context") == 0 || line.find("llama_model_loader") == 0) continue;
            generated_output.push_back(line);
        }
    }

    if (!generated_output.empty()) {
        output_text.clear();
        for (const auto& l : generated_output) {
            if (!output_text.empty()) output_text += "\n";
            output_text += l;
        }
    } else {
        output_text = "[No response generated]";
    }

    latency = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
    Logger::log(Logger::INFO, config_.device_name, "✓ Execution completed in " + std::to_string(latency) + "s");
    
    return true;
}

bool Orchestrator::send_feedback(const BidResponse& winner, float latency) {
    std::string target_ip;
    int feedback_port = 5003; // default
    for (const auto& peer : config_.peers) {
        if (peer.name == winner.device_name) {
            target_ip = peer.ip;
            feedback_port = peer.feedback_port;
            break;
        }
    }
    if (target_ip.empty()) return false;
    
    FeedbackPacket feedback;
    feedback.bid_id = winner.bid_id;
    feedback.latency = latency;
    feedback.ttft = latency * 0.3f;
    feedback.speed = 100.0f / (latency * 0.7f);
    
    Socket sock;
    if (sock.create() && sock.connect(target_ip, feedback_port, 2)) {
        bool sent = sock.send(feedback.serialize());
        if (sent) {
            std::cout << "✓ Feedback sent successfully to " << target_ip << ":" << feedback_port << "\n";
        }
        return sent;
    }
    return false;
}
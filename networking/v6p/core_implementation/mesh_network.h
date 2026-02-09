#ifndef MESH_NETWORK_H
#define MESH_NETWORK_H

#include <string>
#include <vector>
#include <map>
#include <thread>
#include <mutex>
#include <atomic>
#include <iostream>

// ============================================================================
// Data Structures
// ============================================================================

struct PeerInfo {
    std::string name;
    std::string ip;
    int bid_port;           // Port for bid requests (default 5001)
    int response_port;      // Port for bid responses (default 5002)
    int feedback_port;      // Port for feedback (default 5003)
    int exec_port;          // Port for execution (default 5004)
};

class DeviceConfig {
public:
    std::string device_name;
    bool has_npu;
    std::vector<PeerInfo> peers;
    
    // Listening ports for this device
    int bid_listen_port;        // Port to listen for bid requests (default 5001)
    int response_listen_port;   // Port to listen for bid responses (default 5002)
    int feedback_listen_port;   // Port to listen for feedback (default 5003)
    int exec_listen_port;       // Port to listen for execution requests (default 5004)
    
    bool load_from_file(const std::string& filepath);
};

struct SystemMetrics {
    bool has_npu;
    bool free_npu;
    float cpu_load;
    float ram_percent;
};

struct BidRequest {
    std::string from_device;
    int prompt_length;
    std::string prompt;
    
    std::string serialize() const;
    static BidRequest parse(const std::string& data);
};

struct BidResponse {
    std::string device_name;
    std::string bid_id;
    float score;
    bool has_npu;
    bool free_npu;
    int pred_tokens;
    
    std::string serialize() const;
    static BidResponse parse(const std::string& data);
};

struct FeedbackPacket {
    std::string bid_id;
    float latency;
    float ttft;
    float speed;
    
    std::string serialize() const;
    static FeedbackPacket parse(const std::string& data);
};

struct PendingBid {
    std::string bid_id;
    float cpu_norm;
    float ram_norm;
    float prompt_norm;
    std::chrono::system_clock::time_point timestamp;
};

// ============================================================================
// Core Components
// ============================================================================

class thompsonUCBSolver {
public:
    thompsonUCBSolver(const std::string& bin_path);
    float score(float cpu_norm, float ram_norm, float prompt_norm, const std::string& prompt, int& pred_tokens);
    bool train(float cpu_norm, float ram_norm, float prompt_norm, float actual_ttft, float actual_speed);
    
private:
    std::string bin_path_;
    std::string execute_command(const std::string& cmd);
};

class MetricsCollector {
public:
    MetricsCollector(const std::string& config_file, const std::string& npu_flag_file);
    SystemMetrics collect();
    void set_npu_free(bool free);
    bool get_npu_free() const;
    
private:
    std::string config_file_;
    std::string npu_flag_file_;
    std::atomic<bool> npu_free_;
    std::mutex mutex_;
    
    float get_cpu_load();
    float get_ram_percent();
};

class Logger {
public:
    enum Level { DEBUG, INFO, WARNING, ERROR };
    static void log(Level level, const std::string& device_name, const std::string& message);
    static void set_log_file(const std::string& filepath);
    
private:
    static std::mutex log_mutex_;
    static std::string log_file_;
};

// ============================================================================
// Networking
// ============================================================================

class Socket {
public:
    Socket();
    ~Socket();
    bool create();
    bool bind(int port);
    bool listen(int backlog = 5);
    bool accept(Socket& client_sock);
    bool connect(const std::string& ip, int port, int timeout_sec = 3);
    bool send(const std::string& data);
    bool receive(std::string& data, int timeout_sec = 3);
    bool set_timeout(int timeout_sec);
    void close();
    bool is_valid() const { return sockfd_ >= 0; }
    
private:
    int sockfd_;
    bool set_reuse_addr(bool reuse);
};

// ============================================================================
// Network Nodes
// ============================================================================

class BidListener {
public:
    BidListener(const DeviceConfig& config, MetricsCollector& metrics, thompsonUCBSolver& solver);
    ~BidListener();
    void start();
    void stop();
    
private:
    DeviceConfig config_;
    MetricsCollector& metrics_;
    thompsonUCBSolver& solver_;
    bool running_;
    std::thread listener_thread_;
    std::thread exec_listener_thread_;
    
    std::map<std::string, PendingBid> pending_bids_;
    std::mutex pending_bids_mutex_;
    
    void listener_loop();
    void exec_listener_loop();
    void handle_bid_request(const BidRequest& request);
    void handle_exec_request(const std::string& request, Socket& client_sock);
    bool send_bid_response(const std::string& orchestrator_ip, int port, const BidResponse& response);
    
    void execute_npu_prompt(const std::string& prompt);
    void execute_cpu_prompt(const std::string& prompt);
};

class FeedbackListener {
public:
    FeedbackListener(const DeviceConfig& config, thompsonUCBSolver& solver);
    ~FeedbackListener();
    void start();
    void stop();
    void add_pending_bid(const PendingBid& bid);
    
private:
    DeviceConfig config_;
    thompsonUCBSolver& solver_;
    bool running_;
    std::thread listener_thread_;
    
    std::map<std::string, PendingBid> pending_bids_;
    std::mutex pending_bids_mutex_;
    
    void listener_loop();
    void handle_feedback(const FeedbackPacket& feedback);
};

class Orchestrator {
public:
    Orchestrator(const DeviceConfig& config, MetricsCollector& metrics, thompsonUCBSolver& solver);
    bool run(const std::string& prompt, int prompt_length);

private:
    DeviceConfig config_;
    MetricsCollector& metrics_;
    thompsonUCBSolver& solver_;
    std::vector<BidResponse> bids_;
    std::string get_ip_from_peer_name(const std::string& name);
    static int next_device_index;

    bool execute_remote_validation(const BidResponse& bid, const std::string& prompt, float& latency);

    // Matches CPP implementation signature
    bool try_self_npu_execution(const std::string& prompt);
    
    void broadcast_bid_requests(const BidRequest& request);
    bool collect_bid_responses(int timeout_sec, int expected_count);
    BidResponse select_best_device();
    bool execute_on_npu_device(const BidResponse& winner, const std::string& prompt);
    
    // Matches CPP implementation signature
    bool execute_on_cpu(const std::string& prompt, float& latency, std::string& output_text);
    
    bool send_feedback(const BidResponse& winner, float latency);
};

#endif // MESH_NETWORK_H
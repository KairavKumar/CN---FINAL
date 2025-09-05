#ifndef COMMON_H
#define COMMON_H

#include <iostream>
#include <string>
#include <cstring>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <vector>
#include <map>
#include <atomic>

// Define a maximum length for messages
constexpr int MSG_LEN = 256;

// Define message types
constexpr int TYPE_1_REQUEST = 1;  // Client -> Server: Request for streaming
constexpr int TYPE_2_RESPONSE = 2; // Server -> Client: Response with stream info

// Define constants for mock video streaming
constexpr int VIDEO_CHUNK_SIZE = 1400; // Size of each mock video packet (bytes)
constexpr int STREAM_DURATION_S = 10;   // Duration of the stream in seconds

// Video resolution configurations
struct ResolutionConfig {
    std::string name;
    int bitrate_kbps;      // Target bitrate in kbps
    int packet_rate_ms;    // Interval between packets in milliseconds
};

const std::map<std::string, ResolutionConfig> RESOLUTIONS = {
    {"480p", {"480p", 1000, 25}},   // 1 Mbps, 40 packets/sec
    {"720p", {"720p", 2500, 15}},   // 2.5 Mbps, ~67 packets/sec
    {"1080p", {"1080p", 5000, 10}}  // 5 Mbps, 100 packets/sec
};

// The packet structure for all communication
struct Packet {
    int message_type;
    int message_length;
    char message[MSG_LEN];
    int stream_port;
    double timestamp; // For latency measurement
};

// Structure for mock video data packets
struct VideoPacket {
    int sequence_number;
    double timestamp;
    int resolution_bitrate; // To track which resolution this packet belongs to
    char data[VIDEO_CHUNK_SIZE];
};

// Performance metrics structure
struct PerformanceMetrics {
    double throughput_mbps;
    double latency_ms;
    double packet_loss_rate;
    double cpu_usage_percent;
    double memory_usage_mb;
    int total_packets_sent;
    int total_packets_received;
    long total_bytes_received;
    double stream_duration_s;
    std::string resolution;
    std::string protocol;
    
    PerformanceMetrics() : throughput_mbps(0), latency_ms(0), packet_loss_rate(0),
                          cpu_usage_percent(0), memory_usage_mb(0), total_packets_sent(0),
                          total_packets_received(0), total_bytes_received(0),
                          stream_duration_s(0) {}
};

// Helper function for error handling
inline void error(const std::string& msg) {
    perror(msg.c_str());
    exit(EXIT_FAILURE);
}

// Get current timestamp in milliseconds
inline double get_current_time_ms() {
    auto now = std::chrono::high_resolution_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::microseconds>(duration).count() / 1000.0;
}

// --- Corrected CPU and Memory monitoring functions ---
class SystemMonitor {
private:
    static std::mutex monitor_mutex;
    // Use 'inline static' to ensure only one instance of these variables exists across all files
    static inline std::atomic<unsigned long> prev_idle{0};
    static inline std::atomic<unsigned long> prev_total{0};
    
public:
    static double getCPUUsage();
    static double getMemoryUsage();
    static void logMetrics(const PerformanceMetrics& metrics, const std::string& filename);
};

std::mutex SystemMonitor::monitor_mutex;

// Get CPU usage percentage
double SystemMonitor::getCPUUsage() {
    std::lock_guard<std::mutex> lock(monitor_mutex);
    
    std::ifstream file("/proc/stat");
    if (!file.is_open()) return 0.0;
    
    std::string line;
    getline(file, line);
    
    unsigned long user, nice, system, idle, iowait, irq, softirq, steal;
    sscanf(line.c_str(), "cpu %lu %lu %lu %lu %lu %lu %lu %lu",
           &user, &nice, &system, &idle, &iowait, &irq, &softirq, &steal);
    
    unsigned long current_total = user + nice + system + idle + iowait + irq + softirq + steal;
    unsigned long current_idle = idle;

    unsigned long prev_total_val = prev_total.load();
    unsigned long prev_idle_val = prev_idle.load();

    unsigned long totald = current_total - prev_total_val;
    unsigned long idled = current_idle - prev_idle_val;
    
    double cpu_percentage = 0.0;
    if (totald > 0) {
        cpu_percentage = (double)(totald - idled) / totald * 100.0;
    }
    
    prev_total.store(current_total);
    prev_idle.store(current_idle);
    
    return cpu_percentage;
}

// Get memory usage in MB
double SystemMonitor::getMemoryUsage() {
    std::lock_guard<std::mutex> lock(monitor_mutex);
    
    std::ifstream file("/proc/self/status");
    if (!file.is_open()) return 0.0;
    
    std::string line;
    while (getline(file, line)) {
        if (line.rfind("VmRSS:", 0) == 0) {
            try {
                std::string mem_kb_str = line.substr(line.find_first_of("0123456789"));
                return std::stod(mem_kb_str) / 1024.0;
            } catch (...) {
                return 0.0;
            }
        }
    }
    return 0.0;
}

// Log performance metrics to CSV file
void SystemMonitor::logMetrics(const PerformanceMetrics& metrics, const std::string& filename) {
    std::lock_guard<std::mutex> lock(monitor_mutex);
    
    std::ifstream file_check(filename);
    bool file_exists = file_check.good();
    file_check.close();

    std::ofstream file(filename, std::ios::app);
    if (!file.is_open()) {
        std::cerr << "Error: Could not open metrics file " << filename << std::endl;
        return;
    }

    if (!file_exists) {
        // Use a clean header with no leading spaces
        file << "Timestamp,Protocol,Resolution,Throughput_Mbps,Latency_ms,Packet_Loss_%,"
             << "CPU_Usage_%,Memory_Usage_MB,Total_Packets_Sent,Total_Packets_Received,"
             << "Total_Bytes_Received,Stream_Duration_s\n";
    }
    
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    
    file << std::fixed << std::setprecision(2)
         << time_t_now << ","
         << metrics.protocol << ","
         << metrics.resolution << ","
         << metrics.throughput_mbps << ","
         << metrics.latency_ms << ","
         << metrics.packet_loss_rate << ","
         << metrics.cpu_usage_percent << ","
         << metrics.memory_usage_mb << ","
         << metrics.total_packets_sent << ","
         << metrics.total_packets_received << ","
         << metrics.total_bytes_received << ","
         << metrics.stream_duration_s << "\n";
}

#endif // COMMON_H


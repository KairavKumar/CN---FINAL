#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <chrono>
#include <iomanip>
#include <thread>
#include <signal.h>
#include <atomic>
#include "common.h"

std::atomic<bool> monitoring_active(true);

// Performance monitoring thread - Collects samples
void monitor_performance(std::vector<double>* cpu_samples, std::vector<double>* memory_samples)
{
    while (monitoring_active)
    {
        // Add current readings to the sample vectors
        cpu_samples->push_back(SystemMonitor::getCPUUsage());
        memory_samples->push_back(SystemMonitor::getMemoryUsage());

        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}


// Enhanced client with comprehensive performance measurement
int main(int argc, char *argv[])
{
    if (argc < 5)
    {
        std::cerr << "Usage: " << argv[0] << " <Server_IP> <Server_Port> <Mode: TCP/UDP> <Resolution: 480p/720p/1080p>" << std::endl;
        std::cerr << "Example: " << argv[0] << " 127.0.0.1 8080 TCP 720p" << std::endl;
        return 1;
    }

    std::string server_ip = argv[1];
    int port = std::stoi(argv[2]);
    std::string mode = argv[3];
    std::string resolution = argv[4];

    // Validate inputs
    if (mode != "TCP" && mode != "UDP")
    {
        std::cerr << "ERROR: Mode must be either TCP or UDP" << std::endl;
        return 1;
    }

    if (RESOLUTIONS.find(resolution) == RESOLUTIONS.end())
    {
        std::cerr << "ERROR: Resolution must be 480p, 720p, or 1080p" << std::endl;
        return 1;
    }

    std::cout << "Enhanced Video Streaming Client" << std::endl;
    std::cout << "Connecting to: " << server_ip << ":" << port << std::endl;
    std::cout << "Mode: " << mode << ", Resolution: " << resolution << std::endl;
    std::cout << "Expected bitrate: " << RESOLUTIONS.at(resolution).bitrate_kbps << " kbps" << std::endl;
    std::cout << "----------------------------------------" << std::endl;

    PerformanceMetrics metrics;
    metrics.protocol = mode;
    metrics.resolution = resolution;

    // Start performance monitoring
    std::vector<double> cpu_samples;
    std::vector<double> memory_samples;
    std::thread monitor_thread(monitor_performance, &cpu_samples, &memory_samples);

    // --- Phase 1: Connection and Negotiation (TCP) ---
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        error("ERROR opening initial socket");

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    if (inet_pton(AF_INET, server_ip.c_str(), &server_addr.sin_addr) <= 0)
        error("Invalid server IP address");

    auto connection_start = std::chrono::steady_clock::now();

    if (connect(sock, (sockaddr *)&server_addr, sizeof(server_addr)) < 0)
        error("ERROR connecting to server");

    Packet request, response;
    request.message_type = TYPE_1_REQUEST;
    request.timestamp = get_current_time_ms();
    snprintf(request.message, MSG_LEN, "%s %s", mode.c_str(), resolution.c_str());
    request.message_length = strlen(request.message);

    if (send(sock, &request, sizeof(Packet), 0) < 0)
        error("ERROR writing to socket");

    std::cout << "Sent request for " << resolution << " stream in " << mode << " mode." << std::endl;

    if (recv(sock, &response, sizeof(Packet), 0) < 0)
        error("ERROR reading from socket");

    // Calculate initial latency (negotiation phase)
    double negotiation_latency = get_current_time_ms() - request.timestamp;

    std::cout << "Server Response: '" << response.message << "' on streaming port "
              << response.stream_port << std::endl;
    std::cout << "Negotiation latency: " << std::fixed << std::setprecision(2)
              << negotiation_latency << " ms" << std::endl;

    int stream_port = response.stream_port;
    close(sock);

    // Brief delay to ensure server is ready
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    // --- Phase 2: Video Streaming ---
    int stream_sock;
    long total_bytes_received = 0;
    int packets_received = 0;
    int last_seq_num = -1;
    int lost_packets = 0;
    int out_of_order_packets = 0;
    double total_jitter = 0.0;
    double last_packet_time = 0.0;

    server_addr.sin_port = htons(stream_port);

    auto streaming_start = std::chrono::steady_clock::now();

    if (mode == "TCP")
    {
        stream_sock = socket(AF_INET, SOCK_STREAM, 0);
        if (stream_sock < 0)
            error("ERROR opening TCP streaming socket");

        // Set TCP socket options for better performance
        int opt = 1;
        setsockopt(stream_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        // Set larger receive buffer
        int recv_buffer = 256 * 1024; // 256KB
        setsockopt(stream_sock, SOL_SOCKET, SO_RCVBUF, &recv_buffer, sizeof(recv_buffer));

        int connect_retries = 5;
        bool connected = false;
        for (int i = 0; i < connect_retries; ++i)
        {
            if (connect(stream_sock, (sockaddr *)&server_addr, sizeof(server_addr)) == 0)
            {
                connected = true;
                break; // Success!
            }
            std::cerr << "Connection attempt " << i + 1 << " failed. Retrying in 100ms..." << std::endl;
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        if (!connected)
        {
            error("ERROR connecting to streaming port after multiple retries");
        }

        std::cout << "Connected to TCP streaming port " << stream_port << std::endl;
    }
    else
    { // UDP
        stream_sock = socket(AF_INET, SOCK_DGRAM, 0);
        if (stream_sock < 0)
            error("ERROR opening UDP streaming socket");

        // Set larger receive buffer for UDP
        int recv_buffer = 512 * 1024; // 512KB for UDP (handles packet bursts better)
        setsockopt(stream_sock, SOL_SOCKET, SO_RCVBUF, &recv_buffer, sizeof(recv_buffer));

        // Set receive timeout
        struct timeval timeout;
        timeout.tv_sec = 15; // 15 seconds timeout
        timeout.tv_usec = 0;
        setsockopt(stream_sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

        // Send initial handshake
        if (sendto(stream_sock, "hello", 5, 0, (sockaddr *)&server_addr, sizeof(server_addr)) < 0)
            error("ERROR sending UDP handshake");

        std::cout << "Initiated UDP streaming on port " << stream_port << std::endl;
    }

    std::cout << "Receiving " << mode << " stream..." << std::endl;
    VideoPacket video_packet;
    bool first_packet = true;
    auto first_packet_time = streaming_start;
    auto last_received_time = streaming_start;

    // Statistics tracking
    std::vector<double> packet_intervals;
    int consecutive_losses = 0;
    int max_consecutive_losses = 0;

    while (true)
    {
        int bytes_read;

        if (mode == "TCP")
        {
            bytes_read = recv(stream_sock, &video_packet, sizeof(VideoPacket), 0);
        }
        else
        {
            socklen_t server_len = sizeof(server_addr);
            bytes_read = recvfrom(stream_sock, &video_packet, sizeof(VideoPacket), 0,
                                  (sockaddr *)&server_addr, &server_len);
        }

        if (bytes_read <= 0)
        {
            if (mode == "UDP" && errno == EAGAIN)
            {
                std::cout << "UDP receive timeout - stream ended or network issue" << std::endl;
            }
            break;
        }

        auto current_time = std::chrono::steady_clock::now();
        double current_packet_time = get_current_time_ms();

        if (first_packet)
        {
            first_packet_time = current_time;
            metrics.latency_ms = std::chrono::duration_cast<std::chrono::microseconds>(
                                     first_packet_time - connection_start)
                                     .count() /
                                 1000.0;
            first_packet = false;
            std::cout << "First packet received - End-to-end latency: "
                      << std::fixed << std::setprecision(2) << metrics.latency_ms << " ms" << std::endl;
        }

        total_bytes_received += bytes_read;
        packets_received++;
        last_received_time = current_time; // **CORRECTION**: Update time of last received packet

        // Calculate packet interval for jitter analysis
        if (last_packet_time > 0)
        {
            double interval = current_packet_time - last_packet_time;
            packet_intervals.push_back(interval);

            if (packet_intervals.size() > 1)
            {
                double avg_interval = 0;
                for (double i : packet_intervals)
                    avg_interval += i;
                avg_interval /= packet_intervals.size();

                total_jitter += std::abs(interval - avg_interval);
            }
        }
        last_packet_time = current_packet_time;

        if (mode == "UDP")
        {
            // Advanced packet loss analysis
            if (last_seq_num != -1)
            {
                int expected_seq = last_seq_num + 1;
                if (video_packet.sequence_number > expected_seq)
                {
                    // Packets lost
                    int losses = video_packet.sequence_number - expected_seq;
                    lost_packets += losses;
                    consecutive_losses += losses;
                    max_consecutive_losses = std::max(max_consecutive_losses, consecutive_losses);
                }
                else if (video_packet.sequence_number < expected_seq)
                {
                    // Out of order packet
                    out_of_order_packets++;
                }
                else
                {
                    consecutive_losses = 0; // Reset consecutive loss counter
                }
            }
            last_seq_num = std::max(last_seq_num, video_packet.sequence_number);
        }

        // Periodic progress update
        if (packets_received % 100 == 0)
        {
            double elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 current_time - first_packet_time)
                                 .count() /
                             1000.0;
            double current_throughput = elapsed > 0 ? (total_bytes_received * 8.0) / (elapsed * 1000000.0) : 0;

            std::cout << "Progress: " << packets_received << " packets, "
                      << std::fixed << std::setprecision(2) << current_throughput << " Mbps" << std::endl;
        }

    }

    monitoring_active = false;
    // Wait for monitoring thread to finish its last sample
    if (monitor_thread.joinable())
    {
        monitor_thread.join();
    }


    // --- Enhanced Performance Calculation and Reporting ---
    // **CORRECTION**: Calculate duration from first to last packet
    if (packets_received > 0) {
        metrics.stream_duration_s = std::chrono::duration_cast<std::chrono::microseconds>(
                                        last_received_time - first_packet_time)
                                        .count() /
                                    1000000.0;
    } else {
        metrics.stream_duration_s = 0;
    }


    metrics.throughput_mbps = (metrics.stream_duration_s > 0) ? (total_bytes_received * 8.0) / (metrics.stream_duration_s * 1000000.0) : 0;

    metrics.total_bytes_received = total_bytes_received;
    metrics.total_packets_received = packets_received;

    if (mode == "UDP")
    {
        int total_packets_expected = last_seq_num + 1;
        metrics.packet_loss_rate = (total_packets_expected > 0) ? (static_cast<double>(lost_packets) / total_packets_expected) * 100.0 : 0;
        metrics.total_packets_sent = total_packets_expected;
    }
    else
    {
        metrics.packet_loss_rate = 0.0; // TCP has no packet loss
        metrics.total_packets_sent = packets_received;
    }

    // Calculate average jitter
    double avg_jitter = packet_intervals.size() > 0 ? total_jitter / packet_intervals.size() : 0;

    // Calculate average CPU and Memory usage from samples
    if (!cpu_samples.empty()) {
        double total_cpu = 0;
        // Skip the first sample which can be an anomaly from program start
        for (size_t i = 1; i < cpu_samples.size(); ++i) {
            total_cpu += cpu_samples[i];
        }
        metrics.cpu_usage_percent = cpu_samples.size() > 1 ? total_cpu / (cpu_samples.size() - 1) : 0.0;
    }
    if (!memory_samples.empty()) {
        double total_mem = 0;
        for (double sample : memory_samples) {
            total_mem += sample;
        }
        metrics.memory_usage_mb = total_mem / memory_samples.size();
    }


    // --- Comprehensive Results Display ---
    std::cout << "\n"
              << std::string(50, '=') << std::endl;
    std::cout << "           PERFORMANCE ANALYSIS REPORT" << std::endl;
    std::cout << std::string(50, '=') << std::endl;

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Configuration:" << std::endl;
    std::cout << "  Protocol: " << mode << std::endl;
    std::cout << "  Resolution: " << resolution << std::endl;
    std::cout << "  Expected Bitrate: " << RESOLUTIONS.at(resolution).bitrate_kbps << " kbps" << std::endl;

    std::cout << "\nStream Statistics:" << std::endl;
    std::cout << "  Total Duration: " << metrics.stream_duration_s << " seconds" << std::endl;
    std::cout << "  Total Data Received: " << total_bytes_received << " bytes ("
              << total_bytes_received / (1024.0 * 1024.0) << " MB)" << std::endl;
    std::cout << "  Packets Received: " << packets_received << std::endl;

    std::cout << "\nPerformance Metrics:" << std::endl;
    std::cout << "  Throughput: " << metrics.throughput_mbps << " Mbps" << std::endl;
    std::cout << "  End-to-End Latency: " << metrics.latency_ms << " ms" << std::endl;
    std::cout << "  Average Jitter: " << avg_jitter << " ms" << std::endl;

    if (mode == "UDP")
    {
        std::cout << "  Packet Loss Rate: " << metrics.packet_loss_rate << "%" << std::endl;
        std::cout << "  Lost Packets: " << lost_packets << " / " << (last_seq_num + 1) << std::endl;
        std::cout << "  Out-of-Order Packets: " << out_of_order_packets << std::endl;
        std::cout << "  Max Consecutive Losses: " << max_consecutive_losses << std::endl;
    }

    std::cout << "\nResource Usage:" << std::endl;
    std::cout << "  Average CPU Usage: " << metrics.cpu_usage_percent << "%" << std::endl;
    std::cout << "  Average Memory Usage: " << metrics.memory_usage_mb << " MB" << std::endl;

    // Performance evaluation
    std::cout << "\nPerformance Evaluation:" << std::endl;
    double expected_throughput = RESOLUTIONS.at(resolution).bitrate_kbps / 1000.0;
    double efficiency = (metrics.throughput_mbps / expected_throughput) * 100.0;

    std::cout << "  Throughput Efficiency: " << efficiency << "%" << std::endl;

    if (efficiency > 90)
    {
        std::cout << "  Quality Assessment: EXCELLENT - Near optimal performance" << std::endl;
    }
    else if (efficiency > 75)
    {
        std::cout << "  Quality Assessment: GOOD - Acceptable performance" << std::endl;
    }
    else if (efficiency > 50)
    {
        std::cout << "  Quality Assessment: FAIR - Degraded performance" << std::endl;
    }
    else
    {
        std::cout << "  Quality Assessment: POOR - Significant performance issues" << std::endl;
    }

    if (mode == "UDP" && metrics.packet_loss_rate > 5.0)
    {
        std::cout << "  WARNING: High packet loss detected ("
                  << metrics.packet_loss_rate << "%) - Consider TCP for reliable delivery" << std::endl;
    }

    std::cout << std::string(50, '=') << std::endl;

    // Save metrics to CSV file
    std::string filename = "client_metrics_" + mode + "_" + resolution + ".csv";
    SystemMonitor::logMetrics(metrics, filename);
    std::cout << "Metrics saved to: " << filename << std::endl;

    close(stream_sock);
    return 0;
}


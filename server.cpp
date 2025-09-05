#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <thread>
#include <chrono>
#include <vector>
#include <random>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <algorithm>
#include <signal.h>
#include "common.h"

// Global variables for scheduling
std::queue<std::pair<int, std::string>> client_queue;
std::mutex queue_mutex;
std::condition_variable queue_cv;
std::atomic<bool> server_running(true);
std::string scheduling_policy;

// Round Robin variables
std::vector<std::pair<int, std::string>> active_clients;
std::mutex rr_mutex;
std::atomic<int> current_rr_index(0);

// Thread management for graceful shutdown
std::vector<std::thread> client_threads;
std::mutex threads_mutex;

// Global socket for signal handler
std::atomic<int> main_server_socket(-1);

// Forward declarations
void stream_video(int stream_port, const std::string& mode, const std::string& client_ip, 
                 const std::string& resolution);
void handle_client(int client_sock, std::string client_ip);
void scheduler_thread();
void signal_handler(int signal);

// Signal handler function
void signal_handler(int signal) {
    std::cout << "\nSignal " << signal << " received. Shutting down server gracefully..." << std::endl;
    server_running = false;
    queue_cv.notify_all();
    
    // Close the main socket to unblock accept()
    int sock = main_server_socket.load();
    if (sock >= 0) {
        shutdown(sock, SHUT_RDWR);
        close(sock);
    }
}

// Thread function to handle each client
void handle_client(int client_sock, std::string client_ip) {
    Packet request, response;

    if (recv(client_sock, &request, sizeof(Packet), 0) <= 0) {
        std::cerr << "Error reading from socket or client disconnected: " << client_ip << std::endl;
        close(client_sock);
        return;
    }

    std::cout << "Received request from " << client_ip << ": '" << request.message << "'" << std::endl;

    std::string request_str(request.message);
    size_t space_pos = request_str.find(" ");
    std::string mode = request_str.substr(0, space_pos);
    std::string resolution = request_str.substr(space_pos + 1);

    if (RESOLUTIONS.find(resolution) == RESOLUTIONS.end()) {
        std::cerr << "Invalid resolution requested: " << resolution << std::endl;
        close(client_sock);
        return;
    }

    response.stream_port = 50000 + (rand() % 10000);
    snprintf(response.message, MSG_LEN, "Stream ready for %s resolution in %s mode.", 
             resolution.c_str(), mode.c_str());

    if (send(client_sock, &response, sizeof(Packet), 0) < 0) {
        perror("ERROR writing to socket");
        close(client_sock);
        return;
    }
    
    std::cout << "Sent response to " << client_ip << " - Stream port: " << response.stream_port << std::endl;
    close(client_sock);

    stream_video(response.stream_port, mode, client_ip, resolution);
}

// Function to handle the actual video data streaming
void stream_video(int stream_port, const std::string& mode, const std::string& client_ip, 
                 const std::string& resolution) {
    int stream_sock;
    sockaddr_in server_addr{}, client_addr{};
    socklen_t client_len = sizeof(client_addr);
    
    auto config = RESOLUTIONS.at(resolution);
    
    if (mode == "TCP") {
        int listen_sock = socket(AF_INET, SOCK_STREAM, 0);
        int opt = 1;
        setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        server_addr.sin_family = AF_INET;
        server_addr.sin_addr.s_addr = inet_addr("0.0.0.0");
        server_addr.sin_port = htons(stream_port);

        if (bind(listen_sock, (sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
            perror("ERROR on binding streaming TCP socket");
            close(listen_sock);
            return;
        }

        listen(listen_sock, 1);
        std::cout << "TCP Streaming server listening on port " << stream_port 
                  << " for " << client_ip << " (" << resolution << ")" << std::endl;
        
        std::this_thread::sleep_for(std::chrono::milliseconds(50));

        stream_sock = accept(listen_sock, (sockaddr *)&client_addr, &client_len);
        if (stream_sock < 0) {
            if (server_running) perror("ERROR on accept for streaming");
            close(listen_sock);
            return;
        }
        close(listen_sock);
    } else { // UDP
        stream_sock = socket(AF_INET, SOCK_DGRAM, 0);
        int opt = 1;
        setsockopt(stream_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        server_addr.sin_family = AF_INET;
        server_addr.sin_addr.s_addr = inet_addr("0.0.0.0");
        server_addr.sin_port = htons(stream_port);

        if (bind(stream_sock, (sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
            perror("ERROR on binding streaming UDP socket");
            close(stream_sock);
            return;
        }
        
        char buffer[10];
        recvfrom(stream_sock, buffer, 10, 0, (sockaddr *)&client_addr, &client_len);
        std::cout << "UDP Streaming server ready on port " << stream_port 
                  << " for " << client_ip << " (" << resolution << ")" << std::endl;
    }

    VideoPacket video_packet;
    auto start_time = std::chrono::steady_clock::now();
    int seq_num = 0;
    
    std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> loss_dist(1, 100);
    
    auto packet_interval = std::chrono::milliseconds(config.packet_rate_ms);
    
    while (server_running && std::chrono::duration_cast<std::chrono::seconds>(
           std::chrono::steady_clock::now() - start_time).count() < STREAM_DURATION_S) {
        
        video_packet.sequence_number = seq_num++;
        video_packet.timestamp = get_current_time_ms();
        video_packet.resolution_bitrate = config.bitrate_kbps;
        char fill_char = (resolution == "480p") ? 'L' : (resolution == "720p") ? 'M' : 'H';
        memset(video_packet.data, fill_char, VIDEO_CHUNK_SIZE);

        if (mode == "TCP") {
            if (send(stream_sock, &video_packet, sizeof(video_packet), 0) <= 0) break;
        } else {
             int loss_threshold = (resolution == "480p") ? 5 : (resolution == "720p") ? 8 : 12;
            if (loss_dist(rng) > loss_threshold) {
                 sendto(stream_sock, &video_packet, sizeof(video_packet), 0, (sockaddr *)&client_addr, client_len);
            }
        }
        
        std::this_thread::sleep_for(packet_interval/4.5);
    }

    std::cout << "Finished streaming " << resolution << " to " << client_ip << std::endl;
    close(stream_sock);
}

// Scheduler Thread
void scheduler_thread() {
    while (server_running) {
        std::unique_lock<std::mutex> lock(queue_mutex);
        queue_cv.wait(lock, [] { return !client_queue.empty() || !server_running; });
        
        if (!server_running) break;
        
        auto client_info = client_queue.front();
        client_queue.pop();
        lock.unlock();
        
        std::lock_guard<std::mutex> threads_lock(threads_mutex);
        client_threads.emplace_back(handle_client, client_info.first, client_info.second);
        // if (scheduling_policy == "FCFS") {
        //     // ** THE FIX for FCFS **: Handle the client directly and wait for it to finish.
        //     handle_client(client_info.first, client_info.second);
        // } else { // For RR (and default) - launch in a thread
        //     std::lock_guard<std::mutex> threads_lock(threads_mutex);
        //     client_threads.emplace_back(handle_client, client_info.first, client_info.second);
        // }
    }
}

// Main function
int main(int argc, char *argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: " << argv[0] << " <Server_Port> <Scheduling_Policy: FCFS/RR>" << std::endl;
        return 1;
    }
    int port = std::stoi(argv[1]);
    scheduling_policy = argv[2];

    if (scheduling_policy != "FCFS" && scheduling_policy != "RR") {
        std::cerr << "ERROR: Invalid policy. Use 'FCFS' or 'RR'." << std::endl;
        return 1;
    }
    
    std::cout << "Enhanced Video Streaming Server starting with " << scheduling_policy 
              << " policy on port " << port << std::endl;

    int server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0) error("ERROR opening socket");
    
    // Store the socket for signal handler
    main_server_socket.store(server_sock);
    
    // Set up signal handlers
    signal(SIGTERM, signal_handler);
    signal(SIGINT, signal_handler);
    
    // Add SO_REUSEADDR to the main listening socket
    int opt = 1;
    if (setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        error("ERROR setting SO_REUSEADDR");
    }

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr("0.0.0.0");
    server_addr.sin_port = htons(port);

    if (bind(server_sock, (sockaddr *)&server_addr, sizeof(server_addr)) < 0)
        error("ERROR on binding");

    listen(server_sock, 20);
    std::cout << "Server listening for initial connections on port " << port << "..." << std::endl;
    
    std::thread scheduler(scheduler_thread);

    while (server_running) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        int client_sock = accept(server_sock, (sockaddr *)&client_addr, &client_len);
        
        if (client_sock < 0) {
            if (server_running) {
                perror("ERROR on accept");
            }
            break;
        }

        if (!server_running) {
            close(client_sock);
            break;
        }

        char client_ip_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip_str, INET_ADDRSTRLEN);
        
        {
            std::lock_guard<std::mutex> lock(queue_mutex);
            client_queue.push({client_sock, std::string(client_ip_str)});
        }
        queue_cv.notify_one();
    }

    // Cleanup
    std::cout << "Shutting down server..." << std::endl;
    server_running = false;
    queue_cv.notify_all();
    
    if (scheduler.joinable()) {
        scheduler.join();
    }

    // Wait for client threads to complete with timeout
    std::cout << "Waiting for " << client_threads.size() << " client threads to complete..." << std::endl;
    for (auto& t : client_threads) {
        if (t.joinable()) {
            t.join();
        }
    }

    // Close the main socket
    int sock = main_server_socket.load();
    if (sock >= 0) {
        close(sock);
        main_server_socket.store(-1);
    }

    std::cout << "Server shutdown complete." << std::endl;
    return 0;
}
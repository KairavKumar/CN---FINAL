# Enhanced Video Streaming Simulation Makefile
CC = g++
CFLAGS = -std=c++17 -Wall -Wextra -O2 -pthread
LDFLAGS = -pthread

# Source files
SERVER_SRC = server.cpp
CLIENT_SRC = client.cpp
COMMON_HDR = common.h

# Binary names
SERVER_BIN = streaming_server
CLIENT_BIN = streaming_client

# Default target
all: $(SERVER_BIN) $(CLIENT_BIN)

# Server compilation
$(SERVER_BIN): $(SERVER_SRC) $(COMMON_HDR)
	$(CC) $(CFLAGS) -o $(SERVER_BIN) $(SERVER_SRC) $(LDFLAGS)

# Client compilation  
$(CLIENT_BIN): $(CLIENT_SRC) $(COMMON_HDR)
	$(CC) $(CFLAGS) -o $(CLIENT_BIN) $(CLIENT_SRC) $(LDFLAGS)

# Debug versions
debug: CFLAGS += -g -DDEBUG
debug: $(SERVER_BIN) $(CLIENT_BIN)

# Clean build artifacts
clean:
	rm -f $(SERVER_BIN) $(CLIENT_BIN)
	rm -f *.csv *.png generate_graphs.py
	rm -f core.*

# Install Python dependencies for graph generation
install-deps:
	@echo "Installing Python dependencies for graph generation..."
	@pip3 install --user matplotlib pandas seaborn || echo "Please install Python3 and pip3"

# Test targets
test-tcp-480p:
	@echo "Starting TCP 480p test..."
	./$(SERVER_BIN) 8080 FCFS &
	@sleep 2
	./$(CLIENT_BIN) 127.0.0.1 8080 TCP 480p
	@pkill -f $(SERVER_BIN) || true

test-udp-720p:
	@echo "Starting UDP 720p test..."
	./$(SERVER_BIN) 8081 RR &
	@sleep 2
	./$(CLIENT_BIN) 127.0.0.1 8081 UDP 720p
	@pkill -f $(SERVER_BIN) || true

test-tcp-1080p:
	@echo "Starting TCP 1080p test..."
	./$(SERVER_BIN) 8082 FCFS &
	@sleep 2
	./$(CLIENT_BIN) 127.0.0.1 8082 TCP 1080p
	@pkill -f $(SERVER_BIN) || true

# Comprehensive test suite
test-all: $(SERVER_BIN) $(CLIENT_BIN)
	@echo "Running comprehensive test suite..."
	@echo "Test 1: TCP 480p with FCFS scheduling"
	./$(SERVER_BIN) 8080 FCFS &
	@sleep 2
	./$(CLIENT_BIN) 127.0.0.1 8080 TCP 480p
	@pkill -f $(SERVER_BIN) || true
	@sleep 1
	
	@echo "Test 2: UDP 720p with RR scheduling"
	./$(SERVER_BIN) 8081 RR &
	@sleep 2
	./$(CLIENT_BIN) 127.0.0.1 8081 UDP 720p
	@pkill -f $(SERVER_BIN) || true
	@sleep 1
	
	@echo "Test 3: TCP 1080p with FCFS scheduling"
	./$(SERVER_BIN) 8082 FCFS &
	@sleep 2
	./$(CLIENT_BIN) 127.0.0.1 8082 TCP 1080p
	@pkill -f $(SERVER_BIN) || true
	@sleep 1
	
	@echo "Test 4: UDP 1080p with RR scheduling"
	./$(SERVER_BIN) 8083 RR &
	@sleep 2
	./$(CLIENT_BIN) 127.0.0.1 8083 UDP 1080p
	@pkill -f $(SERVER_BIN) || true
	
	@echo "All tests completed. Check generated CSV files and graphs."

# Multiple client simulation
test-concurrent:
	@echo "Testing concurrent clients..."
	./$(SERVER_BIN) 9000 RR &
	@sleep 2
	./$(CLIENT_BIN) 127.0.0.1 9000 TCP 480p &
	./$(CLIENT_BIN) 127.0.0.1 9000 UDP 720p &
	./$(CLIENT_BIN) 127.0.0.1 9000 TCP 1080p &
	@wait
	@pkill -f $(SERVER_BIN) || true

# Performance monitoring
monitor:
	@echo "Starting system resource monitoring..."
	@echo "PID,CPU%,MEM%,CMD" > resource_monitor.csv
	@while true; do \
		ps aux | grep -E "($(SERVER_BIN)|$(CLIENT_BIN))" | grep -v grep | \
		awk '{print $$2","$$3","$$4","$$11}' >> resource_monitor.csv; \
		sleep 1; \
	done

# Help target
help:
	@echo "Enhanced Video Streaming Simulation Build System"
	@echo "================================================"
	@echo "Available targets:"
	@echo "  all           - Build both server and client (default)"
	@echo "  debug         - Build with debug symbols"
	@echo "  clean         - Remove all build artifacts"
	@echo "  install-deps  - Install Python dependencies for graphs"
	@echo ""
	@echo "Test targets:"
	@echo "  test-tcp-480p    - Quick TCP 480p test"
	@echo "  test-udp-720p    - Quick UDP 720p test"
	@echo "  test-tcp-1080p   - Quick TCP 1080p test"
	@echo "  test-all         - Run comprehensive test suite"
	@echo "  test-concurrent  - Test multiple concurrent clients"
	@echo ""
	@echo "Monitoring:"
	@echo "  monitor       - Monitor system resources (Ctrl+C to stop)"
	@echo ""
	@echo "Usage examples:"
	@echo "  Server: ./$(SERVER_BIN) <port> <FCFS|RR>"
	@echo "  Client: ./$(CLIENT_BIN) <server_ip> <port> <TCP|UDP> <480p|720p|1080p>"

.PHONY: all debug clean install-deps test-tcp-480p test-udp-720p test-tcp-1080p test-all test-concurrent monitor help
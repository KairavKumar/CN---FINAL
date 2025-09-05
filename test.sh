#!/bin/bash

# Enhanced test script that runs multiple clients concurrently for both FCFS and RR
# to properly test the scheduling policies and generate comprehensive TCP vs UDP comparisons

set -e # Exit immediately if a command exits with a non-zero status.

# --- Configuration ---
SERVER_BINARY="./streaming_server"
CLIENT_BINARY="./streaming_client"
SERVER_PORT=9000
ANALYSIS_DIR="final_report"
ANALYZER_SCRIPT="performance_analyzer.py"

# Find the WSL IP address automatically
SERVER_IP=$(hostname -I | awk '{print $1}')

# Test configurations
PROTOCOLS=("TCP" "UDP")
RESOLUTIONS=("480p" "720p" "1080p")
SCHEDULING_POLICIES=("FCFS" "RR")

# Number of concurrent clients to test scheduling policies properly
CONCURRENT_CLIENTS=3

# Colors for output
GREEN='\033[0;32m'
BLUE='\033[0;34m'
YELLOW='\033[1;33m'
RED='\033[0;31m'
NC='\033[0m'

# Function to kill server and clean up
cleanup_server() {
    local server_pid=$1
    if [ ! -z "$server_pid" ] && kill -0 "$server_pid" 2>/dev/null; then
        echo -e "${YELLOW}Terminating server (PID: $server_pid)...${NC}"
        kill -TERM "$server_pid" 2>/dev/null || true
        sleep 2
        
        # Force kill if still running
        if kill -0 "$server_pid" 2>/dev/null; then
            echo -e "${RED}Force killing server...${NC}"
            kill -KILL "$server_pid" 2>/dev/null || true
        fi
        wait "$server_pid" 2>/dev/null || true
    fi
    
    # Additional cleanup: kill any remaining server processes on the port
    local pids=$(lsof -ti:$SERVER_PORT 2>/dev/null || true)
    if [ ! -z "$pids" ]; then
        echo -e "${YELLOW}Cleaning up remaining processes on port $SERVER_PORT...${NC}"
        echo "$pids" | xargs -r kill -TERM 2>/dev/null || true
        sleep 1
        echo "$pids" | xargs -r kill -KILL 2>/dev/null || true
    fi
    
    # Wait for port to be free
    echo -e "${YELLOW}Waiting for port $SERVER_PORT to be available...${NC}"
    local attempts=0
    while lsof -ti:$SERVER_PORT >/dev/null 2>&1 && [ $attempts -lt 10 ]; do
        sleep 1
        attempts=$((attempts + 1))
    done
    
    if [ $attempts -eq 10 ]; then
        echo -e "${RED}Warning: Port may still be in use after cleanup${NC}"
    else
        echo -e "${GREEN}Port $SERVER_PORT is now available${NC}"
    fi
}

# Function to run concurrent clients
run_concurrent_clients() {
    local policy=$1
    local proto=$2
    local res=$3
    local port=$4
    
    echo -e "${BLUE}Running ${CONCURRENT_CLIENTS} concurrent clients: ${proto} ${res} [${policy}]${NC}"
    
    local pids=()
    local output_files=()
    
    # Start concurrent clients
    for ((i=1; i<=CONCURRENT_CLIENTS; i++)); do
        local output_file="client_metrics_${proto}_${res}_${policy}_client${i}.csv"
        output_files+=("$output_file")
        
        # Run client in background and capture its PID
        ${CLIENT_BINARY} ${SERVER_IP} ${port} ${proto} ${res} > "client_output_${i}.log" 2>&1 &
        local client_pid=$!
        pids+=($client_pid)
        
        echo "Started client $i (PID: $client_pid)"
        
        # Small delay between client starts to avoid overwhelming the server
        sleep 0.5
    done
    
    # Wait for all clients to complete
    echo "Waiting for all ${CONCURRENT_CLIENTS} clients to complete..."
    for pid in "${pids[@]}"; do
        wait $pid
        local exit_code=$?
        if [ $exit_code -ne 0 ]; then
            echo -e "${RED}Warning: Client PID $pid exited with code $exit_code${NC}"
        fi
    done
    
    # Consolidate results - we'll take the first successful client's results
    # but rename to indicate it was part of concurrent testing
    local found_result=false
    for ((i=1; i<=CONCURRENT_CLIENTS; i++)); do
        local individual_file="client_metrics_${proto}_${res}.csv"
        local target_file="client_metrics_${proto}_${res}_${policy}.csv"
        
        if [ -f "$individual_file" ]; then
            if [ "$found_result" = false ]; then
                mv "$individual_file" "$target_file"
                found_result=true
                echo "Saved results from concurrent test to $target_file"
            else
                rm -f "$individual_file"  # Remove duplicate files
            fi
        fi
    done
    
    if [ "$found_result" = false ]; then
        echo -e "${RED}Warning: No results found for concurrent ${proto} ${res} ${policy} test${NC}"
    fi
    
    # Clean up log files
    rm -f client_output_*.log
    
    echo -e "${GREEN}Concurrent client test completed for ${proto} ${res} [${policy}]${NC}"
}

# Trap to ensure cleanup on script exit
trap 'cleanup_server $SERVER_PID; exit 1' INT TERM EXIT

echo -e "${BLUE}========================================================${NC}"
echo -e "${BLUE}  STARTING ENHANCED CONCURRENT VIDEO STREAMING TESTS   ${NC}"
echo -e "${BLUE}========================================================${NC}"

# --- 1. Clean up any existing processes and results ---
echo -e "${YELLOW}Cleaning up previous test results and processes...${NC}"
cleanup_server ""  # Clean up any existing processes
rm -f client_metrics_*.csv
rm -f client_output_*.log
rm -rf "$ANALYSIS_DIR"
mkdir -p "$ANALYSIS_DIR"

# --- 2. Run all test combinations for each policy with concurrent clients ---
for policy in "${SCHEDULING_POLICIES[@]}"; do
    echo -e "\n${GREEN}======================================================${NC}"
    echo -e "${GREEN}   TESTING ${policy} POLICY WITH CONCURRENT CLIENTS   ${NC}"
    echo -e "${GREEN}======================================================${NC}"

    # Use different ports for different policies to avoid conflicts
    if [ "$policy" = "FCFS" ]; then
        SERVER_PORT=9000
    else
        SERVER_PORT=9001
    fi

    # Start the server in the background for the current policy
    echo -e "${GREEN}Starting server with ${policy} policy on port ${SERVER_PORT}...${NC}"
    ${SERVER_BINARY} ${SERVER_PORT} ${policy} &
    SERVER_PID=$!
    echo "Server started with PID: ${SERVER_PID}"
    
    # Wait for server to be ready
    echo -e "${YELLOW}Waiting for server to initialize...${NC}"
    sleep 3
    
    # Verify server is running
    if ! kill -0 "$SERVER_PID" 2>/dev/null; then
        echo -e "${RED}ERROR: Server failed to start!${NC}"
        exit 1
    fi

    # Run concurrent tests for each protocol and resolution combination
    for proto in "${PROTOCOLS[@]}"; do
        for res in "${RESOLUTIONS[@]}"; do
            echo -e "\n${BLUE}========================================${NC}"
            echo -e "${BLUE}Testing: ${proto} at ${res} [Policy: ${policy}]${NC}"
            echo -e "${BLUE}========================================${NC}"
            
            # Run concurrent clients
            run_concurrent_clients "$policy" "$proto" "$res" "$SERVER_PORT"
            
            # Longer pause between different test combinations to let server stabilize
            echo -e "${YELLOW}Pausing between test combinations...${NC}"
            sleep 3
        done
    done

    # Shut down the server for this policy
    echo -e "\n${YELLOW}Tests for ${policy} completed. Shutting down server...${NC}"
    cleanup_server "$SERVER_PID"
    SERVER_PID=""
    
    echo -e "${GREEN}Server for ${policy} shutdown complete.${NC}"
    
    # Wait between policy changes
    sleep 2
done

# Disable trap since we're doing manual cleanup now
trap - INT TERM EXIT

# --- 3. Aggregate all CSV results into one file ---
echo -e "\n${GREEN}Aggregating CSV results...${NC}"
COMBINED_CSV="${ANALYSIS_DIR}/all_metrics.csv"

# Count available CSV files
csv_files=(client_metrics_*_*_*.csv)
if [ ${#csv_files[@]} -eq 0 ] || [ ! -f "${csv_files[0]}" ]; then
    echo -e "${RED}ERROR: No CSV files found to aggregate!${NC}"
    echo "Looking for files matching: client_metrics_*_*_*.csv"
    ls -la client_metrics_*.csv 2>/dev/null || echo "No client_metrics files found"
    exit 1
fi

echo "Found ${#csv_files[@]} CSV files to aggregate:"
for f in "${csv_files[@]}"; do
    echo "  - $f"
done

# Write the new header with the Scheduling_Policy column
echo "Timestamp,Protocol,Resolution,Scheduling_Policy,Throughput_Mbps,Latency_ms,Packet_Loss_%,CPU_Usage_%,Memory_Usage_MB,Total_Packets_Sent,Total_Packets_Received,Total_Bytes_Received,Stream_Duration_s" > ${COMBINED_CSV}

# Append data from all individual files, adding the policy column
for f in "${csv_files[@]}"; do
    if [ ! -f "$f" ]; then
        echo -e "${YELLOW}Warning: File $f not found, skipping...${NC}"
        continue
    fi
    
    # Extract policy from filename (e.g., FCFS from client_metrics_TCP_480p_FCFS.csv)
    policy=$(echo "$f" | rev | cut -d'_' -f1 | rev | cut -d'.' -f1)
    
    echo "Processing $f with policy: $policy"
    
    # Use awk to add the policy as the 4th column to each data row
    tail -n +2 "$f" | awk -v p="$policy" 'BEGIN{FS=OFS=","} {print $1,$2,$3,p,$4,$5,$6,$7,$8,$9,$10,$11,$12}' >> ${COMBINED_CSV}
done

echo "All results saved to ${COMBINED_CSV}"

# Verify the combined CSV has data
line_count=$(wc -l < ${COMBINED_CSV})
if [ $line_count -le 1 ]; then
    echo -e "${RED}ERROR: Combined CSV file is empty or only has headers!${NC}"
    cat ${COMBINED_CSV}
    exit 1
fi

echo "Combined CSV has $((line_count - 1)) data rows"

# Show a preview of the combined data
echo -e "\n${BLUE}Preview of combined data:${NC}"
head -n 5 ${COMBINED_CSV}

# --- 4. Generate the final comprehensive report ---
echo -e "\n${GREEN}Generating enhanced analysis report with TCP vs UDP comparisons...${NC}"
if python3 ${ANALYZER_SCRIPT} ${COMBINED_CSV} --output ${ANALYSIS_DIR}; then
    echo -e "\n${BLUE}========================================================${NC}"
    echo -e "${GREEN}           COMPREHENSIVE ANALYSIS COMPLETE!            ${NC}"
    echo -e "${GREEN}                                                        ${NC}"
    echo -e "${GREEN}Results available in '${ANALYSIS_DIR}' directory:      ${NC}"
    echo -e "${GREEN}  - TCP vs UDP performance comparisons                 ${NC}"
    echo -e "${GREEN}  - FCFS vs Round-Robin scheduling analysis           ${NC}"
    echo -e "${GREEN}  - Packet loss and latency analysis                  ${NC}"
    echo -e "${GREEN}  - Comprehensive summary report                      ${NC}"
    echo -e "${BLUE}========================================================${NC}"
else
    echo -e "${RED}ERROR: Failed to generate analysis report${NC}"
    echo -e "${YELLOW}You can manually run: python3 ${ANALYZER_SCRIPT} ${COMBINED_CSV}${NC}"
    exit 1
fi

# List all generated files
echo -e "\n${BLUE}Generated files:${NC}"
ls -la ${ANALYSIS_DIR}/
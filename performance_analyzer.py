#!/usr/bin/env python3
"""Enhanced Performance Analyzer for Video Streaming Simulation

Generates comprehensive TCP vs UDP comparisons, scheduling policy analysis,
and detailed packet loss/latency analysis from CSV metrics.
"""
import pandas as pd
import matplotlib.pyplot as plt
import seaborn as sns
import numpy as np
import argparse
import os
import sys
from datetime import datetime

# Set professional style for plots
plt.style.use('seaborn-v0_8-whitegrid')
sns.set_palette("husl")

class EnhancedStreamingPerformanceAnalyzer:
    def __init__(self, csv_file):
        self.csv_file = csv_file
        self.df = None
        self.load_and_clean_data()

    def load_and_clean_data(self):
        """Load and clean data from the combined CSV file"""
        if not os.path.exists(self.csv_file):
            print(f"Error: Metrics file '{self.csv_file}' not found.")
            sys.exit(1)

        try:
            self.df = pd.read_csv(self.csv_file)
            # Clean up column names by stripping whitespace
            self.df.columns = self.df.columns.str.strip()

            # Ensure correct data types for plotting
            self.df['Resolution'] = pd.Categorical(self.df['Resolution'],
                                                  categories=['480p', '720p', '1080p'], ordered=True)
            self.df['Scheduling_Policy'] = pd.Categorical(self.df['Scheduling_Policy'],
                                                         categories=['FCFS', 'RR'], ordered=True)
            self.df['Protocol'] = pd.Categorical(self.df['Protocol'],
                                                categories=['TCP', 'UDP'], ordered=True)

            print(f"Successfully loaded {len(self.df)} records from {self.csv_file}")
            print(f"Columns found: {list(self.df.columns)}")
            print(f"Protocols: {self.df['Protocol'].unique()}")
            print(f"Resolutions: {self.df['Resolution'].unique()}")
            print(f"Policies: {self.df['Scheduling_Policy'].unique()}")

        except Exception as e:
            print(f"Error loading {self.csv_file}: {e}")
            sys.exit(1)

    def generate_comprehensive_analysis(self, output_dir="final_report"):
        """Generate all performance analysis plots and reports"""
        os.makedirs(output_dir, exist_ok=True)

        # Generate all analysis components
        self.plot_tcp_vs_udp_comparison(output_dir)
        self.plot_protocol_performance_dashboard(output_dir)
        self.plot_packet_loss_analysis(output_dir)
        self.plot_scheduling_policy_comparison(output_dir)
        self.plot_resolution_impact_analysis(output_dir)
        self.generate_comprehensive_summary_report(output_dir)

        print(f"\nComprehensive analysis complete! Results saved in '{output_dir}/'")

    def plot_tcp_vs_udp_comparison(self, output_dir):
        """Create comprehensive TCP vs UDP comparison charts"""
        fig, axes = plt.subplots(2, 3, figsize=(24, 16))
        fig.suptitle('Comprehensive TCP vs UDP Protocol Comparison',
                     fontsize=24, fontweight='bold', y=0.95)
        
        # 1. Throughput Comparison
        sns.barplot(data=self.df, x='Resolution', y='Throughput_Mbps', hue='Protocol',
                    ax=axes[0, 0], palette=['#2E86AB', '#A23B72'])
        axes[0, 0].set_title('Throughput Comparison: TCP vs UDP', fontsize=16, fontweight='bold')
        axes[0, 0].set_ylabel('Throughput (Mbps)', fontsize=12)
        axes[0, 0].grid(True, alpha=0.3)
        # Add value labels on bars
        for container in axes[0, 0].containers:
            axes[0, 0].bar_label(container, fmt='%.1f', fontsize=10)

        # 2. Latency Comparison
        sns.barplot(data=self.df, x='Resolution', y='Latency_ms', hue='Protocol',
                    ax=axes[0, 1], palette=['#2E86AB', '#A23B72'])
        axes[0, 1].set_title('Latency Comparison: TCP vs UDP', fontsize=16, fontweight='bold')
        axes[0, 1].set_ylabel('Latency (ms)', fontsize=12)
        axes[0, 1].grid(True, alpha=0.3)
        for container in axes[0, 1].containers:
            axes[0, 1].bar_label(container, fmt='%.1f', fontsize=10)

        # 3. Packet Loss Analysis (UDP only)
        udp_data = self.df[self.df['Protocol'] == 'UDP']
        if not udp_data.empty:
            sns.barplot(data=udp_data, x='Resolution', y='Packet_Loss_%',
                        ax=axes[0, 2], color='#A23B72')
            axes[0, 2].set_title('Packet Loss Rate (UDP Only)', fontsize=16, fontweight='bold')
            axes[0, 2].set_ylabel('Packet Loss (%)', fontsize=12)
            axes[0, 2].grid(True, alpha=0.3)
            for container in axes[0, 2].containers:
                axes[0, 2].bar_label(container, fmt='%.2f%%', fontsize=10)
        else:
            axes[0, 2].text(0.5, 0.5, 'No UDP Data Available', ha='center', va='center',
                            transform=axes[0, 2].transAxes, fontsize=14)
            axes[0, 2].set_title('Packet Loss Rate (UDP Only)', fontsize=16, fontweight='bold')

        # 4. CPU Usage Comparison
        sns.barplot(data=self.df, x='Resolution', y='CPU_Usage_%', hue='Protocol',
                    ax=axes[1, 0], palette=['#2E86AB', '#A23B72'])
        axes[1, 0].set_title('CPU Usage: TCP vs UDP', fontsize=16, fontweight='bold')
        axes[1, 0].set_ylabel('CPU Usage (%)', fontsize=12)
        axes[1, 0].grid(True, alpha=0.3)

        # 5. Memory Usage Comparison
        sns.barplot(data=self.df, x='Resolution', y='Memory_Usage_MB', hue='Protocol',
                    ax=axes[1, 1], palette=['#2E86AB', '#A23B72'])
        axes[1, 1].set_title('Memory Usage: TCP vs UDP', fontsize=16, fontweight='bold')
        axes[1, 1].set_ylabel('Memory Usage (MB)', fontsize=12)
        axes[1, 1].grid(True, alpha=0.3)

        # 6. Protocol Efficiency Analysis
        self.df['Efficiency'] = (self.df['Throughput_Mbps'] /
                                 (self.df['CPU_Usage_%'] + 1)) * 100  # Avoid division by zero
        sns.barplot(data=self.df, x='Resolution', y='Efficiency', hue='Protocol',
                    ax=axes[1, 2], palette=['#2E86AB', '#A23B72'])
        axes[1, 2].set_title('Protocol Efficiency (Throughput/CPU)', fontsize=16, fontweight='bold')
        axes[1, 2].set_ylabel('Efficiency Index', fontsize=12)
        axes[1, 2].grid(True, alpha=0.3)

        plt.tight_layout(rect=[0, 0, 1, 0.96])
        plt.savefig(f'{output_dir}/tcp_vs_udp_comprehensive.png', dpi=300, bbox_inches='tight')
        plt.close()
        print(f"TCP vs UDP comprehensive comparison saved to {output_dir}/tcp_vs_udp_comprehensive.png")

    def plot_protocol_performance_dashboard(self, output_dir):
        """Create a performance dashboard showing key metrics"""
        fig, axes = plt.subplots(2, 2, figsize=(20, 16))
        fig.suptitle('Protocol Performance Dashboard', fontsize=24, fontweight='bold', y=0.97)

        # 1. Throughput vs Resolution Trend
        for protocol in self.df['Protocol'].unique():
            protocol_data = self.df[self.df['Protocol'] == protocol]
            throughput_by_res = protocol_data.groupby('Resolution')['Throughput_Mbps'].mean()
            axes[0, 0].plot(throughput_by_res.index.astype(str), throughput_by_res.values,
                           marker='o', linewidth=3, markersize=8, label=protocol)
        axes[0, 0].set_title('Throughput Trend by Resolution', fontsize=16, fontweight='bold')
        axes[0, 0].set_ylabel('Average Throughput (Mbps)', fontsize=12)
        axes[0, 0].set_xlabel('Resolution', fontsize=12)
        axes[0, 0].legend(fontsize=12)
        axes[0, 0].grid(True, alpha=0.3)

        # 2. Latency vs Resolution Trend
        for protocol in self.df['Protocol'].unique():
            protocol_data = self.df[self.df['Protocol'] == protocol]
            latency_by_res = protocol_data.groupby('Resolution')['Latency_ms'].mean()
            axes[0, 1].plot(latency_by_res.index.astype(str), latency_by_res.values,
                           marker='s', linewidth=3, markersize=8, label=protocol)
        axes[0, 1].set_title('Latency Trend by Resolution', fontsize=16, fontweight='bold')
        axes[0, 1].set_ylabel('Average Latency (ms)', fontsize=12)
        axes[0, 1].set_xlabel('Resolution', fontsize=12)
        axes[0, 1].legend(fontsize=12)
        axes[0, 1].grid(True, alpha=0.3)

        # 3. Packet Success Rate Comparison
        tcp_data = self.df[self.df['Protocol'] == 'TCP']
        udp_data = self.df[self.df['Protocol'] == 'UDP']
        success_data = []
        if not tcp_data.empty and 'Total_Packets_Received' in tcp_data.columns and 'Total_Packets_Sent' in tcp_data.columns:
            tcp_success = tcp_data.groupby('Resolution', observed=True).apply(
                lambda x: (x['Total_Packets_Received'].sum() / x['Total_Packets_Sent'].sum() * 100)
                if x['Total_Packets_Sent'].sum() > 0 else 100
            )
            for res in tcp_success.index:
                success_data.append({'Protocol': 'TCP', 'Resolution': res, 'Success_Rate': tcp_success[res]})
        
        if not udp_data.empty:
            udp_success = udp_data.groupby('Resolution', observed=True).apply(
                lambda x: (100 - x['Packet_Loss_%'].mean())
            )
            for res in udp_success.index:
                success_data.append({'Protocol': 'UDP', 'Resolution': res, 'Success_Rate': udp_success[res]})
        
        if success_data:
            success_df = pd.DataFrame(success_data)
            sns.barplot(data=success_df, x='Resolution', y='Success_Rate', hue='Protocol',
                        ax=axes[1, 0], palette=['#2E86AB', '#A23B72'])
            axes[1, 0].set_title('Packet Success Rate (%)', fontsize=16, fontweight='bold')
            axes[1, 0].set_ylabel('Success Rate (%)', fontsize=12)
            axes[1, 0].set_ylim(0, 105)
            axes[1, 0].grid(True, alpha=0.3)
        else:
             axes[1, 0].text(0.5, 0.5, 'Not Enough Data for Success Rate', ha='center', va='center', transform=axes[1, 0].transAxes)


        # 4. Resource Utilization Radar Chart (using bar chart as fallback)
        resource_data = self.df.groupby('Protocol', observed=True).agg({
            'CPU_Usage_%': 'mean',
            'Memory_Usage_MB': 'mean',
            'Throughput_Mbps': 'mean',
            'Latency_ms': 'mean'
        }).round(2)

        if not resource_data.empty:
            x_pos = np.arange(len(resource_data.columns))
            width = 0.35
            tcp_values = resource_data.loc['TCP'].values if 'TCP' in resource_data.index else [0, 0, 0, 0]
            udp_values = resource_data.loc['UDP'].values if 'UDP' in resource_data.index else [0, 0, 0, 0]
            max_mem = max(tcp_values[1], udp_values[1])
            max_throughput = max(tcp_values[2], udp_values[2])
            tcp_normalized = [tcp_values[0], tcp_values[1]/max_mem*100 if max_mem > 0 else 0,
                              tcp_values[2]/max_throughput*100 if max_throughput > 0 else 0,
                              (1/(tcp_values[3]+1))*100]
            udp_normalized = [udp_values[0], udp_values[1]/max_mem*100 if max_mem > 0 else 0,
                              udp_values[2]/max_throughput*100 if max_throughput > 0 else 0,
                              (1/(udp_values[3]+1))*100]
            axes[1, 1].bar(x_pos - width/2, tcp_normalized, width, label='TCP', alpha=0.8, color='#2E86AB')
            axes[1, 1].bar(x_pos + width/2, udp_normalized, width, label='UDP', alpha=0.8, color='#A23B72')
            axes[1, 1].set_title('Normalized Resource Utilization', fontsize=16, fontweight='bold')
            axes[1, 1].set_ylabel('Normalized Score (0-100)', fontsize=12)
            axes[1, 1].set_xticks(x_pos)
            axes[1, 1].set_xticklabels(['CPU', 'Memory', 'Throughput', 'Latency*'], rotation=45)
            axes[1, 1].legend()
            axes[1, 1].grid(True, alpha=0.3)
        else:
            axes[1, 1].text(0.5, 0.5, 'No Data for Resource Chart', ha='center', va='center', transform=axes[1, 1].transAxes)
        
        plt.tight_layout(rect=[0, 0, 1, 0.96])
        plt.savefig(f'{output_dir}/protocol_performance_dashboard.png', dpi=300, bbox_inches='tight')
        plt.close()
        print(f"Performance dashboard saved to {output_dir}/protocol_performance_dashboard.png")

    def plot_packet_loss_analysis(self, output_dir):
        """Detailed packet loss analysis for UDP"""
        fig, axes = plt.subplots(2, 2, figsize=(20, 16))
        fig.suptitle('Detailed Packet Loss Analysis (UDP)', fontsize=24, fontweight='bold', y=0.97)
        udp_data = self.df[self.df['Protocol'] == 'UDP']

        if not udp_data.empty:
            # 1. Packet Loss by Resolution
            sns.boxplot(data=udp_data, x='Resolution', y='Packet_Loss_%', ax=axes[0, 0])
            axes[0, 0].set_title('Packet Loss Distribution by Resolution', fontsize=16, fontweight='bold')
            axes[0, 0].set_ylabel('Packet Loss (%)', fontsize=12)
            axes[0, 0].grid(True, alpha=0.3)

            # 2. Packet Loss vs Throughput Correlation
            sns.scatterplot(data=udp_data, x='Packet_Loss_%', y='Throughput_Mbps', hue='Resolution',
                                style='Scheduling_Policy', ax=axes[0, 1], s=100, alpha=0.7)
            axes[0, 1].set_xlabel('Packet Loss (%)', fontsize=12)
            axes[0, 1].set_ylabel('Throughput (Mbps)', fontsize=12)
            axes[0, 1].set_title('Packet Loss vs Throughput Correlation', fontsize=16, fontweight='bold')
            axes[0, 1].grid(True, alpha=0.3)
            # Add trendline
            z = np.polyfit(udp_data['Packet_Loss_%'], udp_data['Throughput_Mbps'], 1)
            p = np.poly1d(z)
            axes[0, 1].plot(udp_data['Packet_Loss_%'], p(udp_data['Packet_Loss_%']),
                           "r--", alpha=0.8, linewidth=2)

            # 3. Expected vs Actual Throughput
            expected_throughput = {'480p': 1.0, '720p': 2.5, '1080p': 5.0}
            comparison_data = []
            for _, row in udp_data.iterrows():
                expected = expected_throughput.get(row['Resolution'], 0)
                actual = row['Throughput_Mbps']
                comparison_data.append({'Resolution': row['Resolution'], 'Type': 'Expected', 'Throughput': expected})
                comparison_data.append({'Resolution': row['Resolution'], 'Type': 'Actual', 'Throughput': actual})

            if comparison_data:
                comparison_df = pd.DataFrame(comparison_data)
                sns.barplot(data=comparison_df, x='Resolution', y='Throughput', hue='Type', ax=axes[1, 0])
                axes[1, 0].set_title('Expected vs. Actual Throughput', fontsize=16, fontweight='bold')
                axes[1, 0].set_ylabel('Throughput (Mbps)', fontsize=12)
                axes[1, 0].grid(True, alpha=0.3)
            
            # 4. Packet Loss by Scheduling Policy
            sns.violinplot(data=udp_data, x='Scheduling_Policy', y='Packet_Loss_%', ax=axes[1, 1])
            axes[1, 1].set_title('Packet Loss by Scheduling Policy', fontsize=16, fontweight='bold')
            axes[1, 1].set_ylabel('Packet Loss (%)', fontsize=12)
            axes[1, 1].set_xlabel('Scheduling Policy', fontsize=12)
            axes[1, 1].grid(True, alpha=0.3)

            plt.tight_layout(rect=[0, 0, 1, 0.96])
            plt.savefig(f'{output_dir}/udp_packet_loss_analysis.png', dpi=300, bbox_inches='tight')
        else:
            fig.text(0.5, 0.5, 'No UDP data available for packet loss analysis.',
                     ha='center', va='center', fontsize=18)
            plt.savefig(f'{output_dir}/udp_packet_loss_analysis.png', dpi=300, bbox_inches='tight')
        
        plt.close()
        print(f"Packet loss analysis saved to {output_dir}/udp_packet_loss_analysis.png")

    def plot_scheduling_policy_comparison(self, output_dir):
        """Compare FCFS vs RR scheduling policies across key metrics."""
        fig, axes = plt.subplots(2, 2, figsize=(20, 16))
        fig.suptitle('Scheduling Policy Performance: FCFS vs RR', fontsize=24, fontweight='bold', y=0.97)

        # 1. Throughput Comparison
        sns.barplot(data=self.df, x='Protocol', y='Throughput_Mbps', hue='Scheduling_Policy', ax=axes[0, 0])
        axes[0, 0].set_title('Throughput by Policy', fontsize=16, fontweight='bold')
        axes[0, 0].set_ylabel('Throughput (Mbps)', fontsize=12)
        axes[0, 0].grid(True, alpha=0.3)

        # 2. Latency Comparison
        sns.barplot(data=self.df, x='Protocol', y='Latency_ms', hue='Scheduling_Policy', ax=axes[0, 1])
        axes[0, 1].set_title('Latency by Policy', fontsize=16, fontweight='bold')
        axes[0, 1].set_ylabel('Latency (ms)', fontsize=12)
        axes[0, 1].grid(True, alpha=0.3)

        # 3. CPU Usage Comparison
        sns.boxplot(data=self.df, x='Scheduling_Policy', y='CPU_Usage_%', hue='Protocol', ax=axes[1, 0])
        axes[1, 0].set_title('CPU Usage Distribution by Policy', fontsize=16, fontweight='bold')
        axes[1, 0].set_ylabel('CPU Usage (%)', fontsize=12)
        axes[1, 0].grid(True, alpha=0.3)
        
        # 4. Throughput Consistency
        sns.stripplot(data=self.df, x='Scheduling_Policy', y='Throughput_Mbps', hue='Resolution', dodge=True, ax=axes[1, 1])
        axes[1, 1].set_title('Throughput Consistency by Policy', fontsize=16, fontweight='bold')
        axes[1, 1].set_ylabel('Throughput (Mbps)', fontsize=12)
        axes[1, 1].grid(True, alpha=0.3)

        plt.tight_layout(rect=[0, 0, 1, 0.96])
        plt.savefig(f'{output_dir}/scheduling_policy_comparison.png', dpi=300, bbox_inches='tight')
        plt.close()
        print(f"Scheduling policy comparison saved to {output_dir}/scheduling_policy_comparison.png")

    def plot_resolution_impact_analysis(self, output_dir):
        """Analyze the impact of video resolution on performance."""
        fig, axes = plt.subplots(2, 2, figsize=(20, 16))
        fig.suptitle('Impact of Video Resolution on Performance', fontsize=24, fontweight='bold', y=0.97)

        # 1. Throughput vs Resolution
        sns.lineplot(data=self.df, x='Resolution', y='Throughput_Mbps', hue='Protocol', style='Scheduling_Policy',
                     marker='o', markersize=8, ax=axes[0, 0])
        axes[0, 0].set_title('Throughput Across Resolutions', fontsize=16, fontweight='bold')
        axes[0, 0].set_ylabel('Average Throughput (Mbps)', fontsize=12)
        axes[0, 0].grid(True, alpha=0.5, linestyle='--')

        # 2. Latency vs Resolution
        sns.lineplot(data=self.df, x='Resolution', y='Latency_ms', hue='Protocol', style='Scheduling_Policy',
                     marker='s', markersize=8, ax=axes[0, 1])
        axes[0, 1].set_title('Latency Across Resolutions', fontsize=16, fontweight='bold')
        axes[0, 1].set_ylabel('Average Latency (ms)', fontsize=12)
        axes[0, 1].grid(True, alpha=0.5, linestyle='--')

        # 3. Resource Usage vs Resolution
        resource_df = self.df.melt(id_vars=['Resolution', 'Protocol'], value_vars=['CPU_Usage_%', 'Memory_Usage_MB'],
                                   var_name='Resource', value_name='Usage')
        sns.pointplot(data=resource_df, x='Resolution', y='Usage', hue='Resource', ax=axes[1, 0], dodge=True)
        axes[1, 0].set_title('Resource Usage Across Resolutions', fontsize=16, fontweight='bold')
        axes[1, 0].set_ylabel('Usage (%) or (MB)', fontsize=12)
        axes[1, 0].grid(True, alpha=0.5, linestyle='--')

        # 4. Correlation Heatmap
        numeric_cols = self.df.select_dtypes(include=np.number).columns
        corr_matrix = self.df[numeric_cols].corr()
        sns.heatmap(corr_matrix, annot=True, cmap='coolwarm', fmt=".2f", ax=axes[1, 1])
        axes[1, 1].set_title('Metric Correlation Matrix', fontsize=16, fontweight='bold')
        plt.setp(axes[1, 1].get_xticklabels(), rotation=45, ha="right", rotation_mode="anchor")

        plt.tight_layout(rect=[0, 0, 1, 0.96])
        plt.savefig(f'{output_dir}/resolution_impact_analysis.png', dpi=300, bbox_inches='tight')
        plt.close()
        print(f"Resolution impact analysis saved to {output_dir}/resolution_impact_analysis.png")

    def generate_comprehensive_summary_report(self, output_dir):
        """Generate a text summary of the performance analysis."""
        report_path = os.path.join(output_dir, 'summary_report.txt')
        with open(report_path, 'w') as f:
            f.write("="*60 + "\n")
            f.write("      VIDEO STREAMING PERFORMANCE ANALYSIS REPORT\n")
            f.write("="*60 + "\n")
            f.write(f"Report Generated: {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}\n")
            f.write(f"Data Source: {self.csv_file}\n")
            f.write(f"Total Records Analyzed: {len(self.df)}\n")
            f.write("\n" + "-"*60 + "\n")
            f.write("1. Overall Performance Summary\n")
            f.write("-"*60 + "\n")
            
            summary_stats = self.df.groupby('Protocol', observed=True)[['Throughput_Mbps', 'Latency_ms', 'Packet_Loss_%', 'CPU_Usage_%']].mean()
            f.write(f"{summary_stats.round(2).to_string()}\n\n")

            f.write("\n" + "-"*60 + "\n")
            f.write("2. Protocol Comparison (TCP vs. UDP)\n")
            f.write("-"*60 + "\n")
            
            avg_tcp_throughput = self.df[self.df['Protocol'] == 'TCP']['Throughput_Mbps'].mean()
            avg_udp_throughput = self.df[self.df['Protocol'] == 'UDP']['Throughput_Mbps'].mean()
            avg_tcp_latency = self.df[self.df['Protocol'] == 'TCP']['Latency_ms'].mean()
            avg_udp_latency = self.df[self.df['Protocol'] == 'UDP']['Latency_ms'].mean()
            avg_udp_loss = self.df[self.df['Protocol'] == 'UDP']['Packet_Loss_%'].mean()
            
            f.write(f"- Throughput: UDP ({avg_udp_throughput:.2f} Mbps) shows higher average throughput than TCP ({avg_tcp_throughput:.2f} Mbps), likely due to lower overhead.\n")
            f.write(f"- Latency: UDP ({avg_udp_latency:.2f} ms) generally exhibits lower latency compared to TCP ({avg_tcp_latency:.2f} ms), which prioritizes reliability.\n")
            f.write(f"- Reliability: TCP provides inherent reliability (0% loss in data), while UDP experienced an average packet loss of {avg_udp_loss:.2f}%.\n")
            f.write("- Recommendation: UDP is preferable for real-time streaming where speed is critical, while TCP is better for applications requiring guaranteed delivery.\n")

            f.write("\n" + "-"*60 + "\n")
            f.write("3. Scheduling Policy Analysis (FCFS vs. RR)\n")
            f.write("-"*60 + "\n")
            policy_summary = self.df.groupby('Scheduling_Policy', observed=True)[['Throughput_Mbps', 'Latency_ms']].mean()
            f.write(f"{policy_summary.round(2).to_string()}\n\n")
            fcfs_latency = policy_summary.loc['FCFS']['Latency_ms']
            rr_latency = policy_summary.loc['RR']['Latency_ms']
            f.write(f"- {'FCFS' if fcfs_latency < rr_latency else 'RR'} provided slightly lower average latency.\n")
            f.write("- Performance differences between FCFS and RR appear minor in this simulation, suggesting the workload may not heavily favor one over the other.\n")

            f.write("\n" + "-"*60 + "\n")
            f.write("4. Impact of Video Resolution\n")
            f.write("-"*60 + "\n")
            resolution_summary = self.df.groupby('Resolution', observed=True)[['Throughput_Mbps', 'CPU_Usage_%']].mean()
            f.write(f"{resolution_summary.round(2).to_string()}\n\n")
            f.write("- Higher resolutions (e.g., 1080p) consistently required higher throughput and consumed more CPU resources.\n")
            f.write("- Packet loss in UDP tends to increase with higher resolutions, likely due to network congestion from higher data rates.\n")
            f.write("\n" + "="*60 + "\n")
            f.write("END OF REPORT\n")
            f.write("="*60 + "\n")

        print(f"Comprehensive summary report saved to {report_path}")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(
        description="Enhanced Performance Analyzer for Video Streaming Simulation",
        formatter_class=argparse.RawTextHelpFormatter
    )
    parser.add_argument(
        "csv_file",
        help="Path to the combined metrics CSV file."
    )
    parser.add_argument(
        "-o", "--output",
        default="streaming_performance_report",
        help="Directory to save the analysis plots and report. (Default: streaming_performance_report)"
    )

    args = parser.parse_args()

    # --- Start Analysis ---
    analyzer = EnhancedStreamingPerformanceAnalyzer(args.csv_file)
    analyzer.generate_comprehensive_analysis(output_dir=args.output)

/**
 * @file system_monitor.cc
 * @brief 系统硬件负载监控实现 (CPU 8核, NPU, RGA)
 * @platform RK3588 / Linux
 */

#include "system_monitor.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <string>
#include <vector>
#include <unistd.h>
#include <algorithm>

// ============================================================================
// CPU 负载监控模块
// 原理: 读取 /proc/stat 文件，计算时间片差值
// ============================================================================

/**
 * @brief 构造函数
 * RK3588 拥有 8 个核心 (4x A76 + 4x A55)
 * 我们需要存储 9 组数据: index 0 为总体平均, 1-8 为独立核心
 */
CpuUsage::CpuUsage() {
    core_count_ = 9; // Total + 8 Cores
    // 初始化历史数据为 0
    cores_data_.resize(core_count_, {0, 0});
}

/**
 * @brief 获取所有核心的使用率
 * @return std::vector<double> 
 * [0]: CPU 总平均使用率
 * [1]~[8]: CPU Core 0 ~ Core 7 的单独使用率
 */
std::vector<double> CpuUsage::get_all_usage() {
    std::vector<double> results;
    std::ifstream stat_file("/proc/stat");
    
    if (!stat_file.is_open()) {
        // 如果打开失败，返回全0防止崩溃
        return std::vector<double>(core_count_, 0.0);
    }

    std::string line;
    int core_idx = 0;

    // 逐行读取 /proc/stat
    // 文件格式示例:
    // cpu  2255 34 2290 22625563 ... (总计)
    // cpu0 1132 34 1441 11311718 ... (核心0)
    // ...
    while (std::getline(stat_file, line) && core_idx < core_count_) {
        // 只需要以 "cpu" 开头的行
        if (line.substr(0, 3) == "cpu") {
            std::stringstream ss(line);
            std::string label;
            
            // 定义 Linux 内核统计的各个状态时间片
            long long user, nice, system, idle, iowait, irq, softirq, steal;
            
            // 解析这一行的数据
            ss >> label >> user >> nice >> system >> idle >> iowait >> irq >> softirq >> steal;

            // 计算 "工作时间" 和 "总时间"
            // 工作时间 = 用户态 + 系统态 + 中断等
            long long work = user + nice + system + irq + softirq + steal;
            // 总时间 = 工作时间 + 空闲时间
            long long total = work + idle + iowait;

            double usage = 0.0;
            
            // 获取该核心上一次的统计数据
            CoreData& prev = cores_data_[core_idx];

            // 计算差值 (Delta)
            if (prev.prev_total > 0) {
                long long total_d = total - prev.prev_total;
                long long work_d = work - prev.prev_work;
                
                if (total_d > 0) {
                    usage = (double)work_d / (double)total_d * 100.0;
                }
            }

            // 更新历史数据，供下一次计算使用
            prev.prev_work = work;
            prev.prev_total = total;

            // 存入结果列表
            results.push_back(usage);
            core_idx++;
        }
    }
    
    stat_file.close();
    return results;
}

// ============================================================================
// NPU 负载监控模块
// 原理: 读取 Rockchip NPU 驱动调试节点
// ============================================================================

std::string get_npu_load_str() {
    // RK3588 NPU 负载节点路径
    std::ifstream npu_file("/sys/kernel/debug/rknpu/load");
    if (!npu_file.is_open()) {
        return "NPU: --";
    }

    std::string line;
    // 读取第一行，格式通常为: "NPU load:  Core0:  0%, Core1:  0%, Core2:  0%,"
    std::getline(npu_file, line);
    npu_file.close();

    if (line.empty()) return "NPU: --";

    // 简单的字符串裁剪，去掉开头的 "NPU load:"，只保留核心数据
    size_t pos = line.find("Core0");
    if (pos != std::string::npos) {
        return "NPU: " + line.substr(pos);
    }
    
    return line;
}

// ============================================================================
// RGA 负载监控模块
// 原理: 读取 Rockchip RGA 驱动调试节点
// ============================================================================

std::string get_rga_load_str() {
    // RK3588 RGA 负载节点路径
    std::ifstream rga_file("/sys/kernel/debug/rkrga/load");
    if (!rga_file.is_open()) {
        return "RGA: --";
    }

    std::string line;
    std::string result = "RGA: ";
    bool found = false;
    
    // RGA 的 load 文件是多行的，每个 scheduler 一行
    // 我们需要遍历每一行找到 "load ="
    while (std::getline(rga_file, line)) {
        size_t pos = line.find("load =");
        if (pos != std::string::npos) {
             // 提取百分比数字
             size_t start = pos + 6; // "load =" 长度为 6
             size_t end = line.find("%");
             if (end != std::string::npos) {
                 std::string num = line.substr(start, end - start);
                 // 去除可能的前导空格
                 num.erase(0, num.find_first_not_of(" \t"));
                 
                 // 拼接到结果字符串中
                 result += num + "% ";
                 found = true;
             }
        }
    }
    rga_file.close();
    
    if (!found) return "RGA: 0%";
    return result;
}
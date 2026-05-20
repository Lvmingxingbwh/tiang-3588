#ifndef _SYSTEM_MONITOR_H_
#define _SYSTEM_MONITOR_H_

#include <vector>
#include <string>

class CpuUsage {
public:
    CpuUsage();
    // 更新并计算所有核心的使用率
    // 返回值: vector<double>，第0个是平均值，后续是 cpu0, cpu1...
    std::vector<double> get_all_usage();

private:
    struct CoreData {
        long long prev_work;
        long long prev_total;
    };
    std::vector<CoreData> cores_data_;
    int core_count_;
};

std::string get_npu_load_str();
std::string get_rga_load_str();

#endif
# 🚀 ATK-3: 智慧工地多路视觉安全监测系统（RK3588 边缘端部署）

![Platform](https://img.shields.io/badge/Platform-RK3588-blue) ![Language](https://img.shields.io/badge/Language-C%2B%2B11-orange) ![License](https://img.shields.io/badge/License-MIT-green)

> **专为智慧工地外墙吊篮场景打造的边缘端全硬件加速、零拷贝 (Zero-Copy) 实时检测框架**

本项目（ATK-3）是在 RK3588 平台上实现的高性能 AI 视觉监测边缘端部署架构。通过引入 **DRM 显存管理**、**RGA 硬件加速** 和 **SafeQueue 线程安全解耦机制**，彻底解决了多路高并发视频流下的 CPU 高占用与卡顿丢帧问题。单路 1080P 推理的 CPU 占用率控制在极低水平。

同时，系统深度结合建筑施工业务逻辑，支持 YOLOv5/YOLOv8 模型的高效推理，为工地安全施工保驾护航。

---

## ✨ 核心业务场景 (Business Features)

系统部署于外墙吊篮设备，通过双路/多路固定摄像头，全天候并发处理多种工程安全质量任务：
- 👷‍♂️ **人员 PPE 检测**：智能识别吊篮内作业人员是否规范穿戴安全帽、反光衣等个人防护装备。
- 🧱 **外墙质量巡检**：利用目标检测与空间包含逻辑，实时评估保温砖的锚钉打设是否合规（锚钉缺失/漏打告警）。
- 📏 **抹浆合规评估**：支持利用实例分割模型准确勾勒与评估保温砖抹浆面积。

## ⚡ 核心技术特性 (Technical Highlights)

### 🔥 极致底层性能 (Performance)
- **零拷贝流转 (Zero-Copy)**：摒弃传统 CPU 内存拷贝，调用硬件 RGA（2D 图形引擎）与 Linux DRM（直接渲染管理器）子系统，打通物理内存级别的视频流转。
- **全链路硬件加速**：
  - 🧩 **VPU**: 视频硬解码。
  - 🎨 **RGA**: 图像极速缩放、格式转换 (NV12 -> RGB/BGRA)。
  - 🧠 **NPU**: RKNN INT8 量化模型的高效异步推理。

### 🔄 高并发架构 (Concurrency)
- **SafeQueue 多线程解耦**：基于互斥锁 (`std::mutex`) 与条件变量自行封装线程安全队列，实现视频流持续采集与 NPU 异步推理模块的彻底分离，无惧复杂环境下的并发性能瓶颈。

### 🌐 端云协同运维 (IoT & Cloud - 规划/演进中)
- **MQTT 告警上云**：配合 4G 通信模组，实现高价值结构化告警数据的云端实时同步。
- **反向 SSH 隧道**：打通内网穿透机制，实现无公网 IP 边缘设备的远程日志监控与 OTA 固件热更新。

---

## 🚦 快速开始 (Quick Start)

### 1. 环境依赖
确保开发板已安装必要的开发库：
```bash
sudo apt-get update
sudo apt-get install libdrm-dev
```

### 2. 编译项目
在基于 Buildroot 或 Ubuntu 交叉编译工具链的环境下执行：
```bash
cd cpp
./build.sh
```

### 3. 运行体验
使用内置的自动化脚本运行系统：
```bash
# 默认参数运行
sudo ./run_demo.sh

# 自定义模型与流地址
sudo ./run_demo.sh ./model/yolov5.rknn "rtsp://admin:123456@192.168.1.100/stream0"
```
*💡 提示: 退出程序后，脚本会自动恢复桌面环境，并在终端打印实时资源仪表盘。*

---

## 📂 核心代码目录结构

```text
atk-3/
├── cpp/
│   ├── main.cc             # 业务主控、多路并发调度、后处理空间关联逻辑
│   ├── utils/
│   │   ├── drm_manager.cc  # 🌟 DRM 零拷贝显示管理
│   │   ├── image_utils.c   # RGA 硬件加速封装
│   │   ├── system_monitor.cc # 系统资源与 FPS 监控模块
│   │   └── cv_helper.cc    # OpenCV 图像工具
│   ├── rknpu2/             # NPU RKNN C API 推理接口
│   └── build.sh            # 自动化编译脚本
├── model/                  # .rknn 模型与配置 (Client Provided)
└── README.md               # 项目主文档
```

---
🤝 感谢关注！如果您对边缘计算和 Linux C++ 感兴趣，欢迎探讨交流。🚀
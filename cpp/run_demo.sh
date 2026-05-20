#!/bin/bash

# ================= 配置区域 =================
# 默认参数 (相对 install 目录的路径)
DEFAULT_MODEL="./model/yolov5.rknn"
DEFAULT_RTSP="rtsp://admin:123456@192.168.10.123/stream0"

# 程序名称
APP_NAME="./rknn_yolov5_demo"
# ===========================================

if [ "$EUID" -ne 0 ]; then 
  echo "❌ 错误: 请使用 sudo 运行此脚本！"
  exit 1
fi

# 1. 关键修复：进入 install 目录
# 这样程序才能正确加载 ./model/ 下的模型文件
WORK_DIR="$(dirname "$0")/install"
if [ ! -d "$WORK_DIR" ]; then
    echo "❌ 错误: 找不到 install 目录，请先运行 ./build.sh 编译！"
    exit 1
fi
cd "$WORK_DIR"

# 检测桌面服务
DETECTED_DM=""
DM_LIST=("lightdm" "gdm3" "gdm" "sddm")
for dm in "${DM_LIST[@]}"; do
    if systemctl is-active --quiet "$dm"; then
        DETECTED_DM="$dm"
        echo "✅ 检测到桌面服务: $DETECTED_DM"
        break
    fi
done

function cleanup() {
    echo ""
    echo "🛑 程序结束"
    if [ ! -z "$DETECTED_DM" ]; then
        echo "🔄 正在恢复桌面环境 ($DETECTED_DM)..."
        systemctl start "$DETECTED_DM"
    fi
    echo "👋 再见！"
    exit
}
trap cleanup SIGINT

# 准备参数
if [ $# -eq 0 ]; then
    ARGS="$DEFAULT_MODEL $DEFAULT_RTSP"
else
    ARGS="$@"
fi

# 关闭桌面
if [ ! -z "$DETECTED_DM" ]; then
    echo "🔒 正在关闭桌面以释放 DRM 资源..."
    systemctl stop "$DETECTED_DM"
    # 【修改】增加等待时间，防止桌面还没退完程序就抢显存
    echo "⏳ 等待资源释放 (3秒)..."
    sleep 3 
fi

# 启动
echo "🚀 启动检测程序..."
echo "----------------------------------------"
# 检查文件是否存在
if [ ! -f "$APP_NAME" ]; then
    echo "❌ 找不到可执行文件: $APP_NAME"
    cleanup
fi

$APP_NAME $ARGS

cleanup
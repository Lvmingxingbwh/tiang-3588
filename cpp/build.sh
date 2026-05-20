#!/bin/bash

set -e  # 遇到错误立即停止

# 定义目录变量
BUILD_DIR="build"
INSTALL_DIR="../install"

# 1. 如果想彻底重编，先清理 build 目录 (可选)
# 如果你想增量编译（只编修改过的），注释掉下面这一行 rm
echo "正在清理旧的构建文件..."
rm -rf $BUILD_DIR

# 2. 创建并进入构建目录
mkdir -p $BUILD_DIR
cd $BUILD_DIR

# 3. 自动执行 cmake 配置 (把那句长命令写在这)
echo "正在配置 CMake..."
cmake -DCMAKE_INSTALL_PREFIX=$INSTALL_DIR ..

# 4. 开始多线程编译
echo "正在编译..."
make -j4

# 5. 安装
echo "正在安装..."
make install

echo "=================================="
echo "构建完成！程序已安装到: install/"
echo "=================================="

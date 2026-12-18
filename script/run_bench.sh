#!/bin/bash

# 遇到錯誤立刻停止腳本
set -e

# 讀取參數，若無則使用預設值
THRESHOLD=${1:-15}
THREADS=${2:-1}

# 建立儲存結果的資料夾與檔名 (包含時間戳與參數)
TIMESTAMP=$(LC_TIME=en_US date +"%Y%m%d_%H%M%S")
LOG_DIR="benchmark_logs"
mkdir -p ${LOG_DIR}
LOG_FILE="${LOG_DIR}/bench_T${THREADS}_S${THRESHOLD}_${TIMESTAMP}.log"

echo "==================================================" | tee -a ${LOG_FILE}
echo " Starting Benchmark" | tee -a ${LOG_FILE}
echo " THREADS: ${THREADS} | STUCK_BOARD_THRESHOLD: ${THRESHOLD}" | tee -a ${LOG_FILE}
echo " Time: $(date)" | tee -a ${LOG_FILE}
echo "==================================================" | tee -a ${LOG_FILE}

# 1. 執行 CMake 配置
echo "[1/3] Configuring CMake..." | tee -a ${LOG_FILE}
cmake -S . -B build -G Ninja \
  -DTEST_VERBOSE=ON \
  -DBUILD_BOARD_VISION=OFF \
  -DBUILD_SERVER_MAIN=OFF \
  -DBUILD_ALPHAZERO=OFF \
  -DBUILD_QT_STANDALONE1=false \
  -DSTUCK_BOARD_THRESHOLD=${THRESHOLD} \
  -DNUM_THREADS=${THREADS}

# 2. 執行編譯
echo "[2/3] Building Project..." | tee -a ${LOG_FILE}
cmake --build build

# 3. 執行主程式與測試並記錄輸出
echo "[3/3] Running tests and main engine..." | tee -a ${LOG_FILE}

./build/bin/main 2>&1 | tee -a ${LOG_FILE}

echo "==================================================" | tee -a ${LOG_FILE}
echo " Benchmark finished. Results saved to: ${LOG_FILE}"

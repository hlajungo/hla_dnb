#!/bin/bash
set -e

THREADS=1
THRESHOLD=9999
LOG_DIR="ablation_logs"
mkdir -p ${LOG_DIR}
TIMESTAMP=$(LC_TIME=en_US date +"%Y%m%d_%H%M%S")

echo "=================================================="
echo " Starting Ablation Study (關燈測試) - 1 Thread"
echo "=================================================="

# 所有的測試開關陣列
FLAGS=(
  "ENABLE_SUBBOARD_ISO"
  "ENABLE_TT_MOVE_ORDERING"
  "ENABLE_DEG3012_ORDERING"
  "ENABLE_SPIRAL_ORDERING"
  "ENABLE_STUCKBOARD_CUTOFF"
  "ENABLE_STUCKBOARD_MOVE_FILTERING"
  "ENABLE_TT_CUTOFF"
  "ENABLE_TT"
)



# 執行測試的函數
run_test() {
    local TEST_NAME=$1
    local CMD_ARGS=$2
    local LOG_FILE="${LOG_DIR}/ablation_${TEST_NAME}_${TIMESTAMP}.log"

    echo ">>> Running: ${TEST_NAME} ..."
    echo $CMD_ARGS
    
    # 執行 CMake 配置 (把收到的開關參數傳進去)
    cmake -S . -B build -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
        -DNUM_THREADS=${THREADS} \
        -DSTUCK_BOARD_THRESHOLD=${THRESHOLD} \
        -DTEST_VERBOSE=OFF \
        ${CMD_ARGS} > /dev/null

    # 編譯
    cmake --build build > /dev/null

    # 執行主程式並記錄結果
    ./build/bin/main > ${LOG_FILE} 2>&1
    
    # 抓取耗時與節點數，直接印在終端機給你快速看
    local TIME=$(grep "Time Elapsed" ${LOG_FILE} | awk -F ':' '{print $2}' | xargs)
    local NODES=$(grep "Visited Nodes" ${LOG_FILE} | awk -F ':' '{print $2}' | xargs)
    echo "    -> Time: ${TIME} | Nodes: ${NODES}"
    echo "--------------------------------------------------"
}

STUCKBOARD_OFF_ARGS="-DENABLE_SUBBOARD_ISO=true \
-DENABLE_TT_MOVE_ORDERING=true \
-DENABLE_DEG3012_ORDERING=true \
-DENABLE_SPIRAL_ORDERING=true \
-DENABLE_STUCKBOARD_CUTOFF=false \
-DENABLE_STUCKBOARD_MOVE_FILTERING=false \
-DENABLE_TT_CUTOFF=true \
-DENABLE_TT=true"

# 消除換行符號造成的空白問題
STUCKBOARD_OFF_ARGS=$(echo $STUCKBOARD_OFF_ARGS | tr -d '\n')

run_test "NO_STUCKBOARD_ALL" "${STUCKBOARD_OFF_ARGS}"

return


# 1. 執行對照組 (Baseline - 全開)
# 確保所有變數都設定為 true
BASELINE_ARGS=""
for f in "${FLAGS[@]}"; do
    BASELINE_ARGS="${BASELINE_ARGS} -D${f}=true"
done


run_test "00_BASELINE_ALL_ON" "${BASELINE_ARGS}"

# 2. 逐一關燈測試 (每次只將一個變數設為 false，其他為 true)
for i in "${!FLAGS[@]}"; do
    TARGET_FLAG=${FLAGS[$i]}
    
    # 組合當前測試的 CMake 參數
    CURRENT_ARGS=""
    for f in "${FLAGS[@]}"; do
        if [ "$f" == "$TARGET_FLAG" ]; then
            CURRENT_ARGS="${CURRENT_ARGS} -D${f}=false"
        else
            CURRENT_ARGS="${CURRENT_ARGS} -D${f}=true"
        fi
    done
    
    # 執行編譯與測試，命名為 01_NO_TT, 02_NO_TT_CUTOFF 等
    TEST_IDX=$(printf "%02d" $((i + 1)))
    run_test "${TEST_IDX}_NO_${TARGET_FLAG}" "${CURRENT_ARGS}"
done

echo "Ablation Study Completed! Logs saved to ${LOG_DIR}/"

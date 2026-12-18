# python/config.py
import os

# ==========================================
# 系統路徑設定
# ==========================================
# 自動推導 build 目錄的位置，確保 train.py 能找到 .so 檔
PROJECT_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SO_PATH = os.path.join(PROJECT_ROOT, "build", "alphazero")

# ==========================================
# 遊戲與神經網路超參數
# ==========================================
BOARD_W = 5
BOARD_H = 5
NUM_EDGES = 60           # 5x5 點格棋的總邊數
INPUT_FEATURES = 60      # 輸入神經網路的特徵維度 (目前僅使用邊線狀態)
HIDDEN_DIM = 256         # 神經網路隱藏層大小

# ==========================================
# AlphaZero 訓練超參數
# ==========================================
# 自我對弈 (Self-Play)
NUM_EPOCHS = 5          # 總共要進行幾次大循環
GAMES_PER_EPOCH = 256    # 每次 C++ 要跑幾局
MCTS_THREADS = 256         # 控制 C++ 的平行度與 GPU 推論的 Batch Size
MCTS_SIMS = 400          # MCTS 每次走步的模擬次數
MCTS_PUCT = 1.414        # MCTS 探索常數
BUFFER_CAPACITY = 200000 # Replay Buffer 最大容量
MCTS_VIRTUAL_LOSS = 3.0  # 虛擬損失常數

# 模型訓練 (Training)
BATCH_SIZE = 128
LEARNING_RATE = 1e-3
WEIGHT_DECAY = 1e-4
TRAIN_STEPS = 100        # 每個 Epoch 從 Buffer 抽樣訓練幾次
DEVICE = "cuda"          # "cuda" 或 "cpu"

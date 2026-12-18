# python/train.py
import shutil
import sys
import os
import time
import torch
import torch.nn.functional as F
from torch.utils.data import DataLoader, RandomSampler
import config

# 動態載入 C++ 模組
sys.path.append(config.SO_PATH)
try:
  import alphazero_core
except ImportError:
  print(f"無法在 {config.SO_PATH} 找到 C++ 模組。請確認是否已編譯 .so 檔。")
  sys.exit(1)

from network import AlphaZeroNet
from dataset import AlphaZeroDataset

def main():
  print(f"初始化 AlphaZero 引擎 (使用裝置: {config.DEVICE})")

  model = AlphaZeroNet().to(config.DEVICE)
  optimizer = torch.optim.Adam(
      model.parameters(),
      lr=config.LEARNING_RATE,
      weight_decay=config.WEIGHT_DECAY
      )

  # 若無 best.onnx，先將初始化的隨機權重匯出，供 C++ 啟動使用
  if not os.path.exists("best.onnx"):
    model.eval()
    dummy_input = torch.zeros(1, config.INPUT_FEATURES, device=config.DEVICE)
    torch.onnx.export(
        model, dummy_input, "best.onnx",
        input_names=["input_state"],
        output_names=["policy_logits", "value"],
        opset_version=18,
        dynamic_axes={
          "input_state": {0: "batch_size"},
          "policy_logits": {0: "batch_size"},
          "value": {0: "batch_size"}
          }
        )

  # 初始化 C++ 神經網路實體與 ReplayBuffer
  onnx_net = alphazero_core.OnnxNetwork("best.onnx")
  buffer = alphazero_core.ReplayBuffer(capacity=config.BUFFER_CAPACITY)

  best_loss = float('inf')

  # 開始大循環
  for epoch in range(1, config.NUM_EPOCHS + 1):
    print(f"\n{'='*40}")
    print(f"Epoch {epoch}/{config.NUM_EPOCHS}")
    print(f"{'='*40}")

    epoch_start_time = time.time()

    # ----------------------------------------------------
    # 階段 1：自我對弈 (Self-Play)
    # ----------------------------------------------------
    t0 = time.time()
    print(f"[1/4] C++ 正在進行 {config.GAMES_PER_EPOCH} 局自我對弈...")

    buffer.run_self_play_parallel(
        num_games=config.GAMES_PER_EPOCH,
        nn=onnx_net,
        puct=config.MCTS_PUCT,
        sims=config.MCTS_SIMS,
        threads=config.MCTS_THREADS
        )

    t1 = time.time()
    print(f"      -> 完成！耗時: {t1 - t0:.2f} 秒")

    # ----------------------------------------------------
    # 階段 2：資料準備 (Data Preparation)
    # ----------------------------------------------------
    print(f"[2/4] Python 讀取 Buffer (目前資料量: {buffer.size()} 步)")

    raw_data = buffer.get_buffer()
    dataset = AlphaZeroDataset(raw_data)

    # 使用 RandomSampler 隨機抽取資料來訓練
    num_samples_needed = config.BATCH_SIZE * config.TRAIN_STEPS
    sampler = RandomSampler(
        dataset, 
        replacement=(len(dataset) < num_samples_needed), 
        num_samples=num_samples_needed
        )
    dataloader = DataLoader(dataset, batch_size=config.BATCH_SIZE, sampler=sampler)

    t2 = time.time()
    print(f"      -> 完成！耗時: {t2 - t1:.2f} 秒")

    # ----------------------------------------------------
    # 階段 3：神經網路訓練 (Training)
    # ----------------------------------------------------
    print(f"[3/4] PyTorch 訓練中 ({config.TRAIN_STEPS} steps)...")

    model.train()
    total_p_loss = 0.0
    total_v_loss = 0.0

    for state, target_policy, target_value in dataloader:
      state = state.to(config.DEVICE)
      target_policy = target_policy.to(config.DEVICE)
      target_value = target_value.to(config.DEVICE)

      # 前向傳播
      pred_policy_logits, pred_value = model(state)

      # 計算 Loss
      log_preds = F.log_softmax(pred_policy_logits, dim=1)
      loss_policy = -(target_policy * log_preds).sum(dim=1).mean()
      loss_value = F.mse_loss(pred_value, target_value)

      loss = loss_policy + loss_value

      # 反向傳播與參數更新
      optimizer.zero_grad()
      loss.backward()
      optimizer.step()

      total_p_loss += loss_policy.item()
      total_v_loss += loss_value.item()

    avg_p_loss = total_p_loss / config.TRAIN_STEPS
    avg_v_loss = total_v_loss / config.TRAIN_STEPS
    current_loss = avg_p_loss + avg_v_loss
    
    t3 = time.time()
    print(f"      -> 訓練完成！Loss -> Policy: {avg_p_loss:.4f}, Value: {avg_v_loss:.4f}")
    print(f"      -> 耗時: {t3 - t2:.2f} 秒")

    # ----------------------------------------------------
    # 階段 4：匯出模型與更新 (Export & Update)
    # ----------------------------------------------------
    print(f"[4/4] 匯出 ONNX 模型...")
    
    model.eval()
    dummy_input = torch.zeros(1, config.INPUT_FEATURES, device=config.DEVICE)

    # 固定匯出為 checkpoint
    torch.onnx.export(
      model, dummy_input, "checkpoint.onnx",
      input_names=["input_state"],
      output_names=["policy_logits", "value"],
      opset_version=18,
      dynamic_axes={
        "input_state": {0: "batch_size"},
        "policy_logits": {0: "batch_size"},
        "value": {0: "batch_size"}
      }
    )

    # 判斷是否更新最佳模型
    if current_loss < best_loss:
      best_loss = current_loss
      shutil.copy("checkpoint.onnx", "best.onnx")
      print(f"      -> 更新最佳模型 best.onnx (Total Loss: {best_loss:.4f})")
      
      # 重新載入 C++ 神經網路實體，以便下一個 Epoch 的自我對弈使用最新權重
      onnx_net = alphazero_core.OnnxNetwork("best.onnx")
    else:
      print(f"      -> 模型未顯著改善，沿用舊模型 (Total Loss: {current_loss:.4f})")

    t4 = time.time()
    print(f"      -> 完成！耗時: {t4 - t3:.2f} 秒")
    
    print(f"本回合總耗時: {t4 - epoch_start_time:.2f} 秒\n")

if __name__ == "__main__":
  main()

import torch
from torch.utils.data import Dataset
import config

class AlphaZeroDataset(Dataset):
  def __init__(self, cxx_buffer_data):
    """
    傳入的 cxx_buffer_data 是由 alphazero_core.ReplayBuffer.get_buffer()
    回傳的零拷貝 (Zero-copy) 向量引用。
    """
    self.data = cxx_buffer_data

  def __len__(self):
    return len(self.data)

  def __getitem__(self, idx):
    record = self.data[idx]
    # 1. 還原盤面位元 (結合 low 與 high)
    edges = (record.edges_high << 64) | record.edges_low
    # 2. 將整數的 bits 攤平為長度 60 的 FloatTensor (0.0 或 1.0)
    # 這裡是最單純的 1D 表示法，未來可以擴充為 2D 空間張量
    state_tensor = torch.zeros(config.NUM_EDGES, dtype=torch.float32)
    for i in range(config.NUM_EDGES):
      if edges & (1 << i):
        state_tensor[i] = 1.0
    # 3. 策略 (Policy) - C++ 已經算好機率分佈了
    policy_tensor = torch.tensor(record.policy, dtype=torch.float32)
    # 4. 價值 (Value) - 轉換為形狀 [1] 的張量
    value_tensor = torch.tensor([record.value], dtype=torch.float32)
    return state_tensor, policy_tensor, value_tensor

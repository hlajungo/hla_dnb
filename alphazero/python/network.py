import torch
import torch.nn as nn
import torch.nn.functional as F
import config

class Residual_block(nn.Module):
  def __init__(self, hidden_dim):
    super(Residual_block, self).__init__()
    self.fc1 = nn.Linear(hidden_dim, hidden_dim)
    self.bn1 = nn.BatchNorm1d(hidden_dim)
    self.fc2 = nn.Linear(hidden_dim, hidden_dim)
    self.bn2 = nn.BatchNorm1d(hidden_dim)

  def forward(self, x):
    residual = x
    out = F.relu(self.bn1(self.fc1(x)))
    out = self.bn2(self.fc2(out))
    out += residual
    return F.relu(out)

class AlphaZeroNet(nn.Module):
  # 預設堆疊 5 個殘差區塊，藉此提升模型表達能力與 GPU 負載
  def __init__(self, num_res_blocks=5):
    super(AlphaZeroNet, self).__init__()
    
    # 初始特徵提取層
    self.input_layer = nn.Sequential(
      nn.Linear(config.INPUT_FEATURES, config.HIDDEN_DIM),
      nn.BatchNorm1d(config.HIDDEN_DIM),
      nn.ReLU()
    )
    
    # 共享軀幹 (Shared Torso) - 使用多層殘差區塊
    self.res_blocks = nn.ModuleList([
      Residual_block(config.HIDDEN_DIM) for _ in range(num_res_blocks)
    ])

    # 策略頭 (Policy Head) - 預測 60 條邊的走步機率
    self.policy_head = nn.Sequential(
      nn.Linear(config.HIDDEN_DIM, config.NUM_EDGES)
      # 注意：這裡不加 Softmax，因為我們在 train.py 中使用的是 log_softmax
    )
    
    # 價值頭 (Value Head) - 預測該盤面的勝率區間 [-1, 1]
    self.value_head = nn.Sequential(
      nn.Linear(config.HIDDEN_DIM, config.HIDDEN_DIM // 2),
      nn.BatchNorm1d(config.HIDDEN_DIM // 2),
      nn.ReLU(),
      nn.Linear(config.HIDDEN_DIM // 2, 1),
      nn.Tanh()
    )

  def forward(self, x):
    x = self.input_layer(x)
    
    for block in self.res_blocks:
      x = block(x)
      
    policy_logits = self.policy_head(x)
    value = self.value_head(x)
    
    return policy_logits, value.squeeze(-1)

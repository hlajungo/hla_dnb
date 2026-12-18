import matplotlib.pyplot as plt
import numpy as np

# 設定盤面大小 (5x5 的點，代表 4x4 的格子)
BOARD_H = 3
BOARD_W = 4

# 將你終端機印出的 Best Path 轉換為字典
# 格式: { edge_index: path_order }
# 以下為示意數據，請替換為你實際的路徑順序
path_order = {
    18: 0, 0: 1, 2: 2, 1: 3, 3: 4, 4: 5, 
    7: 6, 22: 7, 23: 8, 6: 9, 19: 10, 
    20: 11, 11: 12, 15: 13, 12: 14, 
    13: 15, 28: 16, 24: 17, 10: 18, 
    25: 19, 26: 20, 
    29:21, 14:22, 30:23, 5:24, 9:25, 
    17:26, 16:27, 27:28, 8:29, 21:30
}

# 已經存在的邊 (在盤面初始狀態就有的邊)
# 用於畫上底色
existing_edges = [5, 8, 9, 14, 16, 17]

def edge_idx_to_coords(idx):
    """將一維 edge index 轉為線段的 (x1, y1), (x2, y2) 座標"""
    NUM_H_EDGES = (BOARD_H + 1) * BOARD_W
    if idx < NUM_H_EDGES:
        # 橫邊 (Horizontal)
        r = idx // BOARD_W
        c = idx % BOARD_W
        return (c, BOARD_H - r), (c + 1, BOARD_H - r)
    else:
        # 豎邊 (Vertical)
        v_idx = idx - NUM_H_EDGES
        r = v_idx // (BOARD_W + 1)
        c = v_idx % (BOARD_W + 1)
        return (c, BOARD_H - r), (c, BOARD_H - r - 1)

fig, ax = plt.subplots(figsize=(6, 6))

# 使用 matplotlib 內建的 colormap
cmap = plt.colormaps['plasma']
max_order = max(path_order.values()) if path_order else 1

# 1. 畫出所有已存在的邊 (淺灰色)
for edge in existing_edges:
    (x1, y1), (x2, y2) = edge_idx_to_coords(edge)
    ax.plot([x1, x2], [y1, y2], color='#CCCCCC', linewidth=4, zorder=1)

# 2. 畫出預測的最佳路徑 (顏色漸層 + 標記序號)
for edge, order in path_order.items():
    (x1, y1), (x2, y2) = edge_idx_to_coords(edge)
    
    # 計算顏色 (將順序映射到 0.0 ~ 1.0)
    color = cmap(order / max_order)
    
    # 畫線
    ax.plot([x1, x2], [y1, y2], color=color, linewidth=5, zorder=2)
    
    # 在線段中間加上序號標籤
    mid_x = (x1 + x2) / 2
    mid_y = (y1 + y2) / 2
    
    # 使用圓形背景讓數字更清晰
    bbox_props = dict(boxstyle="circle,pad=0.2", fc="white", ec=color, lw=1.5, alpha=0.9)
    ax.text(mid_x, mid_y, str(order), ha='center', va='center', 
            fontsize=10, fontweight='bold', color='black', bbox=bbox_props, zorder=3)

# 3. 畫出棋盤的點
for r in range(BOARD_H + 1):
    for c in range(BOARD_W + 1):
        ax.plot(c, BOARD_H - r, 'ko', markersize=8, zorder=4)

# 4. 圖表外觀設定
ax.set_aspect('equal')
ax.axis('off') # 隱藏坐標軸
plt.title("Principal Variation (PV) Path on Sub-game", fontsize=14, pad=20)

# 5. 加上 Colorbar 作為時間軸圖例
sm = plt.cm.ScalarMappable(cmap=cmap, norm=plt.Normalize(vmin=0, vmax=max_order))
cbar = fig.colorbar(sm, ax=ax, orientation='horizontal', fraction=0.046, pad=0.04)
cbar.set_label('Move Order (Time)', fontsize=12)

plt.tight_layout()

# 輸出為高畫質 PDF，這是 LaTeX 論文最推薦的格式
plt.savefig('best_path_visualization.pdf', format='pdf', bbox_inches='tight')
print("Image successfully saved as best_path_visualization.pdf")

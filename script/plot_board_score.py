import matplotlib.pyplot as plt

def visualize_dots_and_boxes_values():
  # 定義水平邊的值 (由上到下，由左到右，共 4 列 4 個)
  h_edges = [
      [-2, -2, -2, -2],
      [-2, -2, -2, -2],
      [-2, -2, -2, -2],
      [-2, -2, -2, -2]
      ]

  # 定義垂直邊的值 (由上到下，由左到右，共 3 列 5 個)
  v_edges = [
      [-2, -2,  0, -2, -2],
      [-2, -2,  0, -2, -2],
      [-2, -2,  0, -2, -2]
      ]

  fig, ax = plt.subplots(figsize=(10, 6))

  rows = len(v_edges)    # 3 個格子高
  cols = len(h_edges[0]) # 4 個格子寬

  # 視覺化配色設定
  dot_color = '#2c3e50'       # 頂點顏色 (深灰)
  line_color = '#bdc3c7'      # 邊線顏色 (淺灰)
  text_color_neutral = '#27ae60' # 數值為 0 的顏色 (綠色)
  text_color_lose = '#e74c3c'    # 數值為負的顏色 (紅色)

  # 1. 繪製水平邊與標註數值
  for r in range(rows + 1):
    for c in range(cols):
      y = rows - r
      x1, x2 = c, c + 1
      val = h_edges[r][c]

      # 畫線
      ax.plot([x1, x2], [y, y], color=line_color, lw=3, zorder=1)

      # 標註文字 (稍微往上方偏移一點避免壓線)
      color = text_color_neutral if val == 0 else text_color_lose
      ax.text((x1 + x2) / 2, y + 0.05, str(val), color=color, 
              fontsize=16, fontweight='bold', ha='center', va='bottom', zorder=3)

  # 2. 繪製垂直邊與標註數值
  for r in range(rows):
    for c in range(cols + 1):
      y1, y2 = rows - r, rows - r - 1
      x = c
      val = v_edges[r][c]

      # 畫線
      ax.plot([x, x], [y1, y2], color=line_color, lw=3, zorder=1)

      # 標註文字 (稍微往右側偏移一點)
      color = text_color_neutral if val == 0 else text_color_lose
      ax.text(x + 0.05, (y1 + y2) / 2, str(val), color=color, 
              fontsize=16, fontweight='bold', ha='left', va='center', zorder=3)

  # 3. 繪製頂點 (Dots)
  for r in range(rows + 1):
    for c in range(cols + 1):
      ax.plot(c, rows - r, marker='o', color=dot_color, markersize=12, zorder=4)

  # 4. 外觀與排版設定
  ax.set_aspect('equal')
  ax.axis('off') # 隱藏座標軸
  plt.title("Dots and Boxes - Game Theory Edge Values (3x4)", 
            fontsize=20, pad=20, fontweight='bold')
  plt.tight_layout()

  # 顯示圖表
  plt.show()

if __name__ == '__main__':
  visualize_dots_and_boxes_values()

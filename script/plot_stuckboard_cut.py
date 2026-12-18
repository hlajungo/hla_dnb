import matplotlib.pyplot as plt

def draw_edge(ax, pt1, pt2, style, color, width, z_order):
  x_coords = [pt1[0], pt2[0]]
  y_coords = [pt1[1], pt2[1]]
  ax.plot(x_coords, y_coords, linestyle=style, color=color, linewidth=width, zorder=z_order)

def annotate_region(ax, text, x, y):
  bbox_props = dict(boxstyle="round,pad=0.3", fc="white", ec="gray", lw=1, alpha=0.9)
  ax.text(x, y, text, ha='center', va='center', fontsize=11, fontweight='bold', 
          color='darkblue', bbox=bbox_props, zorder=5)

def main():
  fig, ax = plt.subplots(figsize=(8, 6))
  board_w = 4
  board_h = 3

  # 定義邊的分類
  # 格式: ((x1, y1), (x2, y2))
  played_edges = [
      # 構建一個 Short Chain (左上角)
      ((0, 3), (1, 3)), ((0, 2), (1, 2)), ((0, 3), (0, 2)), ((1, 3), (1, 2)),
      ((1, 2), (2, 2)), ((1, 3), (2, 3)), 
      
      # 構建一個 Long Chain 的外框 (下方兩列)
      ((0, 1), (1, 1)), ((1, 1), (2, 1)), ((2, 1), (3, 1)), ((3, 1), (4, 1)),
      ((0, 0), (1, 0)), ((1, 0), (2, 0)), ((2, 0), (3, 0)), ((3, 0), (4, 0)),
      ((0, 1), (0, 0)), ((4, 1), (4, 0))
  ]

  # 根據論文邏輯：Short chain 只保留一條代表性空邊；Long chain 內部邊不展開
  search_edges = [
      # Short chain 邊界，只選一條保留 (紅色)
      ((2, 3), (2, 2)),
      # Long chain 的破口，強制得分 (紅色)
      ((0, 2), (0, 1)) 
  ]

  pruned_edges = [
      # Short chain 被剪枝的邊 (只保留一條，其他灰掉)
      ((2, 2), (3, 2)), ((2, 3), (3, 3)), ((3, 3), (3, 2)),
      
      # Long chain 內部的邊 (完全不展開，全部灰掉)
      ((1, 1), (1, 0)), ((2, 1), (2, 0)), ((3, 1), (3, 0))
  ]

  # 繪製不同狀態的邊
  for edge in played_edges:
    draw_edge(ax, edge[0], edge[1], '-', 'black', 5, 2)
  for edge in search_edges:
    draw_edge(ax, edge[0], edge[1], '-', 'red', 5, 4)
  for edge in pruned_edges:
    draw_edge(ax, edge[0], edge[1], '--', 'lightgray', 3, 1)

  # 繪製棋盤點陣
  for x in range(board_w + 1):
    for y in range(board_h + 1):
      ax.plot(x, y, 'ko', markersize=9, zorder=5)

  # 加上文字註解，引導評審看懂你的巧思
  annotate_region(ax, "Short Chain:\nKeep 1 Representative", 1.5, 2.5)
  annotate_region(ax, "Long Chain:\nPrune Internal Edges", 2, 0.5)

  ax.set_aspect('equal')
  ax.axis('off')
  
  # 加入圖例
  from matplotlib.lines import Line2D
  legend_elements = [
      Line2D([0], [0], color='black', lw=4, label='Played Edges (State)'),
      Line2D([0], [0], color='red', lw=4, label='Retained for Search'),
      Line2D([0], [0], color='lightgray', lw=3, linestyle='--', label='Pruned / Filtered')
  ]
  ax.legend(handles=legend_elements, loc='upper right', bbox_to_anchor=(1.25, 1))

  plt.title("Extended Stuck Board Move Filtering", fontsize=14, pad=20, fontweight='bold')
  plt.tight_layout()
  
  plt.savefig('move_filtering_concept.pdf', format='pdf', bbox_inches='tight')
  print("Illustration saved as move_filtering_concept.pdf")

if __name__ == "__main__":
  main()

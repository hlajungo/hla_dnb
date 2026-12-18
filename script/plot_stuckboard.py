import matplotlib.pyplot as plt
import numpy as np
import re

def parse_data_file(file_path):
  data_records = []
  current_record = None

  with open(file_path, 'r', encoding='utf-8') as f:
    for line in f:
      line = line.strip()
      # 跳過空行、分隔線或表頭
      if not line or line.startswith('----') or line.startswith('Depth'):
        continue

      # 匹配區塊標籤
      if line in ["Stuckboard prune + cutoff", "Stuckboard prune", "None"]:
        if current_record:
          current_record['nodes'] = sum(current_record['int_nodes'])
          current_record['total_cutoffs'] = sum(current_record['cutoffs'])
          data_records.append(current_record)

        current_record = {
            'label': line,
            'nodes': 0,
            'total_cutoffs': 0,
            'depths': [],
            'int_nodes': [],
            'cutoffs': []
            }
        continue

      if current_record is None:
        continue

      # 解析數據行
      if '|' in line:
        parts = line.split('|')
        if len(parts) >= 3:
          try:
            current_record['depths'].append(int(parts[0].strip()))
            current_record['int_nodes'].append(int(parts[1].strip()))
            current_record['cutoffs'].append(int(parts[2].strip()))
          except ValueError:
            pass

  # 處理最後一筆記錄
  if current_record:
    current_record['nodes'] = sum(current_record['int_nodes'])
    current_record['total_cutoffs'] = sum(current_record['cutoffs'])
    data_records.append(current_record)

  return data_records

def plot_macro_performance(data_records):
  labels = [rec['label'] for rec in data_records]
  nodes = [rec['nodes'] for rec in data_records]
  cutoffs = [rec['total_cutoffs'] for rec in data_records]

  x_positions = np.arange(len(labels))
  width = 0.35

  fig, ax1 = plt.subplots(figsize=(10, 6))

  # 繪製總內部節點數
  color_nodes = 'tab:blue'
  ax1.set_xlabel('Strategy Configuration', fontsize=12, fontweight='bold')
  ax1.set_ylabel('Total Internal Nodes', color=color_nodes, fontsize=12, fontweight='bold')
  bars_nodes = ax1.bar(x_positions - width/2, nodes, width, color=color_nodes, label='Internal Nodes')
  ax1.tick_params(axis='y', labelcolor=color_nodes)

  # 繪製總剪枝數
  ax2 = ax1.twinx()
  color_cutoffs = 'tab:orange'
  ax2.set_ylabel('Total Cutoffs', color=color_cutoffs, fontsize=12, fontweight='bold')
  bars_cutoffs = ax2.bar(x_positions + width/2, cutoffs, width, color=color_cutoffs, label='Cutoffs')
  ax2.tick_params(axis='y', labelcolor=color_cutoffs)

  ax1.set_xticks(x_positions)
  ax1.set_xticklabels(labels, rotation=0, ha='center')

  fig.legend(loc="upper right", bbox_to_anchor=(0.9, 0.9))
  plt.title('Macro Performance: Internal Nodes vs Cutoffs', fontsize=14)
  plt.grid(axis='y', linestyle='--', alpha=0.6)
  plt.tight_layout()
  plt.savefig('macro_performance.png', dpi=300)
  print("Macro plot saved: macro_performance.png")
  plt.close()

def plot_micro_search_tree_refined(data_records):
  plt.figure(figsize=(12, 8))

  line_styles = ['-', '--', '-.']
  colors = ['tab:red', 'tab:green', 'tab:purple']

  for i, rec in enumerate(data_records):
    style = line_styles[i % len(line_styles)]
    plt.plot(rec['depths'], rec['int_nodes'], 
             label=rec['label'], 
             color=colors[i % len(colors)], 
             linestyle=style, 
             linewidth=1.5, 
             marker='o', 
             markersize=4, 
             alpha=0.8)

  plt.yscale('log')
  plt.gca().invert_xaxis()

  plt.xlabel('Search Depth (Remaining Edges)', fontsize=12, fontweight='bold')
  plt.ylabel('Internal Nodes (Log Scale)', fontsize=12, fontweight='bold')
  plt.title('Search Tree Profile across Configurations', fontsize=14)

  plt.grid(True, which="both", ls="--", alpha=0.4)
  plt.legend(bbox_to_anchor=(1.02, 1), loc='upper left', fontsize=10, ncol=1)

  plt.tight_layout()
  plt.savefig('micro_search_tree_cutoff.png', dpi=300, bbox_inches='tight')
  print("Refined micro plot saved: micro_search_tree_v2.png")

if __name__ == "__main__":
  # 請確認檔案名稱與路徑相符
  records = parse_data_file('3x4_stuckboard_cutoff.txt')
  if records:
    # plot_macro_performance(records)
    plot_micro_search_tree_refined(records)

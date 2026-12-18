import os
import glob
import re
import matplotlib.pyplot as plt

def parse_thread_benchmarks(log_dir):
  # 讀取目錄下所有的 log 檔案
  log_files = glob.glob(os.path.join(log_dir, "*.log"))
  if not log_files:
    print("directory has no log files.")
    return []

  results = []
  for file_path in log_files:
    record = {
      'threads': 0,
      'time_elapsed': 0.0
    }
    with open(file_path, 'r', encoding='utf-8') as f:
      content = f.read()
      # 獲取執行緒數量
      match_threads = re.search(r'THREADS:\s*(\d+)', content)
      if match_threads:
        record['threads'] = int(match_threads.group(1))
      # 獲取執行時間
      match_time = re.search(r'Time Elapsed\s*:\s*([\d.]+)\s*s', content)
      if match_time:
        record['time_elapsed'] = float(match_time.group(1))
    
    if record['threads'] > 0:
      results.append(record)

  # 依照執行緒數量排序
  results.sort(key=lambda x: x['threads'])
  return results

def plot_clean_line_chart(data_records):
  if not data_records:
    return

  threads = [r['threads'] for r in data_records]
  times = [r['time_elapsed'] for r in data_records]

  plt.figure(figsize=(8, 5))
  
  # 繪製乾淨的折線圖
  plt.plot(threads, times, color='#1f77b4', marker='o', linestyle='-', linewidth=2, markersize=6)
  
  # 設定標籤與標題
  plt.xlabel('Number of Threads', fontsize=12, fontweight='bold')
  plt.ylabel('Execution Time (Seconds)', fontsize=12, fontweight='bold')
  plt.title('Execution Time vs Number of Threads', fontsize=14, fontweight='bold')
  
  plt.xticks(threads)
  plt.grid(True, linestyle='--', alpha=0.5)
  plt.ylim(bottom=0)
  plt.tight_layout()
  
  # 輸出為 PNG
  plt.savefig('thread_execution_time.png', dpi=300, bbox_inches='tight')
  print("plot saved as thread_execution_time.png")
  plt.close()

if __name__ == "__main__":
  target_directory = r"D:\linux\repo_my\dots_and_boxes\benchmark_thread"
  records = parse_thread_benchmarks(target_directory)
  plot_clean_line_chart(records)
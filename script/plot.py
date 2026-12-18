import matplotlib.pyplot as plt
import matplotlib.ticker as ticker

# 1. 準備數據 (擷取自你的 Profiling Log)
depth = [
    39, 38, 37, 36, 35, 34, 33, 32, 31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 
    19, 18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2
]

int_nodes = [
    6, 26, 272, 834, 7608, 17876, 140837, 314990, 1838178, 4099871, 17276597, 
    35632646, 109907754, 195948431, 430330771, 654864827, 996778499, 1281591170, 
    1439574527, 1481436289, 1349100625, 1096242514, 832528431, 588092757, 381067452, 
    232661037, 138140951, 79835746, 44651298, 24260314, 12557272, 6280498, 3046515, 
    1273862, 578978, 208925, 64245, 292
]

# 2. 設定圖表樣式與大小
plt.figure(figsize=(10, 6), dpi=300) # dpi=300 適合論文印刷
plt.plot(depth, int_nodes, marker='o', markersize=5, linestyle='-', color='#1f77b4', linewidth=2)

# 3. 設定標題與軸標籤 (可依據論文語言自行修改為英文或中文)
plt.title("Node Visits per Depth in 4x4 Dots and Boxes", fontsize=16, fontweight='bold', pad=15)
plt.xlabel("Depth (Remaining Empty Edges)", fontsize=14)
plt.ylabel("Visited Nodes", fontsize=14)

# 4. 反轉 X 軸，讓圖表由左至右呈現「開局 -> 中盤 -> 殘局」的時間推進感
plt.xlim(40, 0)

# 5. 將 Y 軸的科學記號改為帶有逗號的整數格式 (e.g., 1,000,000,000)，方便閱讀
ax = plt.gca()
ax.yaxis.set_major_formatter(ticker.FuncFormatter(lambda x, p: format(int(x), ',')))

# 6. 加入網格線
plt.grid(True, linestyle='--', alpha=0.6)

# 7. 優化版面配置並顯示/儲存圖表
plt.tight_layout()
plt.savefig("node_visits_4x4.png") # 將圖表存成圖片檔
plt.show()
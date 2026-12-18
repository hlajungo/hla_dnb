/**
 * js/position.js - Dots and Boxes 幾何位置與 Canvas 渲染共用庫
 */
class PositionRenderer {
  /**
   * @param {number} h 棋盤格子高度 (例如 3)
   * @param {number} w 棋盤格子寬度 (例如 3)
   */
  constructor(h, w) {
    this.h = h;
    this.w = w;
    this.numHEdges = (h + 1) * w;
    this.numVEdges = h * (w + 1);
    this.numEdges = this.numHEdges + this.numVEdges;

    // 預先產生邊的幾何座標點索引 (Row, Col)
    this.edges = [];
    // 水平邊 (0 ~ numHEdges - 1)
    for (let r = 0; r <= h; r++) {
      for (let c = 0; c < w; c++) {
        this.edges.push({ isH: true, r1: r, c1: c, r2: r, c2: c + 1 });
      }
    }
    // 垂直邊 (numHEdges ~ numEdges - 1)
    for (let r = 0; r < h; r++) {
      for (let c = 0; c <= w; c++) {
        this.edges.push({ isH: false, r1: r, c1: c, r2: r + 1, c2: c });
      }
    }
  }

  /**
   * 在指定 Canvas 上繪製盤面與指定邊遮罩
   * @param {HTMLCanvasElement} canvas
   * @param {Array<{mask: bigint, color: string, width?: number, dash?: number[]}>} layers 遮罩圖層陣列
   * @param {number} padding 邊界留白
   */
  render(canvas, layers = [], padding = 12) {
    const ctx = canvas.getContext('2d');
    const width = canvas.width;
    const height = canvas.height;
    ctx.clearRect(0, 0, width, height);

    // 根據 Canvas 尺寸與 H/W 自適應計算點距
    const spacingX = (width - padding * 2) / this.w;
    const spacingY = (height - padding * 2) / this.h;
    const dotRadius = Math.max(2, Math.min(spacingX, spacingY) * 0.08);

    // 1. 繪製頂點點陣 ((H + 1) * (W + 1))
    ctx.fillStyle = '#666';
    for (let r = 0; r <= this.h; r++) {
      for (let c = 0; c <= this.w; c++) {
        ctx.beginPath();
        ctx.arc(padding + c * spacingX, padding + r * spacingY, dotRadius, 0, Math.PI * 2);
        ctx.fill();
      }
    }

    // 2. 繪製圖層邊線
    layers.forEach(layer => {
      const { mask, color, width: strokeW = 4, dash = [] } = layer;
      if (!mask || mask === 0n) return;

      ctx.save();
      ctx.strokeStyle = color;
      ctx.lineWidth = strokeW;
      ctx.lineCap = 'round';
      ctx.setLineDash(dash);

      for (let i = 0; i < this.numEdges; i++) {
        if ((mask & (1n << BigInt(i))) !== 0n) {
          const e = this.edges[i];
          const x1 = padding + e.c1 * spacingX;
          const y1 = padding + e.r1 * spacingY;
          const x2 = padding + e.c2 * spacingX;
          const y2 = padding + e.r2 * spacingY;

          ctx.beginPath();
          ctx.moveTo(x1, y1);
          ctx.lineTo(x2, y2);
          ctx.stroke();
        }
      }
      ctx.restore();
    });
  }
}

window.PositionRenderer = PositionRenderer;

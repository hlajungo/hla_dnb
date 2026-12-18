/**
 * js/tree_layout.js - 搜尋樹視覺化佈局計算器
 * 職責：純幾何座標計算，負責將節點按照「左主幹、右旁支」分層排版
 */
class TreeLayoutEngine {
  constructor(options = {}) {
    this.layerSpacingY = options.layerSpacingY || 120; // 層與層垂直間距
    this.nodeSpacingX = options.nodeSpacingX || 75;    // 同層節點水平間距
    this.spineX = options.spineX || -120;              // 左側主幹焦點 X 基準線
    this.siblingStartX = options.siblingStartX || 80;  // 右側旁支節點 X 基準線
  }

  /**
   * 計算並更新所有已載入節點的 (x, y) 座標
   * @param {Array} loadedNodes 所有已載入的視覺節點
   * @param {Array} callStack 目前處於調用堆疊中的主幹節點
   * @returns {Array} layerBounds 各層邊界與統計資訊
   */
  relayout(loadedNodes, callStack) {
    const layerMap = new Map(); // emptyEdges -> nodes[]
    
    // 依剩餘空邊數將節點分層
    loadedNodes.forEach(node => {
      if (!layerMap.has(node.emptyEdges)) layerMap.set(node.emptyEdges, []);
      layerMap.get(node.emptyEdges).push(node);
    });

    // 空邊數大（盤面空）在頂端，空邊數小（盤面滿）在底端
    const sortedLayers = Array.from(layerMap.keys()).sort((a, b) => b - a);
    const layerBounds = [];

    sortedLayers.forEach((emptyCnt, layerIdx) => {
      const nodesInLayer = layerMap.get(emptyCnt);
      const layerY = layerIdx * this.layerSpacingY;

      // 分流：在 Call Stack 上的節點排左側，其餘排右側
      const spineNodes = [];
      const sideNodes = [];

      nodesInLayer.forEach(n => {
        if (callStack.includes(n)) {
          spineNodes.push(n);
        } else {
          sideNodes.push(n);
        }
      });

      // 1. 排列主幹節點 (中線以左)
      spineNodes.forEach((n, idx) => {
        n.x = this.spineX + idx * this.nodeSpacingX;
        n.y = layerY;
      });

      // 2. 排列旁支節點 (中線以右)
      sideNodes.forEach((n, idx) => {
        n.x = this.siblingStartX + idx * this.nodeSpacingX;
        n.y = layerY;
      });

      layerBounds.push({
        emptyEdges: emptyCnt,
        y: layerY,
        count: nodesInLayer.length
      });
    });

    return layerBounds;
  }
}

window.TreeLayoutEngine = TreeLayoutEngine;

/**
 * js/color_theme_engine.js - 節點樣式與顏色規則引擎
 * 提供使用者宣告式條件語法設定節點顏色
 */
class ColorThemeEngine {
  constructor() {
    this.storageKey = 'dnb_tree_color_rules';
    this.rules = this.loadRules();
  }

  getDefaultRules() {
    return [
      {
        id: 'rule_leaf',
        name: '葉子節點 (無子節點 / 棋局結束)',
        enabled: true,
        condition: 'is_leaf',
        fill: '#4a148c',
        stroke: '#ba68c8',
        textColor: '#ffffff'
      },
      {
        id: 'rule_win',
        name: '勝勢節點 (Score > 0)',
        enabled: true,
        condition: 'score > 0',
        fill: '#1b5e20',
        stroke: '#81c784',
        textColor: '#ffffff'
      },
      {
        id: 'rule_loss',
        name: '敗勢節點 (Score < 0)',
        enabled: true,
        condition: 'score < 0',
        fill: '#b71c1c',
        stroke: '#e57373',
        textColor: '#ffffff'
      },
      {
        id: 'rule_draw',
        name: '和局節點 (Score == 0)',
        enabled: true,
        condition: 'score == 0',
        fill: '#0d47a1',
        stroke: '#64b5f6',
        textColor: '#ffffff'
      }
    ];
  }

  loadRules() {
    try {
      const saved = localStorage.getItem(this.storageKey);
      if (saved) return JSON.parse(saved);
    } catch (e) {
      console.warn('[ColorTheme] 讀取設定失敗，使用預設值', e);
    }
    return this.getDefaultRules();
  }

  saveRules(rules) {
    this.rules = rules;
    localStorage.setItem(this.storageKey, JSON.stringify(this.rules));
  }

  resetDefaults() {
    this.rules = this.getDefaultRules();
    localStorage.removeItem(this.storageKey);
    return this.rules;
  }

  /**
   * 根據節點狀態計算符合條件的顏色
   * @param {Object} node 視覺節點
   * @param {Array} callStack 目前的調用堆疊
   * @param {Object} selectedNode 當前選取節點
   */
  resolveNodeStyle(node, callStack, selectedNode) {
    // 依據檔案數據定義真葉子節點：evaluated_moves_mask 為 0 或剩餘空邊為 0
    const evalMask = node.entry.evaluated_moves_mask || 0n;
    const isLeaf = (evalMask === 0n) || (node.emptyEdges === 0);
    const inStack = callStack.includes(node);
    const isSelected = (selectedNode === node);

    // 計算已評估邊的數量 (popcount)
    let evalCount = 0;
    let tempMask = evalMask;
    while (tempMask > 0n) {
      if ((tempMask & 1n) === 1n) evalCount++;
      tempMask >>= 1n;
    }

    // 建立 Context 變數環境供表達式評估
    const context = {
      is_leaf: isLeaf,
      score: node.entry.score,
      empty: node.emptyEdges,
      evaluated_count: evalCount,
      evaluated_mask: evalMask,
      in_stack: inStack,
      is_selected: isSelected,
      visits_count: node.entry.visits ? node.entry.visits.length : 0
    };

    // 依序檢查規則清單
    for (const rule of this.rules) {
      if (!rule.enabled || !rule.condition) continue;
      if (this.evaluateCondition(rule.condition, context)) {
        return {
          fill: rule.fill,
          stroke: rule.stroke,
          textColor: rule.textColor || '#ffffff'
        };
      }
    }

    // 保底預設顏色
    const s = node.entry.score;
    return {
      fill: s > 0 ? '#1b5e20' : (s < 0 ? '#b71c1c' : '#0d47a1'),
      stroke: '#555555',
      textColor: '#ffffff'
    };
  }

  /**
   * 安全條件評估器 (支援 is_leaf, score, empty 等運算)
   */
  evaluateCondition(conditionStr, ctx) {
    try {
      const sanitized = conditionStr
        .replace(/\bis_leaf\b/g, String(ctx.is_leaf))
        .replace(/\bin_stack\b/g, String(ctx.in_stack))
        .replace(/\bis_selected\b/g, String(ctx.is_selected))
        .replace(/\bscore\b/g, ctx.score)
        .replace(/\bempty\b/g, ctx.empty)
        .replace(/\bevaluated_count\b/g, ctx.evaluated_count)
        .replace(/\bvisits_count\b/g, ctx.visits_count);

      return Function(`"use strict"; return (${sanitized});`)();
    } catch (e) {
      return false;
    }
  }
}

window.ColorThemeEngine = ColorThemeEngine;

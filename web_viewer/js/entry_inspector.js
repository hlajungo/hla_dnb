/**
 * js/entry_inspector.js - Entry 局面詳細資訊檢查器模組
 */
class EntryInspector {
  /**
   * @param {HTMLElement} containerElement 放置資訊欄的 DOM 容器
   * @param {Object} options 配置參數
   * @param {Function} options.onJump 跳轉到指定節點 index 的回呼函數: (targetIndex) => void
   */
  constructor(containerElement, options = {}) {
    this.container = containerElement;
    this.onJump = options.onJump || (() => {});
    this.parser = null;
    this.renderer = null;

    // C++ enum class Visited_status : uint8_t 映射表
    this.VISITED_STATUS_MAP = {
      0: { name: 'INVALID', desc: '未初始化' },
      1: { name: 'SEARCH_COMPLETED', desc: '內部節點完整遍歷未剪枝子邊，成功寫入 TT' },
      2: { name: 'LEAF_TERMINAL', desc: '達到終局 (盤面滿 / 終局)' },
      3: { name: 'LEAF_DEPTH_ZERO', desc: 'depth <= 0 深度截斷' },
      4: { name: 'TT_HIT_EXACT', desc: '命中 TT 且 bound == EXACT' },
      5: { name: 'TT_HIT_ALPHA_CUTOFF', desc: '命中 TT (LOWER) 抬高 alpha 觸發截斷' },
      6: { name: 'TT_HIT_BETA_CUTOFF', desc: '命中 TT (UPPER) 壓低 beta 觸發截斷' },
      7: { name: 'SD2_SOLVED', desc: '殘局拓撲求解器得出勝負' },
      8: { name: 'CUTOFF_BY_TT_MOVE', desc: '評估 TT 推薦走步觸發截斷' },
      9: { name: 'CUTOFF_BY_DEG3', desc: '評估度數 3 (吃分格) 走步觸發截斷' },
      10: { name: 'CUTOFF_BY_DEG1_INNER', desc: '評估內部度數 1 走步觸發截斷' },
      11: { name: 'CUTOFF_BY_DEG1_OUTER', desc: '評估外部度數 1 走步觸發截斷' },
      12: { name: 'CUTOFF_BY_DEG0_INNER', desc: '評估內部度數 0 走步觸發截斷' },
      13: { name: 'CUTOFF_BY_DEG0_OUTER', desc: '評估外部度數 0 走步觸發截斷' },
      14: { name: 'CUTOFF_BY_DEG2', desc: '評估度數 2 (危險送分邊) 走步觸發截斷' },
      15: { name: 'TIMEOUT', desc: '計時器中斷' },
      16: { name: 'ERROR_EMPTY_LEGAL_MASK', desc: 'legal_move_mask 為 0 錯誤' },
      17: { name: 'ERROR_FILTER_MOVES_EMPTY', desc: '同構過濾後遮罩為 0 錯誤' }
    };
  }

  setContext(parser, renderer) {
    this.parser = parser;
    this.renderer = renderer;
  }

  countSetBits(n) {
    let count = 0;
    while (n > 0n) {
      if ((n & 1n) === 1n) count++;
      n >>= 1n;
    }
    return count;
  }

  /**
   * 渲染目標 entry 的詳細資訊
   * @param {Object} entry 反序列化後的 Entry 資料
   */
  inspect(entry) {
    if (!entry || !this.parser || !this.renderer) {
      this.container.innerHTML = '<p style="color: #777; text-align: center; margin-top: 40px;">無資料</p>';
      return;
    }

    const occupiedEdges = this.countSetBits(entry.board);
    const emptyEdges = this.parser.numEdges - occupiedEdges;

    // 1. 骨架 HTML
    this.container.innerHTML = `
      <!-- 主盤面預覽 -->
      <div class="inspector-card">
        <div class="inspector-card-title">節點 #${entry.index} 局面預覽</div>
        <div style="text-align: center; margin: 8px 0;">
          <canvas id="insp_main_canvas" class="thumb-canvas" width="160" height="160"></canvas>
        </div>
        <div class="inspector-grid-2">
          <div><span class="label">Score:</span> <b style="color: ${entry.score > 0 ? '#4ec9b0' : (entry.score < 0 ? '#f44336' : '#fff')}">${entry.score}</b></div>
          <div><span class="label">Alpha / Beta:</span> [${entry.alpha}, ${entry.beta}]</div>
          <div><span class="label">已佔領邊數:</span> ${occupiedEdges}</div>
          <div><span class="label">剩餘空邊數:</span> ${emptyEdges}</div>
          <div style="grid-column: 1 / -1;"><span class="label">Bitboard:</span> 0x${entry.board.toString(16)}</div>
        </div>
      </div>

      <!-- 靜態剪枝與展開邊遮罩 (8 格縮圖) -->
      <div class="inspector-card">
        <div class="inspector-card-title">剪枝與展開邊遮罩預覽</div>
        <div class="mask-grid" id="insp_mask_grid"></div>
      </div>

      <!-- 搜尋調用歷史 -->
      <div class="inspector-card">
        <div class="inspector-card-title">搜尋調用歷史 (Invocations: ${entry.visits.length} 筆)</div>
        <table class="visits-table">
          <thead>
            <tr>
              <th style="width: 65px;">前驅盤面</th>
              <th>調用序號</th>
              <th>結算狀態</th>
              <th style="width: 55px; text-align: center;">跳轉</th>
            </tr>
          </thead>
          <tbody id="insp_visits_tbody"></tbody>
        </table>
      </div>
    `;

    // 2. 繪製主盤面預覽
    const mainCanvas = document.getElementById('insp_main_canvas');
    this.renderer.render(mainCanvas, [
      { mask: entry.board, color: '#4ec9b0', width: 4 }
    ], 14);

    // 3. 繪製 8 個剪枝遮罩縮圖
    this._renderMasks(entry);

    // 4. 繪製父節點列表
    this._renderVisits(entry, emptyEdges);
  }

  _renderMasks(entry) {
    const maskGrid = document.getElementById('insp_mask_grid');
    maskGrid.innerHTML = '';

    const staticPrunedTotal = 
      entry.corner_pruned_mask |
      entry.sym_h_pruned_mask |
      entry.sym_v_pruned_mask |
      entry.sym_diag_pruned_mask |
      entry.sym_antidiag_pruned_mask;

    const abEffectivePruned = entry.ab_unexplored_mask & (~staticPrunedTotal);

    const masks = [
      { name: 'static_pruned', mask: staticPrunedTotal, color: '#ff5252', desc: '靜態剪枝總和' },
      { name: 'evaluated', mask: entry.evaluated_moves_mask, color: '#ffb74d', desc: '實際評估走步' },
      { name: 'ab_pruned', mask: abEffectivePruned, color: '#4fc3f7', desc: '真正 AB 剪枝' },
      { name: 'corner_p', mask: entry.corner_pruned_mask, color: '#e57373', desc: '角落剪枝' },
      { name: 'sym_h_p', mask: entry.sym_h_pruned_mask, color: '#ba68c8', desc: '水平對稱' },
      { name: 'sym_v_p', mask: entry.sym_v_pruned_mask, color: '#ba68c8', desc: '垂直對稱' },
      { name: 'sym_diag_p', mask: entry.sym_diag_pruned_mask, color: '#9575cd', desc: '主對角線' },
      { name: 'sym_antidiag', mask: entry.sym_antidiag_pruned_mask, color: '#9575cd', desc: '副對角線' }
    ];

    masks.forEach(m => {
      const card = document.createElement('div');
      card.className = 'mask-card';

      const label = document.createElement('div');
      label.className = 'mask-name';
      label.title = `${m.name} (${m.desc}) - 0x${m.mask.toString(16)}`;
      label.innerText = m.name;

      const c = document.createElement('canvas');
      c.className = 'thumb-canvas';
      c.width = 75;
      c.height = 75;

      card.appendChild(label);
      card.appendChild(c);
      maskGrid.appendChild(card);

      this.renderer.render(c, [
        { mask: entry.board, color: '#333333', width: 2 },
        { mask: m.mask, color: m.color, width: 2.5, dash: [2, 2] }
      ], 8);
    });
  }
_renderVisits(entry, emptyEdges) {
    const tbody = document.getElementById('insp_visits_tbody');
    tbody.innerHTML = '';

    if (!entry.visits || entry.visits.length === 0) {
      tbody.innerHTML = '<tr><td colspan="4" style="color: #777; text-align: center; padding: 10px;">無來訪紀錄</td></tr>';
      return;
    }

    const isRoot = (emptyEdges === this.parser.numEdges);
    const allParents = isRoot ? [] : this.parser.findAllParentEntries(entry, emptyEdges);

    entry.visits.forEach((v, vIdx) => {
      const tr = document.createElement('tr');

      // 根據訪問序號匹配對應的前驅父盤面
      const matchedParent = allParents.length > 0 
        ? allParents[vIdx % allParents.length] 
        : null;

      const parentEntry = matchedParent ? matchedParent.parentEntry : null;
      const parentBoardToDraw = matchedParent ? matchedParent.rawBoard : null;

      // 1. 前驅盤面畫布
      const tdCanvas = document.createElement('td');
      if (isRoot) {
        tdCanvas.innerHTML = '<span style="color:#888; font-size:11px; font-weight:bold;">ROOT<br>(起點)</span>';
      } else {
        const c = document.createElement('canvas');
        c.className = 'thumb-canvas';
        c.width = 55;
        c.height = 55;
        tdCanvas.appendChild(c);

        if (parentBoardToDraw !== null) {
          this.renderer.render(c, [{ mask: parentBoardToDraw, color: '#64b5f6', width: 2.5 }], 6);
        } else {
          this.renderer.render(c, [], 6);
        }
      }

      // 2. 當前節點本次調用序號 (Visit ID)
      const tdVid = document.createElement('td');
      tdVid.innerHTML = `<b style="color: #4ec9b0;">#${v.id}</b><br><small style="color: #777;">0x${v.id.toString(16)}</small>`;

      // 3. 結算狀態 (Visited Status)
      const tdStatus = document.createElement('td');
      const st = this.VISITED_STATUS_MAP[v.status] || { name: `STATUS_${v.status}`, desc: '未知' };
      tdStatus.innerHTML = `<span class="status-badge" title="${st.desc}"><b>${st.name}</b> (${v.status})</span>`;

      // 4. 跳轉按鈕
      const tdAction = document.createElement('td');
      tdAction.style.textAlign = 'center';
      const btn = document.createElement('button');
      btn.className = 'jump-btn';
      btn.innerText = '跳轉';

      if (parentEntry && parentEntry.index !== entry.index) {
        btn.title = `跳轉至前驅節點 #${parentEntry.index}`;
        btn.addEventListener('click', () => {
          this.onJump(parentEntry.index);
        });
      } else {
        btn.disabled = true;
      }
      tdAction.appendChild(btn);

      tr.appendChild(tdCanvas);
      tr.appendChild(tdVid);
      tr.appendChild(tdStatus);
      tr.appendChild(tdAction);
      tbody.appendChild(tr);
    });
  }


}

window.EntryInspector = EntryInspector;

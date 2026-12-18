/**
 * js/interactive_board.js
 * 點格棋盤面互動模擬器 (SVG 響應式渲染)
 * 支援任意非 Canonical 姿態同構對齊、多級對稱級聯傳播與三態博弈語意推薦
 */
class InteractiveBoard {
  constructor(containerId, simOrH, optionsOrW = {}, legacyCallback = null) {
    this.container = typeof containerId === 'string'
      ? document.getElementById(containerId)
      : containerId;

    if (simOrH && typeof simOrH === 'object' && simOrH.currentState !== undefined) {
      this.sim = simOrH;
      this.options = optionsOrW || {};
      this.onMoveCallback = this.options.onMove || null;
      this.spacing = this.options.spacing || 76;
      this.padding = this.options.padding || 36;
    } else {
      const h = Number(simOrH) || 3;
      const w = Number(optionsOrW) || 3;
      this.options = {};
      this.onMoveCallback = legacyCallback;
      this.spacing = 76;
      this.padding = 36;
      this._initInternalSim(h, w);
    }
  }

  _initInternalSim(h, w) {
    const numHEdges = (h + 1) * w;
    const numVEdges = h * (w + 1);
    const totalEdges = numHEdges + numVEdges;
    this.sim = {
      h,
      w,
      numHEdges,
      numVEdges,
      totalEdges,
      currentState: 0n,
      edgeOwners: new Array(totalEdges).fill(-1),
      boxOwners: new Array(h * w).fill(-1),
      scoreA: 0,
      scoreB: 0,
      currentPlayer: 0
    };
  }

  _simulateBoxGain(edgeIdx, state) {
    let gained = 0;
    const h = this.sim.h;
    const w = this.sim.w;
    const numH = (h + 1) * w;

    for (let r = 0; r < h; r++) {
      for (let c = 0; c < w; c++) {
        const boxIdx = r * w + c;
        if (this.sim.boxOwners && this.sim.boxOwners[boxIdx] !== -1) continue;

        const top = r * w + c;
        const bottom = (r + 1) * w + c;
        const left = numH + r * (w + 1) + c;
        const right = numH + r * (w + 1) + (c + 1);

        const isClosed = ((state & (1n << BigInt(top))) !== 0n) &&
                         ((state & (1n << BigInt(bottom))) !== 0n) &&
                         ((state & (1n << BigInt(left))) !== 0n) &&
                         ((state & (1n << BigInt(right))) !== 0n);

        if (isClosed) gained++;
      }
    }
    return gained;
  }

  _countBits(n) {
    let count = 0;
    let b = BigInt(n || 0n);
    while (b > 0n) {
      if ((b & 1n) === 1n) count++;
      b >>= 1n;
    }
    return count;
  }

  /**
   * 計算盤面所有空邊的區間與三態語意分類（獨立於 DOM，便於單元測試驗證）
   */
  evaluateEdges(parser = null) {
    const sim = this.sim;
    const h = sim.h;
    const w = sim.w;
    const numHEdges = (h + 1) * w;
    const numVEdges = h * (w + 1);
    const totalEdges = numHEdges + numVEdges;

    const INF_SCORE = 60;
    const edgeRenderData = [];

    const baseDiff = sim.currentPlayer === 0
      ? ((sim.scoreA || 0) - (sim.scoreB || 0))
      : ((sim.scoreB || 0) - (sim.scoreA || 0));

    const curEmpty = totalEdges - this._countBits(sim.currentState);

    let curEntry = null;
    let localToEntry = null;
    let entryToLocal = null;

    if (parser) {
      const isoCur = parser.findEntryIsomorphic(sim.currentState, curEmpty);
      if (isoCur) {
        curEntry = isoCur.entry;
        localToEntry = isoCur.localToEntry;
        entryToLocal = isoCur.entryToLocal;
      }
    }

    // 1. 初始化空邊數據
    for (let i = 0; i < totalEdges; i++) {
      const isPlayed = (sim.currentState & (1n << BigInt(i))) !== 0n;
      edgeRenderData.push({
        idx: i,
        played: isPlayed,
        owner: isPlayed ? (sim.edgeOwners ? sim.edgeOwners[i] : -1) : -1,
        diffMin: -INF_SCORE,
        diffMax: INF_SCORE,
        hasData: false,
        evaluated: false,
        rank: 'unknown'
      });
    }

    // 2. 第一階段：對所有合法空邊使用同構含角邊交換探測子節點
    if (parser) {
      for (let i = 0; i < totalEdges; i++) {
        if (edgeRenderData[i].played) continue;

        const nextState = sim.currentState | (1n << BigInt(i));
        const isTerminal = (nextState === (1n << BigInt(totalEdges)) - 1n);
        const gain = this._simulateBoxGain(i, nextState);
        const nextPlayer = gain > 0 ? sim.currentPlayer : (1 - sim.currentPlayer);

        let childAlpha = 0;
        let childBeta = 0;
        let foundChild = false;

        if (isTerminal) {
          childAlpha = 0;
          childBeta = 0;
          foundChild = true;
        } else {
          const nextEmpty = curEmpty - 1;
          const isoChild = parser.findEntryIsomorphic(nextState, nextEmpty);
          if (isoChild && isoChild.entry) {
            childAlpha = isoChild.entry.alpha !== undefined ? isoChild.entry.alpha : -INF_SCORE;
            childBeta  = isoChild.entry.beta  !== undefined ? isoChild.entry.beta  : INF_SCORE;
            foundChild = true;
          }
        }

        if (foundChild) {
          edgeRenderData[i].hasData = true;
          edgeRenderData[i].evaluated = true;

          if (nextPlayer === sim.currentPlayer) {
            edgeRenderData[i].diffMin = baseDiff + gain + childAlpha;
            edgeRenderData[i].diffMax = baseDiff + gain + childBeta;
          } else {
            edgeRenderData[i].diffMin = baseDiff + gain - childBeta;
            edgeRenderData[i].diffMax = baseDiff + gain - childAlpha;
          }
        }
      }

      // 3. 第二階段：在 Entry 座標系中進行對稱剪枝遮罩固定點級聯傳播，並映射回 Local 座標
      if (curEntry && parser.transforms && parser.transforms.length > 0 && localToEntry && entryToLocal) {
        const maskMappings = [
          { mask: curEntry.sym_h_pruned_mask, map: parser.transforms[1] },
          { mask: curEntry.sym_v_pruned_mask, map: parser.transforms[2] },
          { mask: curEntry.sym_diag_pruned_mask, map: parser.transforms[4] },
          { mask: curEntry.sym_antidiag_pruned_mask, map: parser.transforms[5] }
        ];

        const cornerPairs = [
          [0, numHEdges],
          [w - 1, numHEdges + w],
          [h * w, numHEdges + (h - 1) * (w + 1)],
          [h * w + w - 1, numHEdges + (h - 1) * (w + 1) + w]
        ];

        let changed = true;
        let iter = 0;
        while (changed && iter < 10) {
          changed = false;
          iter++;

          for (const item of maskMappings) {
            if (!item.mask || !item.map) continue;
            for (let i = 0; i < totalEdges; i++) {
              if (edgeRenderData[i].played || edgeRenderData[i].hasData) continue;

              const entryEdge = localToEntry[i];
              if ((item.mask & (1n << BigInt(entryEdge))) !== 0n) {
                const symEntryEdge = item.map[entryEdge];
                const targetLocalEdge = entryToLocal[symEntryEdge];
                if (targetLocalEdge !== undefined && edgeRenderData[targetLocalEdge] && edgeRenderData[targetLocalEdge].hasData) {
                  edgeRenderData[i].diffMin = edgeRenderData[targetLocalEdge].diffMin;
                  edgeRenderData[i].diffMax = edgeRenderData[targetLocalEdge].diffMax;
                  edgeRenderData[i].hasData = true;
                  changed = true;
                }
              }
            }
          }

          if (curEntry.corner_pruned_mask) {
            for (const [cA, cB] of cornerPairs) {
              const localA = entryToLocal[cA];
              const localB = entryToLocal[cB];
              if (localA !== undefined && localB !== undefined) {
                if (edgeRenderData[localB].hasData && !edgeRenderData[localA].hasData) {
                  edgeRenderData[localA].diffMin = edgeRenderData[localB].diffMin;
                  edgeRenderData[localA].diffMax = edgeRenderData[localB].diffMax;
                  edgeRenderData[localA].hasData = true;
                  changed = true;
                } else if (edgeRenderData[localA].hasData && !edgeRenderData[localB].hasData) {
                  edgeRenderData[localB].diffMin = edgeRenderData[localA].diffMin;
                  edgeRenderData[localB].diffMax = edgeRenderData[localA].diffMax;
                  edgeRenderData[localB].hasData = true;
                  changed = true;
                }
              }
            }
          }
        }
      }
    }

    // 4. 第三階段：區間正規化
    for (const d of edgeRenderData) {
      if (d.played) continue;
      d.diffMin = Math.max(-INF_SCORE, Math.min(INF_SCORE, d.diffMin));
      d.diffMax = Math.max(-INF_SCORE, Math.min(INF_SCORE, d.diffMax));

      d.isMinUnknown = !d.hasData || d.diffMin <= -INF_SCORE;
      d.isMaxUnknown = !d.hasData || d.diffMax >= INF_SCORE;
      d.isExact = d.hasData && !d.isMinUnknown && !d.isMaxUnknown && (d.diffMin === d.diffMax);
      d.a = d.isMinUnknown ? -INF_SCORE : d.diffMin;
      d.b = d.isMaxUnknown ? INF_SCORE : d.diffMax;
      d.exactVal = d.isExact ? d.diffMin : null;
    }

    // 5. 第四階段：三態博弈語意分類 (黃色=最好, 紫色=未知, 灰色=絕不能)
    const unplayedEdges = edgeRenderData.filter(d => !d.played);
    const hasUnknownEdges = unplayedEdges.some(d => !d.hasData);

    const nodeKnownLowerBound = (curEntry && curEntry.alpha !== undefined && curEntry.alpha > -INF_SCORE)
      ? (baseDiff + curEntry.alpha)
      : -INF_SCORE;

    const isNodeExact = curEntry &&
      curEntry.alpha !== undefined &&
      curEntry.beta !== undefined &&
      curEntry.alpha === curEntry.beta &&
      curEntry.alpha > -INF_SCORE &&
      curEntry.beta < INF_SCORE;
    const nodeExactScore = isNodeExact ? (baseDiff + curEntry.alpha) : null;

    let maxLowerBound = nodeKnownLowerBound;
    for (const d of unplayedEdges) {
      if (d.hasData && !d.isMinUnknown && d.a > maxLowerBound) {
        maxLowerBound = d.a;
      }
    }

    let globalMaxCeiling = hasUnknownEdges ? INF_SCORE : -INF_SCORE;
    if (!hasUnknownEdges) {
      for (const d of unplayedEdges) {
        if (d.b > globalMaxCeiling) globalMaxCeiling = d.b;
      }
    }

    for (const d of unplayedEdges) {
      if (d.hasData && !d.isMaxUnknown && maxLowerBound > -INF_SCORE && d.b < maxLowerBound) {
        d.rank = 'dominated';
        continue;
      }

      const isProvenGlobalBest = !hasUnknownEdges && d.isExact && d.exactVal >= maxLowerBound && globalMaxCeiling <= d.exactVal;
      const matchesNodeExactBest = isNodeExact && d.isExact && d.exactVal === nodeExactScore;

      if (isProvenGlobalBest || matchesNodeExactBest) {
        d.rank = 'guaranteed';
        continue;
      }

      d.rank = 'unknown';
    }

    return edgeRenderData;
  }

  render(parser = null) {
    if (!this.container) return;

    const sim = this.sim;
    const h = sim.h;
    const w = sim.w;
    const numHEdges = (h + 1) * w;
    const spacing = this.spacing;
    const padding = this.padding;
    const svgW = w * spacing + padding * 2;
    const svgH = h * spacing + padding * 2;

    const edgeRenderData = this.evaluateEdges(parser);

    let svg = `<svg viewBox="0 0 ${svgW} ${svgH}" style="width:100%; height:auto; max-height:100%; user-select:none; display:block; background:#1e1e1e; border-radius:6px; box-shadow: inset 0 0 10px rgba(0,0,0,0.5);">`;

    for (let br = 0; br < h; br++) {
      for (let bc = 0; bc < w; bc++) {
        const owner = sim.boxOwners ? sim.boxOwners[br * w + bc] : -1;
        if (owner !== -1) {
          const fill = owner === 0 ? "rgba(244, 67, 54, 0.35)" : "rgba(33, 150, 243, 0.35)";
          svg += `<rect x="${padding + bc * spacing}" y="${padding + br * spacing}" width="${spacing}" height="${spacing}" fill="${fill}" />`;
        }
      }
    }

    for (const data of edgeRenderData) {
      const i = data.idx;
      const isH = i < numHEdges;
      const r = isH ? Math.floor(i / w) : Math.floor((i - numHEdges) / (w + 1));
      const c = isH ? i % w : (i - numHEdges) % (w + 1);

      const x1 = padding + c * spacing;
      const y1 = padding + r * spacing;
      const x2 = isH ? x1 + spacing : x1;
      const y2 = isH ? y1 : y1 + spacing;
      const tx = (x1 + x2) / 2;
      const ty = (y1 + y2) / 2;

      if (data.played) {
        const color = data.owner === 0 ? "#f44336" : "#2196f3";
        svg += `<line x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}" stroke="${color}" stroke-width="7" stroke-linecap="round" />`;
      } else {
        let strokeColor = "#555555";
        let strokeWidth = "6";
        let filterAttr = "";
        let textFill = "#777777";
        let textWeight = "normal";
        let fontSize = "11px";

        if (data.rank === 'guaranteed') {
          strokeColor = "#ffd54f";
          strokeWidth = "8";
          filterAttr = `filter="drop-shadow(0 0 4px #ffd54f)"`;
          textFill = "#ffffff";
          textWeight = "bold";
          fontSize = "13px";
        } else if (data.rank === 'unknown') {
          strokeColor = "#ba68c8";
          strokeWidth = "7";
          filterAttr = `filter="drop-shadow(0 0 3px #ba68c8)"`;
          textFill = "#e1bee7";
          textWeight = "bold";
          fontSize = "12px";
        }

        svg += `<line x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}" stroke="${strokeColor}" stroke-width="${strokeWidth}" stroke-linecap="round" ${filterAttr} class="sim-edge-visible" data-edge="${i}" />`;
        svg += `<line x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}" stroke="transparent" stroke-width="22" stroke-linecap="round" class="sim-edge-hit" data-edge="${i}" style="cursor:pointer;" />`;

        let scoreStr = "?";
        if (data.hasData) {
          const sMin = data.isMinUnknown ? "?" : String(data.a);
          const sMax = data.isMaxUnknown ? "?" : String(data.b);

          if (sMin === "?" && sMax === "?") {
            scoreStr = "?";
          } else if (sMin === sMax) {
            scoreStr = sMin;
          } else {
            scoreStr = `[${sMin}, ${sMax}]`;
          }
        }

        const textOffset = isH ? -14 : 14;
        const textX = isH ? tx : tx + textOffset;
        const textY = isH ? ty + textOffset : ty;

        svg += `<text x="${textX}" y="${textY}" fill="${textFill}" font-size="${fontSize}" font-weight="${textWeight}" font-family="monospace" text-anchor="middle" dominant-baseline="central" pointer-events="none">${scoreStr}</text>`;
      }
    }

    for (let r = 0; r <= h; r++) {
      for (let c = 0; c <= w; c++) {
        svg += `<circle cx="${padding + c * spacing}" cy="${padding + r * spacing}" r="5" fill="#888888" />`;
      }
    }

    svg += `</svg>`;
    this.container.innerHTML = svg;

    this.container.querySelectorAll('.sim-edge-hit').forEach(el => {
      const edgeIdx = parseInt(el.getAttribute('data-edge'), 10);
      const visibleLine = this.container.querySelector(`.sim-edge-visible[data-edge="${edgeIdx}"]`);

      el.onmouseenter = () => visibleLine && visibleLine.setAttribute('stroke', '#ff9800');
      el.onmouseleave = () => {
        if (!visibleLine) return;
        const item = edgeRenderData[edgeIdx];
        if (item.rank === 'guaranteed') visibleLine.setAttribute('stroke', '#ffd54f');
        else if (item.rank === 'unknown') visibleLine.setAttribute('stroke', '#ba68c8');
        else visibleLine.setAttribute('stroke', '#555555');
      };
      el.onclick = (e) => {
        e.stopPropagation();
        if (this.onMoveCallback) {
          this.onMoveCallback(edgeIdx);
        }
      };
    });
  }
}

window.InteractiveBoard = InteractiveBoard;

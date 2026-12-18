/**
 * js/parser.js
 * HLA DNB 二進位追蹤檔底層解析器
 * 嚴格對齊 hla_dnb/trace/trace_tree.hpp (#pragma pack(push, 1))
 */
class TraceTreeParser {
  constructor(arrayBuffer) {
    this.buffer = arrayBuffer;
    this.view = new DataView(arrayBuffer);

    this.header = {};
    this.schema = {};
    this.mappingTable = [];
    this.pvNodes = [];

    this.headerSize = 0;
    this.entrySize = 0;
    this.totalEntries = 0;
    this.numEdges = 0;

    this.transforms = [];
    this.invTransforms = [];
    this.cornerPairs = [];

    this.visitIdToEntryIndex = new Map();

    this._parseHeader();
    this._initTransforms();
    this._buildVisitIdIndex();
  }

  /* ================= 1. 二進位標頭與結構解析 ================= */

  _parseHeader() {
    let offset = 0;
    if (this.buffer.byteLength < 39) {
      throw new Error(`檔案過小 (${this.buffer.byteLength} Bytes)，非合法 Trace 檔`);
    }

    this.header.header_size = this.view.getUint32(offset, true); offset += 4;
    this.header.entry_size = this.view.getUint32(offset, true); offset += 4;

    this.headerSize = this.header.header_size;
    this.entrySize = this.header.entry_size;

    this.header.h = this.view.getUint8(offset++);
    this.header.w = this.view.getUint8(offset++);
    this.header.edge_t_size = this.view.getUint8(offset++);
    this.header.relative_score_t_size = this.view.getUint8(offset++);
    this.header.edge_order_type = this.view.getUint8(offset++);

    this.numEdges = (this.header.h + 1) * this.header.w + this.header.h * (this.header.w + 1);

    this.schema = {
      board: this.view.getUint16(offset, true),
      alpha: this.view.getUint16(offset + 2, true),
      beta: this.view.getUint16(offset + 4, true),
      score_raw: this.view.getUint16(offset + 6, true),
      evaluated_moves_mask: this.view.getUint16(offset + 8, true),
      corner_pruned_mask: this.view.getUint16(offset + 10, true),
      sym_h_pruned_mask: this.view.getUint16(offset + 12, true),
      sym_v_pruned_mask: this.view.getUint16(offset + 14, true),
      sym_diag_pruned_mask: this.view.getUint16(offset + 16, true),
      sym_antidiag_pruned_mask: this.view.getUint16(offset + 18, true),
      ab_unexplored_mask: this.view.getUint16(offset + 20, true),
      visited_id: this.view.getUint16(offset + 22, true),
      visited_status: this.view.getUint16(offset + 24, true)
    };
    offset += 26;

    this.mappingTable = [];
    for (let i = 0; i <= this.numEdges; i++) {
      this.mappingTable.push(this._readEdgeT(offset));
      offset += this.header.edge_t_size;
    }

    this.pvNodes = [];
    const pvStartOffset = offset;
    for (let i = 0; i < this.numEdges; i++) {
      this.pvNodes.push(this._parseEntryAt(pvStartOffset + i * this.entrySize, -1 - i));
    }
    offset += (this.numEdges * this.entrySize);

    if (this.entrySize > 0 && this.buffer.byteLength >= this.headerSize) {
      this.totalEntries = Math.floor((this.buffer.byteLength - this.headerSize) / this.entrySize);
    } else {
      this.totalEntries = 0;
    }
  }

  _readEdgeT(byteOffset) {
    if (this.header.edge_t_size === 8) {
      return this.view.getBigUint64(byteOffset, true);
    } else if (this.header.edge_t_size === 4) {
      return BigInt(this.view.getUint32(byteOffset, true));
    }
    return 0n;
  }

  _readScoreT(byteOffset) {
    if (this.header.relative_score_t_size === 1) {
      return this.view.getInt8(byteOffset);
    }
    return this.view.getInt16(byteOffset, true);
  }

  _parseEntryAt(baseOffset, index) {
    const s = this.schema;
    const alphaVal = this._readScoreT(baseOffset + s.alpha);
    const betaVal = this._readScoreT(baseOffset + s.beta);

    const entry = {
      index: index,
      board: this._readEdgeT(baseOffset + s.board),
      alpha: alphaVal,
      beta: betaVal,
      score: alphaVal,
      evaluated_moves_mask: this._readEdgeT(baseOffset + s.evaluated_moves_mask),
      corner_pruned_mask: this._readEdgeT(baseOffset + s.corner_pruned_mask),
      sym_h_pruned_mask: this._readEdgeT(baseOffset + s.sym_h_pruned_mask),
      sym_v_pruned_mask: this._readEdgeT(baseOffset + s.sym_v_pruned_mask),
      sym_diag_pruned_mask: this._readEdgeT(baseOffset + s.sym_diag_pruned_mask),
      sym_antidiag_pruned_mask: this._readEdgeT(baseOffset + s.sym_antidiag_pruned_mask),
      ab_unexplored_mask: this._readEdgeT(baseOffset + s.ab_unexplored_mask),
      visits: []
    };

    const eSize = this.header.edge_t_size;
    const vIdBase = baseOffset + s.visited_id;
    const vStatusBase = baseOffset + s.visited_status;

    for (let i = 0; i < this.numEdges; i++) {
      const status = this.view.getUint8(vStatusBase + i);
      if (status !== 0) {
        const vid = this._readEdgeT(vIdBase + (i * eSize));
        entry.visits.push({ id: vid, status: status });
      }
    }
    return entry;
  }

  _buildVisitIdIndex() {
    this.visitIdToEntryIndex.clear();
    const eSize = this.header.edge_t_size;
    const vIdBaseOffset = this.schema.visited_id;
    const vStatusBaseOffset = this.schema.visited_status;

    for (let i = 0; i < this.totalEntries; i++) {
      const base = this.headerSize + (i * this.entrySize);
      for (let v = 0; v < this.numEdges; v++) {
        const status = this.view.getUint8(base + vStatusBaseOffset + v);
        if (status !== 0) {
          const vidBig = this._readEdgeT(base + vIdBaseOffset + (v * eSize));
          this.visitIdToEntryIndex.set(Number(vidBig), i);
        }
      }
    }
  }

  /* ================= 2. 8-fold 同構與角邊正規化 ================= */

  _initTransforms() {
    const h = this.header.h;
    const w = this.header.w;
    const numH = (h + 1) * w;
    const tot = this.numEdges;

    this.cornerPairs = [
      [0, numH],
      [w - 1, numH + w],
      [h * w, numH + (h - 1) * (w + 1)],
      [h * w + w - 1, numH + (h - 1) * (w + 1) + w]
    ];

    const getHIdx = (r, c) => r * w + c;
    const getVIdx = (r, c) => numH + r * (w + 1) + c;

    const id = Array.from({ length: tot }, (_, i) => i);
    this.transforms = [id];

    const hFlip = new Array(tot);
    for (let r = 0; r <= h; r++) {
      for (let c = 0; c < w; c++) hFlip[getHIdx(r, c)] = getHIdx(r, w - 1 - c);
    }
    for (let r = 0; r < h; r++) {
      for (let c = 0; c <= w; c++) hFlip[getVIdx(r, c)] = getVIdx(r, w - c);
    }
    this.transforms.push(hFlip);

    const vFlip = new Array(tot);
    for (let r = 0; r <= h; r++) {
      for (let c = 0; c < w; c++) vFlip[getHIdx(r, c)] = getHIdx(h - r, c);
    }
    for (let r = 0; r < h; r++) {
      for (let c = 0; c <= w; c++) vFlip[getVIdx(r, c)] = getVIdx(h - 1 - r, c);
    }
    this.transforms.push(vFlip);

    this.transforms.push(id.map(i => hFlip[vFlip[i]]));

    if (h === w) {
      const diag = new Array(tot);
      for (let r = 0; r <= h; r++) {
        for (let c = 0; c < w; c++) diag[getHIdx(r, c)] = getVIdx(c, r);
      }
      for (let r = 0; r < h; r++) {
        for (let c = 0; c <= w; c++) diag[getVIdx(r, c)] = getHIdx(c, r);
      }
      this.transforms.push(diag);
      this.transforms.push(id.map(i => vFlip[diag[vFlip[i]]]));
      this.transforms.push(id.map(i => hFlip[diag[i]]));
      this.transforms.push(id.map(i => vFlip[diag[i]]));
    }

    this.invTransforms = this.transforms.map(tMap => {
      const inv = new Array(tot);
      for (let orig = 0; orig < tot; orig++) {
        inv[tMap[orig]] = orig;
      }
      return inv;
    });
  }

  transformBoard(board, transformIndex) {
    const tMap = this.transforms[transformIndex];
    if (!tMap) return board;
    let out = 0n;
    for (let bit = 0; bit < this.numEdges; bit++) {
      if ((board & (1n << BigInt(bit))) !== 0n) {
        out |= (1n << BigInt(tMap[bit]));
      }
    }
    return out;
  }

  /**
   * 對指定變換索引 t 計算盤面與完整邊索引映射 (含角邊交換)
   */
  _applyTransformWithCorners(state, tIdx) {
    let transformed = this.transformBoard(state, tIdx);
    const localToEntry = [...this.transforms[tIdx]];

    for (const [cA, cB] of this.cornerPairs) {
      const bitA = (transformed >> BigInt(cA)) & 1n;
      const bitB = (transformed >> BigInt(cB)) & 1n;
      if (bitA === 0n && bitB === 1n) {
        transformed ^= (1n << BigInt(cA)) | (1n << BigInt(cB));
        for (let e = 0; e < this.numEdges; e++) {
          if (localToEntry[e] === cA) localToEntry[e] = cB;
          else if (localToEntry[e] === cB) localToEntry[e] = cA;
        }
      }
    }
    return { board: transformed, localToEntry };
  }

  getCanonicalState(state) {
    let minState = -1n;
    for (let i = 0; i < this.transforms.length; i++) {
      const { board } = this._applyTransformWithCorners(state, i);
      if (minState === -1n || board < minState) {
        minState = board;
      }
    }
    return minState;
  }

  /* ================= 3. 檢索與父子節點查詢 API ================= */

  getEntry(index) {
    if (index < 0 || index >= this.totalEntries) return null;
    return this._parseEntryAt(this.headerSize + (index * this.entrySize), index);
  }

  getEntryByVisitId(visitId) {
    const key = Number(visitId);
    if (!this.visitIdToEntryIndex.has(key)) return null;
    return this.getEntry(this.visitIdToEntryIndex.get(key));
  }

  getBucketRange(emptyEdges) {
    if (emptyEdges < 0 || emptyEdges > this.numEdges) return null;
    const start = this.mappingTable[emptyEdges];
    if (start === -1n || start === 0xFFFFFFFFFFFFFFFFn) return null;

    const startIdx = Number(start);
    let endIdx = this.totalEntries - 1;

    for (let e = emptyEdges + 1; e <= this.numEdges; e++) {
      const nextStart = this.mappingTable[e];
      if (nextStart !== -1n && nextStart !== 0xFFFFFFFFFFFFFFFFn) {
        endIdx = Number(nextStart) - 1;
        break;
      }
    }

    if (endIdx < startIdx) return null;
    return { start: startIdx, end: endIdx, count: endIdx - startIdx + 1 };
  }

  findEntryByBoard(targetBoard, emptyEdges) {
    const bucket = this.getBucketRange(emptyEdges);
    if (!bucket) return null;

    let low = bucket.start;
    let high = bucket.end;

    while (low <= high) {
      const mid = (low + high) >> 1;
      const midBoard = this._readEdgeT(this.headerSize + (mid * this.entrySize) + this.schema.board);

      if (midBoard === targetBoard) {
        return this.getEntry(mid);
      } else if (midBoard < targetBoard) {
        low = mid + 1;
      } else {
        high = mid - 1;
      }
    }
    return null;
  }

  /**
   * 統一的同構檢索介面：先查原始盤面，再依序嘗試 8 種對稱變換 + 角邊正規化
   * @returns {{ entry: Object, transformIndex: number, localToEntry: number[], entryToLocal: number[] } | null}
   */
  findEntryIsomorphic(rawBoard, emptyEdges) {
    const buildInv = (l2e) => {
      const inv = new Array(this.numEdges);
      for (let i = 0; i < this.numEdges; i++) inv[l2e[i]] = i;
      return inv;
    };

    const direct = this.findEntryByBoard(rawBoard, emptyEdges);
    if (direct) {
      const idMap = this.transforms[0];
      return { entry: direct, transformIndex: 0, localToEntry: idMap, entryToLocal: idMap };
    }

    for (let t = 0; t < this.transforms.length; t++) {
      const { board: transBoard, localToEntry } = this._applyTransformWithCorners(rawBoard, t);
      const found = this.findEntryByBoard(transBoard, emptyEdges);
      if (found) {
        return {
          entry: found,
          transformIndex: t,
          localToEntry,
          entryToLocal: buildInv(localToEntry)
        };
      }
    }

    return null;
  }

  findParentEntry(entry, currentEmptyEdges) {
    const all = this.findAllParentEntries(entry, currentEmptyEdges);
    return all.length > 0 ? all[0] : null;
  }

  findAllParentEntries(entry, currentEmptyEdges) {
    const parentEmpty = currentEmptyEdges + 1;
    if (parentEmpty > this.numEdges) return [];

    const parents = [];
    const seenIndices = new Set();

    for (let i = 0; i < this.numEdges; i++) {
      if ((entry.board & (1n << BigInt(i))) !== 0n) {
        const rawParentBoard = entry.board ^ (1n << BigInt(i));
        const isoMatch = this.findEntryIsomorphic(rawParentBoard, parentEmpty);
        if (isoMatch && !seenIndices.has(isoMatch.entry.index)) {
          seenIndices.add(isoMatch.entry.index);
          parents.push({
            parentEntry: isoMatch.entry,
            removedEdge: i,
            rawBoard: rawParentBoard
          });
        }
      }
    }
    return parents;
  }

  scanEntries(predicate, limit = 50) {
    const matches = [];
    for (let i = 0; i < this.totalEntries; i++) {
      const entry = this.getEntry(i);
      if (predicate(entry)) {
        matches.push(entry);
        if (matches.length >= limit) break;
      }
    }
    return matches;
  }
}

window.TraceTreeParser = TraceTreeParser;

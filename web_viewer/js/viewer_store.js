/**
 * js/viewer_store.js
 * 搜尋樹檢視器單一狀態機 (Single Source of Truth)
 * 所有狀態變更皆透過明確的 Action 執行，保證樹、堆疊、資訊欄與模擬器 100% 同步
 */
class ViewerStore {
  constructor() {
    this.parser = null;
    this.renderer = null;
    this.layoutEngine = new TreeLayoutEngine();
    this.stackManager = null;
    this.gameSim = null;

    // 核心狀態
    this.loadedNodes = [];
    this.nodeMap = new Map(); // entry.index -> visualNode (唯一實例池)
    this.selectedNode = null;
    this.layerBounds = [];
    this.currentVisitId = 0;

    // 訂閱者 (UI 渲染器)
    this.listeners = [];
  }

  subscribe(listener) {
    this.listeners.push(listener);
  }

  _notify(eventType = 'state_changed', payload = {}) {
    if (window.TestRunner) {
      window.TestRunner.runStage('onInvariant', { store: this, action: eventType }, true);
    }
    for (const fn of this.listeners) {
      fn(this, eventType, payload);
    }
  }

  /* ================= 節點工廠與參考對齊 ================= */

  createOrGetVisualNode(entry, emptyEdges) {
    let node = this.nodeMap.get(entry.index);
    if (!node) {
      node = {
        index: entry.index,
        entry: entry,
        emptyEdges: emptyEdges,
        parents: [],
        children: [],
        x: 0,
        y: 0,
        isVirtualSim: false
      };
      this.loadedNodes.push(node);
      this.nodeMap.set(entry.index, node);
    }
    return node;
  }

  _normalizeStackAndLayout() {
    if (this.stackManager && Array.isArray(this.stackManager.stack)) {
      this.stackManager.stack = this.stackManager.stack.map(n => {
        if (!n) return n;
        let canonical = this.nodeMap.get(n.index);
        if (!canonical) {
          this.nodeMap.set(n.index, n);
          if (!this.loadedNodes.includes(n)) this.loadedNodes.push(n);
          canonical = n;
        }
        return canonical;
      });
    }
    this.layerBounds = this.layoutEngine.relayout(
      this.loadedNodes,
      this.stackManager ? this.stackManager.getStack() : []
    );
  }

  _syncSimulatorToBoard(board) {
    if (!this.gameSim || !this.parser) return;
    this.gameSim.reset();
    this.gameSim.currentState = board;

    const totalEdges = this.parser.numEdges;
    for (let i = 0; i < totalEdges; i++) {
      if ((board & (1n << BigInt(i))) !== 0n) {
        this.gameSim.edgeOwners[i] = 0;
      }
    }

    let boxesA = 0;
    const h = this.parser.header.h;
    const w = this.parser.header.w;
    const numH = (h + 1) * w;
    for (let r = 0; r < h; r++) {
      for (let c = 0; c < w; c++) {
        const top = r * w + c;
        const bottom = (r + 1) * w + c;
        const left = numH + r * (w + 1) + c;
        const right = numH + r * (w + 1) + (c + 1);

        const isClosed = ((board & (1n << BigInt(top))) !== 0n) &&
                         ((board & (1n << BigInt(bottom))) !== 0n) &&
                         ((board & (1n << BigInt(left))) !== 0n) &&
                         ((board & (1n << BigInt(right))) !== 0n);
        if (isClosed) {
          this.gameSim.boxOwners[r * w + c] = 0;
          boxesA++;
        }
      }
    }
    this.gameSim.scoreA = boxesA;
    this.gameSim.scoreB = 0;

    let edgeCount = 0;
    let temp = board;
    while (temp > 0n) {
      if ((temp & 1n) === 1n) edgeCount++;
      temp >>= 1n;
    }
    this.gameSim.currentPlayer = (edgeCount - boxesA) % 2 === 0 ? 0 : 1;
  }

  _updateVisitIdForNode(node, explicitVid = null) {
    if (explicitVid !== null) {
      this.currentVisitId = explicitVid;
    } else if (node && node.entry && node.entry.visits && node.entry.visits.length > 0) {
      const hasCurrent = node.entry.visits.some(v => Number(v.id) === this.currentVisitId);
      if (!hasCurrent) {
        this.currentVisitId = Number(node.entry.visits[0].id);
      }
    }
  }

  /* ================= 狀態變更 Actions ================= */

  loadBuffer(buffer, inspector) {
    this.parser = new TraceTreeParser(buffer);

    if (window.TestRunner) {
      window.TestRunner.runStage('onFileLoaded', this);
    }

    this.renderer = new PositionRenderer(this.parser.header.h, this.parser.header.w);
    if (inspector) inspector.setContext(this.parser, this.renderer);

    this.stackManager = new CallStackManager(this.parser, inspector);
    this.gameSim = new GameSimulator(this.parser.header.h, this.parser.header.w);

    this.resetToInitialRoot(true);

    if (window.TestRunner) {
      window.TestRunner.runStage('onE2E', this);
    }

    this._notify('file_loaded', { focusCamera: true });
  }

  /**
   * 將狀態完整重置為僅包含單一根節點的初始載入狀態
   */
  resetToInitialRoot(silent = false) {
    if (!this.parser) return;

    this.loadedNodes = [];
    this.nodeMap.clear();
    this.selectedNode = null;
    this.currentVisitId = 0;
    if (this.gameSim) this.gameSim.reset();

    let rootEntry = null;
    let rootEmpty = 0;
    for (let e = this.parser.numEdges; e >= 0; e--) {
      const bucket = this.parser.getBucketRange(e);
      if (bucket) {
        rootEntry = this.parser.getEntry(bucket.start);
        rootEmpty = e;
        break;
      }
    }

    if (rootEntry) {
      const rootNode = this.createOrGetVisualNode(rootEntry, rootEmpty);
      this.stackManager.interruptLcaMode();
      this.stackManager.reset(rootNode);
      this._normalizeStackAndLayout();
      this.selectNode(rootNode, { focusCamera: true, explicitVid: 0, silent: true });
    }

    if (!silent) {
      this._notify('reset_to_root', { focusCamera: true });
    }
  }

  selectNode(node, { focusCamera = false, explicitVid = null, silent = false } = {}) {
    if (!node) return;
    const canonicalNode = this.nodeMap.get(node.index) || node;
    this.selectedNode = canonicalNode;
    this._updateVisitIdForNode(canonicalNode, explicitVid);
    this._syncSimulatorToBoard(canonicalNode.entry.board);

    if (!silent) {
      this._notify('node_selected', { focusCamera });
    }
  }

  clickTreeNode(node) {
    if (!node) return;
    const canonicalNode = this.nodeMap.get(node.index) || node;
    this.stackManager.interruptLcaMode();
    this.stackManager.reconstructStackTo(
      canonicalNode,
      this.nodeMap,
      this.loadedNodes,
      (e, emp) => this.createOrGetVisualNode(e, emp)
    );
    this._normalizeStackAndLayout();
    this.selectNode(canonicalNode, { focusCamera: false });
  }

  expandNodeChildren(parentNode) {
    if (!parentNode || parentNode.emptyEdges <= 0) return;
    const nextEmpty = parentNode.emptyEdges - 1;
    let addedCount = 0;

    for (let bit = 0; bit < this.parser.numEdges; bit++) {
      if ((parentNode.entry.board & (1n << BigInt(bit))) === 0n) {
        const nextRawBoard = parentNode.entry.board | (1n << BigInt(bit));
        const isoMatch = this.parser.findEntryIsomorphic(nextRawBoard, nextEmpty);
        if (isoMatch) {
          const childNode = this.createOrGetVisualNode(isoMatch.entry, nextEmpty);
          if (!childNode.parents.includes(parentNode)) childNode.parents.push(parentNode);
          if (!parentNode.children.includes(childNode)) parentNode.children.push(childNode);
          addedCount++;
        }
      }
    }

    if (addedCount > 0) {
      this._normalizeStackAndLayout();
      this.selectNode(parentNode, { focusCamera: false });
    }
  }

  resolveNodeByVisitId(vid) {
    if (vid < 0 || !this.parser) return null;
    const entry = this.parser.getEntryByVisitId(vid);
    if (!entry) return null;

    let node = this.nodeMap.get(entry.index);
    if (!node) {
      this.stackManager.ensureContinuousAncestors(
        entry,
        this.nodeMap,
        this.loadedNodes,
        (e, emp) => this.createOrGetVisualNode(e, emp)
      );
      node = this.nodeMap.get(entry.index);
    }
    return node;
  }

  jumpToVisitId(targetVid, useLcaStep = false) {
    if (targetVid < 0 || !this.parser) return false;
    const targetNode = this.resolveNodeByVisitId(targetVid);
    if (!targetNode) return false;

    const canonicalTarget = this.nodeMap.get(targetNode.index) || targetNode;

    if (!useLcaStep || (this.selectedNode && this.selectedNode.index === canonicalTarget.index)) {
      this.stackManager.interruptLcaMode();
      this.stackManager.reconstructStackTo(
        canonicalTarget,
        this.nodeMap,
        this.loadedNodes,
        (e, emp) => this.createOrGetVisualNode(e, emp)
      );
      this._normalizeStackAndLayout();
      this.selectNode(canonicalTarget, { focusCamera: true, explicitVid: targetVid });
      return true;
    }

    if (!this.stackManager.isLcaMode() || this.stackManager.activePathPlan.targetVid !== targetVid) {
      const plan = this.stackManager.planPath(
        this.selectedNode,
        canonicalTarget,
        targetVid,
        this.nodeMap,
        this.loadedNodes,
        (e, emp) => this.createOrGetVisualNode(e, emp)
      );
      if (!plan) {
        return this.jumpToVisitId(targetVid, false);
      }
    }

    const res = this.stackManager.stepNext();
    if (res && res.nextNode) {
      this._normalizeStackAndLayout();
      const canonicalNext = this.nodeMap.get(res.nextNode.index) || res.nextNode;
      this.selectNode(canonicalNext, {
        focusCamera: true,
        explicitVid: res.isDone ? res.targetVid : this.currentVisitId
      });
      return true;
    }

    return this.jumpToVisitId(targetVid, false);
  }

  jumpToEntryIndex(index) {
    if (!this.parser) return;
    this.stackManager.interruptLcaMode();
    let node = this.nodeMap.get(index);
    if (!node) {
      const entry = this.parser.getEntry(index);
      if (entry) {
        this.stackManager.ensureContinuousAncestors(
          entry,
          this.nodeMap,
          this.loadedNodes,
          (e, emp) => this.createOrGetVisualNode(e, emp)
        );
        node = this.nodeMap.get(entry.index);
      }
    }
    if (node) {
      this.clickTreeNode(node);
      this._notify('node_selected', { focusCamera: true });
    }
  }

  playSimulatorMove(edgeIndex) {
    if (!this.gameSim || !this.parser) return;
    const res = this.gameSim.makeMove(edgeIndex);
    if (!res) return;

    let setBits = 0;
    let temp = res.nextState;
    while (temp > 0n) {
      if ((temp & 1n) === 1n) setBits++;
      temp >>= 1n;
    }
    const emptyCount = this.parser.numEdges - setBits;

    const isoMatch = this.parser.findEntryIsomorphic(res.nextState, emptyCount);
    let targetNode = null;

    if (isoMatch) {
      targetNode = this.createOrGetVisualNode(isoMatch.entry, emptyCount);
    } else {
      const simId = `sim_${Date.now()}_${Math.floor(Math.random() * 1000)}`;
      targetNode = {
        index: simId,
        emptyEdges: emptyCount,
        entry: {
          index: simId,
          board: res.nextState,
          score: 0,
          alpha: 0,
          beta: 0,
          evaluated_moves_mask: 0n,
          corner_pruned_mask: 0n,
          sym_h_pruned_mask: 0n,
          sym_v_pruned_mask: 0n,
          sym_diag_pruned_mask: 0n,
          sym_antidiag_pruned_mask: 0n,
          ab_unexplored_mask: 0n,
          visits: []
        },
        parents: [],
        children: [],
        x: 0,
        y: 0,
        isVirtualSim: true
      };
      this.loadedNodes.push(targetNode);
      this.nodeMap.set(simId, targetNode);
    }

    if (this.selectedNode) {
      if (!targetNode.parents.includes(this.selectedNode)) targetNode.parents.push(this.selectedNode);
      if (!this.selectedNode.children.includes(targetNode)) this.selectedNode.children.push(targetNode);
    }

    this.stackManager.stack.push(targetNode);
    this._normalizeStackAndLayout();
    this.selectedNode = targetNode;
    this._updateVisitIdForNode(targetNode);

    this._notify('sim_moved', { focusCamera: true });
  }

  undoSimulatorMove() {
    if (!this.gameSim) return;

    const undone = this.gameSim.undo();
    if (undone) {
      let poppedNode = null;
      if (this.stackManager && this.stackManager.stack.length > 1) {
        poppedNode = this.stackManager.stack.pop();
      }

      // 若回退的是虛擬推演節點且無子節點，從畫布清除以避免無效殘留
      if (poppedNode && poppedNode.isVirtualSim && poppedNode.children.length === 0) {
        poppedNode.parents.forEach(p => {
          p.children = p.children.filter(c => c !== poppedNode);
        });
        this.loadedNodes = this.loadedNodes.filter(n => n !== poppedNode);
        this.nodeMap.delete(poppedNode.index);
      }

      this._normalizeStackAndLayout();
      const topNode = this.stackManager.stack[this.stackManager.stack.length - 1];
      if (topNode) {
        this.selectedNode = this.nodeMap.get(topNode.index) || topNode;
        this._updateVisitIdForNode(this.selectedNode);
      }
      this._notify('sim_undone', { focusCamera: true });
      return;
    }

    if (this.stackManager && this.stackManager.stack.length > 1) {
      this.stackManager.stack.pop();
      const topNode = this.stackManager.stack[this.stackManager.stack.length - 1];
      this._normalizeStackAndLayout();
      this.selectNode(topNode, { focusCamera: true });
    }
  }

  resetSimulator() {
    if (this.loadedNodes.length === 0) return;
    const rootNode = this.loadedNodes[0];
    this.stackManager.reset(rootNode);
    this._normalizeStackAndLayout();
    this.selectNode(rootNode, { focusCamera: true, explicitVid: 0 });
  }
}

window.ViewerStore = ViewerStore;

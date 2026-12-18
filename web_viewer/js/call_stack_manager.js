/**
 * js/call_stack_manager.js - Call Stack 管理器與 Negamax 呼叫棧模擬狀態機
 */
class CallStackManager {
  constructor(parser, inspector) {
    this.parser = parser;
    this.inspector = inspector;
    this.stack = [];
    this.activePathPlan = null;
  }

  reset(rootNode) {
    this.stack = rootNode ? [rootNode] : [];
    this.activePathPlan = null;
  }

  getStack() {
    return this.stack;
  }

  isLcaMode() {
    return this.activePathPlan !== null;
  }

  interruptLcaMode() {
    this.activePathPlan = null;
  }

  /**
   * 判定 ancestorNode 是否為 descendantNode 的真祖先 (Bitboard 子集關係)
   */
  isAncestor(ancestorNode, descendantNode) {
    if (!ancestorNode || !descendantNode) return false;
    if (ancestorNode.emptyEdges < descendantNode.emptyEdges) return false;
    return (ancestorNode.entry.board & descendantNode.entry.board) === ancestorNode.entry.board;
  }

  /**
   * 判定 parentNode 是否為 childNode 的直接父節點 (空邊相差 1 且包含)
   */
  isDirectParent(parentNode, childNode) {
    if (!parentNode || !childNode) return false;
    if (parentNode.emptyEdges !== childNode.emptyEdges + 1) return false;
    if (childNode.parents && childNode.parents.includes(parentNode)) return true;

    const diff = childNode.entry.board ^ parentNode.entry.board;
    if ((parentNode.entry.board & childNode.entry.board) === parentNode.entry.board) {
      return diff !== 0n && (diff & (diff - 1n)) === 0n;
    }
    return false;
  }

  /**
   * 約束祖先搜尋：從 targetEntry 向上只尋找通往 lcaNode 的路徑，防止走偏
   */
  findPathFromLcaToTarget(lcaNode, targetEntry, nodeMap, loadedNodes, createNodeFn) {
    let curEmpty = this.parser.numEdges - this.inspector.countSetBits(targetEntry.board);
    let curEntry = targetEntry;
    const downChain = [];

    while (curEntry && curEntry.board !== lcaNode.entry.board) {
      let node = nodeMap.get(curEntry.index);
      if (!node) {
        node = createNodeFn(curEntry, curEmpty);
        loadedNodes.push(node);
        nodeMap.set(curEntry.index, node);
      }
      downChain.unshift(node);

      if (curEmpty >= lcaNode.emptyEdges) break;

      let foundParentEntry = null;

      // 遍歷所有拔邊可能，但強制要求該母節點必須是 lcaNode 的子孫
      for (let bit = 0; bit < this.parser.numEdges; bit++) {
        if ((curEntry.board & (1n << BigInt(bit))) !== 0n) {
          const rawParentBoard = curEntry.board & ~(1n << BigInt(bit));
          // 關鍵剪枝：只有包含 LCA 盤面的 parent 才是正確方向
          if ((lcaNode.entry.board & rawParentBoard) === lcaNode.entry.board) {
            const p = this.parser.findEntryByBoard(rawParentBoard, curEmpty + 1);
            if (p) {
              const existing = nodeMap.get(p.index);
              if (existing && this.stack.includes(existing)) {
                foundParentEntry = p;
                break;
              }
              if (!foundParentEntry) foundParentEntry = p;
            }
          }
        }
      }

      if (!foundParentEntry) break;

      let pNode = nodeMap.get(foundParentEntry.index);
      if (!pNode) {
        pNode = createNodeFn(foundParentEntry, curEmpty + 1);
        loadedNodes.push(pNode);
        nodeMap.set(foundParentEntry.index, pNode);
      }

      if (!node.parents.includes(pNode)) node.parents.push(pNode);
      if (!pNode.children.includes(node)) pNode.children.push(node);

      curEntry = foundParentEntry;
      curEmpty++;
    }

    return downChain;
  }

  /**
   * 重建單一路徑到目標
   */
/**
   * 按需補齊目標節點至根節點的連續祖先鏈
   */
  ensureContinuousAncestors(targetEntry, nodeMap, loadedNodes, createNodeFn) {
    const rootNode = this.stack.length > 0 ? this.stack[0] : loadedNodes[0];
    const chain = this.findPathFromLcaToTarget(rootNode, targetEntry, nodeMap, loadedNodes, createNodeFn);
    return [rootNode, ...chain];
  }

  /**
   * 重建單一路徑到目標
   */
  reconstructStackTo(targetNode, nodeMap, loadedNodes, createNodeFn) {
    const rootNode = this.stack.length > 0 ? this.stack[0] : loadedNodes[0];
    const chain = this.findPathFromLcaToTarget(rootNode, targetNode.entry, nodeMap, loadedNodes, createNodeFn);
    this.stack = [rootNode, ...chain];
    this.activePathPlan = null;
  }


  /**
   * 規劃步進路徑：精確鎖定最深 LCA
   */
  planPath(startNode, targetNode, targetVid, nodeMap, loadedNodes, createNodeFn) {
    if (this.stack.length === 0) {
      this.reconstructStackTo(startNode, nodeMap, loadedNodes, createNodeFn);
    }

    // 1. 特判直接母子關係 (快速通道)
    if (this.isDirectParent(startNode, targetNode)) {
      this.activePathPlan = {
        targetVid: targetVid,
        path: [startNode, targetNode],
        stepIndex: 0
      };
      return this.activePathPlan;
    }

    if (this.stack.length >= 2 && this.stack[this.stack.length - 2] === targetNode) {
      this.activePathPlan = {
        targetVid: targetVid,
        path: [startNode, targetNode],
        stepIndex: 0
      };
      return this.activePathPlan;
    }

    // 2. 由頂向下在 Call Stack 尋找最深的共同祖先 (LCA)
    let lcaIndex = -1;
    for (let i = this.stack.length - 1; i >= 0; i--) {
      if (this.isAncestor(this.stack[i], targetNode)) {
        lcaIndex = i;
        break;
      }
    }

    if (lcaIndex === -1) lcaIndex = 0; // 最差退回根節點
    const lcaNode = this.stack[lcaIndex];

    // 3. Pop 階段：從當前棧頂一路退回到 LCA
    const upSteps = [];
    for (let i = this.stack.length - 1; i >= lcaIndex; i--) {
      upSteps.push(this.stack[i]);
    }

    // 4. Push 階段：從 LCA 沿著受約束的直系分支精確深入到 targetNode
    const downChain = this.findPathFromLcaToTarget(lcaNode, targetNode.entry, nodeMap, loadedNodes, createNodeFn);

    const fullPath = [...upSteps];
    downChain.forEach(node => {
      if (!fullPath.includes(node)) fullPath.push(node);
    });

    this.activePathPlan = {
      targetVid: targetVid,
      path: fullPath,
      stepIndex: 0
    };

    return this.activePathPlan;
  }

  stepNext() {
    if (!this.activePathPlan || this.activePathPlan.stepIndex >= this.activePathPlan.path.length - 1) {
      return null;
    }

    const currentStepNode = this.activePathPlan.path[this.activePathPlan.stepIndex];
    this.activePathPlan.stepIndex++;
    const nextStepNode = this.activePathPlan.path[this.activePathPlan.stepIndex];

    if (this.stack.length >= 2 && this.stack[this.stack.length - 2] === nextStepNode) {
      // 單步彈棧回退
      this.stack.pop();
    } else {
      // 單步壓棧深入
      if (this.isDirectParent(currentStepNode, nextStepNode)) {
        if (!nextStepNode.parents.includes(currentStepNode)) {
          nextStepNode.parents.push(currentStepNode);
        }
        if (!currentStepNode.children.includes(nextStepNode)) {
          currentStepNode.children.push(nextStepNode);
        }
      }
      this.stack.push(nextStepNode);
    }

    const isDone = (this.activePathPlan.stepIndex === this.activePathPlan.path.length - 1);
    const targetVid = this.activePathPlan.targetVid;
    if (isDone) {
      this.activePathPlan = null;
    }

    return { nextNode: nextStepNode, isDone, targetVid };
  }

  stepPrev() {
    if (!this.activePathPlan || this.activePathPlan.stepIndex <= 0) {
      return null;
    }

    this.activePathPlan.stepIndex--;
    const prevNode = this.activePathPlan.path[this.activePathPlan.stepIndex];

    if (!this.stack.includes(prevNode)) {
      this.stack.push(prevNode);
    } else {
      while (this.stack.length > 0 && this.stack[this.stack.length - 1] !== prevNode) {
        this.stack.pop();
      }
    }

    return { prevNode };
  }
}

window.CallStackManager = CallStackManager;

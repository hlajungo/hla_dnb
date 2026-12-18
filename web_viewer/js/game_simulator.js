/**
 * js/game_simulator.js - 點格棋下棋模擬器核心邏輯
 */
class GameSimulator {
  constructor(h, w) {
    this.h = h;
    this.w = w;
    this.numHEdges = (h + 1) * w;
    this.totalEdges = this.numHEdges + h * (w + 1);
    this.totalBoxes = h * w;
    this.reset();
  }

  reset() {
    this.currentState = 0n;
    this.scoreA = 0;
    this.scoreB = 0;
    this.currentPlayer = 0; // 0: Player A (紅), 1: Player B (藍)
    this.edgeOwners = new Array(this.totalEdges).fill(-1);
    this.boxOwners = new Array(this.totalBoxes).fill(-1);
    this.history = [];
  }

  /**
   * 走步：若完成佔領則得分且不換手
   */
  makeMove(edgeIndex) {
    if ((this.currentState & (1n << BigInt(edgeIndex))) !== 0n) return null;

    this.history.push({
      currentState: this.currentState,
      scoreA: this.scoreA,
      scoreB: this.scoreB,
      currentPlayer: this.currentPlayer,
      edgeOwners: [...this.edgeOwners],
      boxOwners: [...this.boxOwners]
    });

    this.edgeOwners[edgeIndex] = this.currentPlayer;
    const nextState = this.currentState | (1n << BigInt(edgeIndex));
    const gain = this._claimBoxes(edgeIndex, nextState);

    if (gain > 0) {
      if (this.currentPlayer === 0) this.scoreA += gain;
      else this.scoreB += gain;
    } else {
      this.currentPlayer = 1 - this.currentPlayer;
    }

    this.currentState = nextState;
    const isTerminal = (this.currentState === (1n << BigInt(this.totalEdges)) - 1n);

    return {
      edgeIndex,
      gain,
      nextState: this.currentState,
      nextPlayer: this.currentPlayer,
      scoreA: this.scoreA,
      scoreB: this.scoreB,
      isTerminal
    };
  }

  undo() {
    if (this.history.length === 0) return null;
    const prev = this.history.pop();
    this.currentState = prev.currentState;
    this.scoreA = prev.scoreA;
    this.scoreB = prev.scoreB;
    this.currentPlayer = prev.currentPlayer;
    this.edgeOwners = prev.edgeOwners;
    this.boxOwners = prev.boxOwners;
    return prev;
  }

  /**
   * 時光倒流：將棋盤直接強制同步至指定狀態快照
   */
  loadSnapshot(snapshot) {
    this.currentState = snapshot.currentState;
    this.scoreA = snapshot.scoreA;
    this.scoreB = snapshot.scoreB;
    this.currentPlayer = snapshot.currentPlayer;
    this.edgeOwners = [...snapshot.edgeOwners];
    this.boxOwners = [...snapshot.boxOwners];
  }

  _claimBoxes(edgeIndex, nextState) {
    let gain = 0;
    const isH = edgeIndex < this.numHEdges;
    const r = isH ? Math.floor(edgeIndex / this.w) : Math.floor((edgeIndex - this.numHEdges) / (this.w + 1));
    const c = isH ? edgeIndex % this.w : (edgeIndex - this.numHEdges) % (this.w + 1);

    const testBox = (br, bc) => {
      if (br < 0 || br >= this.h || bc < 0 || bc >= this.w) return;
      const bIdx = br * this.w + bc;
      if (this.boxOwners[bIdx] !== -1) return;

      const top = br * this.w + bc;
      const bottom = (br + 1) * this.w + bc;
      const left = this.numHEdges + br * (this.w + 1) + bc;
      const right = this.numHEdges + br * (this.w + 1) + bc + 1;
      const has = (idx) => (nextState & (1n << BigInt(idx))) !== 0n;

      if (has(top) && has(bottom) && has(left) && has(right)) {
        this.boxOwners[bIdx] = this.currentPlayer;
        gain++;
      }
    };

    if (isH) { testBox(r - 1, c); testBox(r, c); }
    else { testBox(r, c - 1); testBox(r, c); }

    return gain;
  }
}

window.GameSimulator = GameSimulator;

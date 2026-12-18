/**
 * test_js/test_board.js
 * 測試對象：js/interactive_board.js (非 Canonical 盤面同構評估一致性)
 */
TestRunner.test('onFileLoaded', 'InteractiveBoard: Canonical 與非 Canonical 對稱姿態空邊分數數量完全一致', (store, t) => {
  const parser = store.parser;
  if (!parser || parser.totalEntries === 0) return;

  // 抽樣檢查最多 15 個不同深度的 Entry
  const step = Math.max(1, Math.floor(parser.totalEntries / 15));
  for (let idx = 0; idx < parser.totalEntries; idx += step) {
    const entry = parser.getEntry(idx);
    if (!entry) continue;

    // 1. 評估 Canonical 原始姿態
    const simCanon = new GameSimulator(parser.header.h, parser.header.w);
    simCanon.currentState = entry.board;
    const boardCanon = new InteractiveBoard(null, simCanon);
    const dataCanon = boardCanon.evaluateEdges(parser);
    const knownCountCanon = dataCanon.filter(d => !d.played && d.hasData).length;

    // 2. 將盤面套用最後一個對稱變換（正方形盤面為 rot270，長方形為 hvFlip）形成非 Canonical 姿態
    const tIdx = parser.transforms.length - 1;
    const rotatedState = parser.transformBoard(entry.board, tIdx);
    const simRot = new GameSimulator(parser.header.h, parser.header.w);
    simRot.currentState = rotatedState;
    const boardRot = new InteractiveBoard(null, simRot);
    const dataRot = boardRot.evaluateEdges(parser);
    const knownCountRot = dataRot.filter(d => !d.played && d.hasData).length;

    t.assertEq(
      knownCountRot,
      knownCountCanon,
      `Entry #${entry.index} (0x${entry.board.toString(16)}) 旋轉後已知分數邊數 (${knownCountRot}) 應等於 Canonical (${knownCountCanon})`
    );
  }
});

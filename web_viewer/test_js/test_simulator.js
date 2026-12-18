/**
 * test_js/test_simulator.js
 * 測試對象：js/game_simulator.js (GameSimulator 類別)
 */
TestRunner.test('onBoot', 'GameSimulator: 2x2 落子、吃箱子連走與 Undo 還原', (_, t) => {
  t.assert(typeof GameSimulator === 'function', 'GameSimulator 類別必須已載入');

  // 2x2 盤面：水平邊 0~5，垂直邊 6~11。左上格由邊 0, 2, 6, 7 圍成
  const sim = new GameSimulator(2, 2);
  t.assertEq(sim.currentPlayer, 0, '初始應為 Player A (0)');

  sim.makeMove(0);
  t.assertEq(sim.currentPlayer, 1, '未閉合方格應換手給 Player B (1)');

  sim.makeMove(2);
  sim.makeMove(6);
  const res = sim.makeMove(7); // Player B 閉合左上格

  t.assert(res !== null && typeof res === 'object', '合法落子應回傳狀態物件');
  t.assertEq(res.scoreB, 1, '回傳結果中 Player B 分數應為 1');
  t.assertEq(res.nextPlayer, 1, '回傳結果中下一手應維持 Player B (1)');
  t.assertEq(sim.scoreB, 1, '模擬器實例 Player B 分數應累加為 1');
  t.assertEq(sim.currentPlayer, 1, '吃箱子後應保留回合給 Player B');

  sim.undo();
  t.assertEq(sim.scoreB, 0, 'Undo 後 Player B 分數應還原為 0');
  t.assertEq(sim.currentPlayer, 1, 'Undo 後應還原為 Player B 的回合');
});

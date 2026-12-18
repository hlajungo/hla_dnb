/**
 * test_js/test_store.js
 * 測試對象：js/viewer_store.js (ViewerStore 狀態機)
 */

// 1. 高頻不變量檢查：每次 Store 狀態變更後自動執行（通過時靜默，失敗時報錯）
TestRunner.test('onInvariant', 'ViewerStore: 單一真相來源與層級計數一致性', (ctx, t) => {
  const { store, action } = ctx;
  if (!store || !store.parser) return;

  // 檢查 loadedNodes 與 nodeMap 是否指向完全相同的物件實例
  const layerCounts = new Map();
  for (const node of store.loadedNodes) {
    t.assert(
      store.nodeMap.get(node.index) === node,
      `[${action}] 節點 #${node.index} 在 loadedNodes 與 nodeMap 中參考分裂`
    );
    layerCounts.set(node.emptyEdges, (layerCounts.get(node.emptyEdges) || 0) + 1);
  }

  // 檢查左側層級標籤的節點數統計是否與實際 loadedNodes 一致
  for (const lb of store.layerBounds) {
    const actualCount = layerCounts.get(lb.emptyEdges) || 0;
    t.assertEq(
      lb.count,
      actualCount,
      `[${action}] 層級空邊=${lb.emptyEdges} 的顯示節點數 (${lb.count}) 與實際節點數 (${actualCount}) 不符`
    );
  }

  // 檢查 Call Stack 內的節點參考是否與畫布一致
  if (store.stackManager) {
    const stack = store.stackManager.getStack();
    for (let i = 0; i < stack.length; i++) {
      const sNode = stack[i];
      t.assert(sNode !== null && sNode !== undefined, `[${action}] CallStack[${i}] 為空`);
      if (sNode) {
        t.assert(
          store.nodeMap.get(sNode.index) === sNode,
          `[${action}] CallStack[${i}] (#${sNode.index}) 與畫布 nodeMap 參考分裂`
        );
      }
    }
  }

  // 檢查選中節點與模擬器盤面在同構空間是否同步
  if (store.selectedNode && store.gameSim) {
    t.assert(
      store.nodeMap.get(store.selectedNode.index) === store.selectedNode,
      `[${action}] selectedNode (#${store.selectedNode.index}) 與 nodeMap 參考分裂`
    );
    const simCanon = store.parser.getCanonicalState(store.gameSim.currentState);
    const nodeCanon = store.parser.getCanonicalState(store.selectedNode.entry.board);
    t.assertEq(
      simCanon,
      nodeCanon,
      `[${action}] 模擬器盤面與選中節點盤面在同構空間不同步`
    );
  }
});

// 2. 端對端流程測試：模擬操作並於結束後還原乾淨的初始根節點狀態
TestRunner.test('onE2E', 'ViewerStore: 導航、多步模擬器落子 Undo 還原與初始狀態潔淨度', (store, t) => {
  if (!store || !store.parser) return;

  // 1. 驗證剛載入時的初始狀態必須僅有 1 個根節點
  t.assertEq(store.loadedNodes.length, 1, '剛導入檔案時畫布應僅有 1 個根節點');
  t.assertEq(store.nodeMap.size, 1, '剛導入檔案時 nodeMap 應僅有 1 個根節點');

  // 2. 模擬連續點擊 '>' 5 次
  for (let step = 1; step <= 5; step++) {
    const nextVid = store.currentVisitId + 1;
    if (store.parser.getEntryByVisitId(nextVid)) {
      const ok = store.jumpToVisitId(nextVid, true);
      t.assert(ok, `第 ${step} 步推進至 Visit ID #${nextVid} 應成功`);
    }
  }

  // 3. 模擬直接跳轉回根節點 (Visit ID #0)
  const jumpRootOk = store.jumpToVisitId(0, false);
  t.assert(jumpRootOk, '跳轉回 Visit ID #0 應成功');
  t.assertEq(store.currentVisitId, 0, '跳轉後 currentVisitId 應為 0');

  // 4. 模擬多步棋盤落子與 Undo 還原
  if (store.gameSim && store.selectedNode) {
    const emptyEdges = [];
    for (let i = 0; i < store.parser.numEdges && emptyEdges.length < 2; i++) {
      if ((store.gameSim.currentState & (1n << BigInt(i))) === 0n) {
        emptyEdges.push(i);
      }
    }

    if (emptyEdges.length === 2) {
      const board0 = store.gameSim.currentState;
      const player0 = store.gameSim.currentPlayer;

      store.playSimulatorMove(emptyEdges[0]);
      const board1 = store.gameSim.currentState;
      const player1 = store.gameSim.currentPlayer;
      t.assertEq(store.gameSim.edgeOwners[emptyEdges[0]], player0, '第 1 步邊歸屬應為 Player A');

      store.playSimulatorMove(emptyEdges[1]);
      t.assertEq(store.gameSim.edgeOwners[emptyEdges[1]], player1, '第 2 步邊歸屬應為 Player B');

      store.undoSimulatorMove();
      t.assertEq(store.gameSim.currentState, board1, '第 1 次 Undo 後盤面應與第 1 步後完全一致');
      t.assertEq(store.gameSim.currentPlayer, player1, '第 1 次 Undo 後應恢復第 2 步前玩家回合');
      t.assertEq(store.gameSim.edgeOwners[emptyEdges[1]], -1, '第 2 步邊應已清除');

      store.undoSimulatorMove();
      t.assertEq(store.gameSim.currentState, board0, '第 2 次 Undo 後應還原至初始盤面');
      t.assertEq(store.gameSim.currentPlayer, player0, '第 2 次 Undo 後應恢復初始玩家回合');
    }
  }

  // 5. 測試結束後清除測試產生的節點，還原乾淨的單一根節點初始狀態
  store.resetToInitialRoot(true);
  t.assertEq(store.loadedNodes.length, 1, 'E2E 測試結束後應還原為僅有 1 個根節點');
  t.assertEq(store.layerBounds.length, 1, 'E2E 測試結束後層級列表應僅有根節點層');
  t.assertEq(store.layerBounds[0].count, 1, '根節點層計數應為 1');
});

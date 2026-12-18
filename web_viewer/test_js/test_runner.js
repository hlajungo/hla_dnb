/**
 * web_viewer/test_js/test_runner.js
 * 輕量級自註冊測試引擎（對標 C++ doctest 生命週期機制）
 */
window.TestRunner = (() => {
  // 依階段儲存測試案例: Map<stage, Array<{ name: string, fn: Function }>>
  const registry = new Map([
    ['onBoot', []],
    ['onFileLoaded', []],
    ['onInvariant', []],
    ['onE2E', []]
  ]);

  let currentStats = { passed: 0, failed: 0 };

  function isStageEnabled(stage) {
    const cfg = window.APP_CONFIG;
    if (!cfg || !cfg.DEBUG_ALL) return false;
    if (stage === 'onBoot') return !!cfg.DEBUG_ON_BOOT;
    if (stage === 'onFileLoaded') return !!cfg.DEBUG_ON_FILE;
    if (stage === 'onInvariant') return !!cfg.DEBUG_INVARIANT;
    if (stage === 'onE2E') return !!cfg.DEBUG_E2E;
    return false;
  }

  return {
    /**
     * 註冊測試案例（對應 C++ TEST_CASE）
     * @param {'onBoot'|'onFileLoaded'|'onInvariant'|'onE2E'} stage 觸發時期
     * @param {string} name 測試名稱
     * @param {Function} fn 測試主體，接收 (ctx, t) 參數
     */
    test(stage, name, fn) {
      if (!registry.has(stage)) {
        throw new Error(`未知的測試生命週期階段: ${stage}`);
      }
      registry.get(stage).push({ name, fn });
    },

    /**
     * 斷言工具（對應 C++ CHECK）
     */
    assert(condition, message) {
      if (condition) {
        currentStats.passed++;
      } else {
        currentStats.failed++;
        console.error(`  ❌ [FAIL] ${message}`);
      }
    },

    assertEq(actual, expected, message) {
      if (actual === expected) {
        currentStats.passed++;
      } else {
        currentStats.failed++;
        console.error(`  ❌ [FAIL] ${message} | 預期: ${expected}, 實際: ${actual}`);
      }
    },

    /**
     * 執行指定階段的所有已註冊測試
     * @param {string} stage 生命週期階段
     * @param {any} context 傳遞給測試函式的上下文（如 store 實例）
     * @param {boolean} silentOnPass 通過時是否靜默（適合高頻觸發的 onInvariant）
     */
    runStage(stage, context = null, silentOnPass = false) {
      if (!isStageEnabled(stage)) return true;

      const cases = registry.get(stage) || [];
      if (cases.length === 0) return true;

      currentStats = { passed: 0, failed: 0 };
      const logs = [];

      for (const tc of cases) {
        const beforeFail = currentStats.failed;
        try {
          tc.fn(context, this);
        } catch (err) {
          currentStats.failed++;
          console.error(`  💥 [EXCEPTION in "${tc.name}"]`, err);
        }
        if (currentStats.failed === beforeFail) {
          logs.push(`  ✅ ${tc.name}`);
        }
      }

      if (currentStats.failed > 0 || !silentOnPass) {
        console.group(`🧪 [TestRunner:${stage}] 通過: ${currentStats.passed}, 失敗: ${currentStats.failed}`);
        logs.forEach(l => console.log(l));
        console.groupEnd();
      }

      return currentStats.failed === 0;
    },

    /**
     * 依 config.js 動態載入所有測試檔案，載入完成後自動觸發 onBoot
     * @param {string} basePath 相對於當前 HTML 的 test_js 目錄路徑
     */
    boot(basePath = '../test_js/') {
      const cfg = window.APP_CONFIG;
      if (!cfg || !cfg.DEBUG_ALL || !Array.isArray(cfg.TEST_FILES)) return;

      let loadedCount = 0;
      const total = cfg.TEST_FILES.length;
      if (total === 0) return;

      for (const file of cfg.TEST_FILES) {
        const script = document.createElement('script');
        script.src = basePath + file;
        script.onload = () => {
          loadedCount++;
          if (loadedCount === total) {
            this.runStage('onBoot');
          }
        };
        script.onerror = () => {
          console.error(`[TestRunner] 無法載入測試檔: ${script.src}`);
        };
        document.head.appendChild(script);
      }
    }
  };
})();

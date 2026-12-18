/**
 * web_viewer/config.js
 * 全域除錯開關與測試模組註冊清單
 */
window.APP_CONFIG = {
  DEBUG_ALL: true,        // 總開關：為 false 時不載入 test_js 下的任何檔案
  DEBUG_ON_BOOT: true,    // 啟動期單元測試
  DEBUG_ON_FILE: true,    // 導入檔案後的二進位結構與解析器測試
  DEBUG_INVARIANT: true,  // 每次狀態變更時的不變量檢查
  DEBUG_E2E: true,        // 導入檔案後的模擬操作測試

  // 啟用 DEBUG_ALL 時自動載入的測試檔案清單（位於 web_viewer/test_js/）
  TEST_FILES: [
    'test_simulator.js',
    'test_parser.js',
    'test_board.js',
    'test_store.js'
  ]
};

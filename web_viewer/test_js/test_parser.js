/**
 * web_viewer/test_js/test_parser.js
 * 測試對象：js/parser.js (TraceTreeParser 類別)
 * 執行時機：導入二進位追蹤檔後 (onFileLoaded)
 */
TestRunner.test('onFileLoaded', 'TraceTreeParser: Header 尺寸與 Entry 位元組對齊', (store, t) => {
  const parser = store.parser;
  t.assert(parser !== null, 'store.parser 必須已初始化');
  t.assert(parser.header.h > 0 && parser.header.w > 0, `盤面尺寸必須大於 0 (${parser.header.h}x${parser.header.w})`);
  t.assert(parser.entrySize > 0, `entrySize 必須大於 0 (${parser.entrySize})`);
  t.assert(parser.buffer.byteLength >= parser.headerSize, '檔案總長度不可小於 headerSize');
  t.assertEq(
    (parser.buffer.byteLength - parser.headerSize) % parser.entrySize,
    0,
    '檔案資料區位元組數必須為 entrySize 的整數倍'
  );
});

TestRunner.test('onFileLoaded', 'TraceTreeParser: 8-fold 同構映射雙射一致性', (store, t) => {
  const parser = store.parser;
  for (let tr = 0; tr < parser.transforms.length; tr++) {
    const tMap = parser.transforms[tr];
    const invMap = parser.invTransforms[tr];
    t.assertEq(tMap.length, parser.numEdges, `Transform[${tr}] 長度須等於 numEdges`);

    for (let e = 0; e < parser.numEdges; e++) {
      const mapped = tMap[e];
      t.assert(mapped >= 0 && mapped < parser.numEdges, `Transform[${tr}][${e}] 索引越界: ${mapped}`);
      t.assertEq(invMap[mapped], e, `Transform[${tr}] 反向映射不一致: inv[${mapped}] !== ${e}`);
    }
  }
});

TestRunner.test('onFileLoaded', 'TraceTreeParser: MappingTable 分桶遞增與二分搜尋前提', (store, t) => {
  const parser = store.parser;
  let lastStart = -1;

  for (let empty = 0; empty <= parser.numEdges; empty++) {
    const bucket = parser.getBucketRange(empty);
    if (!bucket) continue;

    t.assert(bucket.start > lastStart, `Bucket[empty=${empty}] start (${bucket.start}) 須大於前一層 (${lastStart})`);
    t.assert(bucket.end < parser.totalEntries, `Bucket[empty=${empty}] end (${bucket.end}) 越界`);
    lastStart = bucket.start;

    // 抽檢桶內 board 是否嚴格升序排列
    let prevBoard = -1n;
    const step = Math.max(1, Math.floor(bucket.count / 20));
    for (let idx = bucket.start; idx <= bucket.end; idx += step) {
      const entry = parser.getEntry(idx);
      t.assert(entry.board > prevBoard, `Bucket[empty=${empty}] 內部未按 board 升序排列 (index=${idx})`);
      prevBoard = entry.board;
    }
  }
});

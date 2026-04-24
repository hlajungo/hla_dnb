#pragma once
#include <QtWidgets/QGraphicsEffect>
#include <QtWidgets/QLabel>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include <vector>
// --- 環形緩衝區 (保留原邏輯) ---
template<typename T> class CircularBuf {
  std::vector<T> buffer;
  int front= 0;
  int back= 0;
  int capacity;
public:
  explicit CircularBuf(int cap): buffer(cap + 1), capacity(cap + 1) {}
  bool empty() const { return front == back; }
  bool full() const { return (back + 1) % capacity == front; }
  int size() const { return (back - front + capacity) % capacity; }
  void push_back(const T& val) {
    if(full()) front= (front + 1) % capacity; // 自動覆蓋最舊
    buffer[back]= val;
    back= (back + 1) % capacity;
  }
  void pop_front() {
    if(!empty()) front= (front + 1) % capacity;
  }
  void clear() { front= back= 0; }
  // 迭代器
  class iterator {
    const CircularBuf* buf;
    int idx;
    int remaining;
  public:
    iterator(const CircularBuf* b, int i, int r): buf(b), idx(i), remaining(r) {}
    bool operator!=(const iterator& other) const { return remaining != other.remaining; }
    const T& operator*() const { return buf->buffer[idx]; }
    iterator& operator++() {
      idx= (idx + 1) % buf->capacity;
      --remaining;
      return *this;
    }
  };
  iterator begin() const { return iterator(this, front, size()); }
  iterator end() const { return iterator(this, 0, 0); }
};
// --- 新版 MessageBox (繼承 QWidget) ---
class MessageBox: public QWidget {
  Q_OBJECT
public:
  explicit MessageBox(QWidget* parent= nullptr, int maxLines= 100, QString title= "Logs")
      : QWidget(parent), m_maxLines(maxLines), m_buffer(maxLines) {
    // 1. 設定視窗屬性
    // 設定固定大小或最小大小 (可根據需要調整)
    resize(300, 250);
    // 2. 佈局管理
    auto* layout= new QVBoxLayout(this);
    layout->setContentsMargins(1, 1, 1, 1); // 留一點邊框線
    layout->setSpacing(0);                  // 標題和內容緊貼
    // 3. 標題欄 (用 Label 模擬)
    m_titleLabel= new QLabel(title, this);
    m_titleLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_titleLabel->setFixedHeight(25); // 固定標題高度
    // 4. 文字內容區
    m_textEdit= new QTextEdit(this);
    m_textEdit->setReadOnly(true);
    m_textEdit->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    // 5. 加入佈局
    layout->addWidget(m_titleLabel);
    layout->addWidget(m_textEdit);
    // 6. 套用樣式 (模擬原來的深色風格)
    applyStyles();
    // 7. (可選) 增加陰影效果讓它更有浮動感
    // auto* shadow = new QGraphicsDropShadowEffect(this);
    // shadow->setBlurRadius(10);
    // shadow->setColor(QColor(0, 0, 0, 100));
    // shadow->setOffset(0, 2);
    // setGraphicsEffect(shadow);
  }
  // 提供原本的 append 介面
  void append(const QString& msg) {
    // 判斷是否在最底部 (為了自動捲動)
    QScrollBar* sb= m_textEdit->verticalScrollBar();
    bool atBottom= (sb->value() >= (sb->maximum() - 5));
    m_buffer.push_back(msg);
    // 優化：如果緩衝區還沒滿，直接加；滿了就重繪 (避免文字無限增長佔用記憶體)
    if(m_buffer.size() < m_maxLines) {
      m_textEdit->append(msg);
    } else {
      fullRefresh();
      // 刷新後因為內容變動，需要強制捲到底部
      if(atBottom) atBottom= true;
    }
    // 自動捲動
    if(atBottom) { sb->setValue(sb->maximum()); }
  }
  void clearAll() {
    m_buffer.clear();
    m_textEdit->clear();
  }
  // 設定標題文字
  void setText(const QString& text) {
    // 為了通用性，這裡如果不只是 Log，可以當作顯示一般訊息
    // 這裡示範簡單的 append，或者你可以改用 setText 來顯示單條訊息
    append(text);
  }
private:
  void fullRefresh() {
    m_textEdit->clear();
    // 利用 range-based for loop 遍歷 CircularBuf
    for(const auto& line: m_buffer) { m_textEdit->append(line); }
  }
  void applyStyles() {
    // 整體背景與邊框
    this->setStyleSheet(R"(
            QWidget {
                background-color: #2d2d2d; 
                border: 1px solid #3c3c3c;
                border-radius: 4px;
            }
            QLabel {
                background-color: #2d2d2d;
                color: #cccccc;
                font-weight: bold;
                padding-left: 8px;
                border: none;
                border-bottom: 1px solid #3c3c3c;
                border-radius: 0px; /* Label 不要有圓角以免與視窗圓角衝突 */
            }
            QTextEdit {
                background-color: #1e1e1e;
                color: #d4d4d4;
                border: none;
                font-family: 'Consolas', 'Monospace';
                font-size: 12px;
                border-bottom-left-radius: 4px;
                border-bottom-right-radius: 4px;
            }
            QScrollBar:vertical {
                width: 8px;
                background: #2d2d2d;
                margin: 0px;
            }
            QScrollBar::handle:vertical {
                background: #555555;
                min-height: 20px;
                border-radius: 4px;
            }
            QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
                height: 0px;
            }
        )");
  }
private:
  int m_maxLines;
  CircularBuf<QString> m_buffer;
  QLabel* m_titleLabel;
  QTextEdit* m_textEdit;
};

#pragma once
#include <QtWidgets/QGraphicsEffect>
#include <QtWidgets/QLabel>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include <vector>
// --- 環形緩衝區 (保留原邏輯，更改命名規範) ---
template<typename T> class Circular_buf {
  std::vector<T> buffer;
  int front= 0;
  int back= 0;
  int capacity;
public:
  explicit Circular_buf(int cap): buffer(cap + 1), capacity(cap + 1) {}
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
  // 迭代器 (保持標準小寫，以支援範圍 for 迴圈)
  class iterator {
    const Circular_buf* buf;
    int idx;
    int remaining;
  public:
    iterator(const Circular_buf* b, int i, int r): buf(b), idx(i), remaining(r) {}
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
// --- 新版 Message_box (繼承 QWidget) ---
class Message_box: public QWidget {
  Q_OBJECT
public:
  explicit Message_box(
      QWidget* parent= nullptr, int max_lines= 100, QString title= "Logs")
      : QWidget(parent), m_max_lines(max_lines), m_buffer(max_lines) {
    // 1. 設定視窗屬性
    // 設定固定大小或最小大小 (可根據需要調整)
    resize(300, 250);
    // 2. 佈局管理
    auto* layout= new QVBoxLayout(this);
    layout->setContentsMargins(1, 1, 1, 1); // 留一點邊框線
    layout->setSpacing(0);                  // 標題和內容緊貼
    // 3. 標題欄 (用 Label 模擬)
    m_title_label= new QLabel(title, this);
    m_title_label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_title_label->setFixedHeight(25); // 固定標題高度
    // 4. 文字內容區
    m_text_edit= new QTextEdit(this);
    m_text_edit->setReadOnly(true);
    m_text_edit->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    // 5. 加入佈局
    layout->addWidget(m_title_label);
    layout->addWidget(m_text_edit);
    // 6. 套用樣式 (模擬原來的深色風格)
    apply_styles();
  }
  // 提供原本的 append 介面
  void append(const QString& msg) {
    // 判斷是否在最底部 (為了自動捲動)
    QScrollBar* sb= m_text_edit->verticalScrollBar();
    bool at_bottom= (sb->value() >= (sb->maximum() - 5));
    m_buffer.push_back(msg);
    // 優化：如果緩衝區還沒滿，直接加；滿了就重繪 (避免文字無限增長佔用記憶體)
    if(m_buffer.size() < m_max_lines) {
      m_text_edit->append(msg);
    } else {
      full_refresh();
      // 刷新後因為內容變動，需要強制捲到底部
      if(at_bottom) at_bottom= true;
    }
    // 自動捲動
    if(at_bottom) { sb->setValue(sb->maximum()); }
  }
  void clear_all() {
    m_buffer.clear();
    m_text_edit->clear();
  }
  // 設定標題文字
  void set_text(const QString& text) { append(text); }
private:
  void full_refresh() {
    m_text_edit->clear();
    // 利用 range-based for loop 遍歷 Circular_buf
    for(const auto& line: m_buffer) { m_text_edit->append(line); }
  }
  void apply_styles() {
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
  int m_max_lines;
  Circular_buf<QString> m_buffer;
  QLabel* m_title_label;
  QTextEdit* m_text_edit;
};

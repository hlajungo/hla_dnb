#pragma once
#include "QtCore/qnamespace.h"
#include <Game_state.hpp> // dots_and_boxes 專案，提供常數與位元板邏輯
#include <QtGui/QPainterPath>
#include <QtGui/QResizeEvent>
#include <QtWidgets/QGraphicsEllipseItem>
#include <QtWidgets/QGraphicsObject>
#include <QtWidgets/QGraphicsRectItem>
#include <QtWidgets/QGraphicsScene>
#include <QtWidgets/QGraphicsSimpleTextItem>
#include <QtWidgets/QGraphicsView>
static constexpr int BOX_SIZE= 80;
static constexpr int DOT_SIZE= 8;
// 格子 UI 類
class Box_item: public QGraphicsObject {
  Q_OBJECT
private:
  QRectF rect;
  QColor color= Qt::white;
public:
  Box_item(int x, int y, int size): rect(x, y, size, size) {
    // 關閉互動
    setFlag(QGraphicsItem::ItemIsSelectable, false);
  }
  void set_color(const QColor& c) {
    color= c;
    update();
  }
  QRectF boundingRect() const override { return rect; }
protected:
  // 覆寫 Qt 繪圖邏輯
  void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override {
    painter->setPen(Qt::NoPen);
    painter->setBrush(color);
    painter->drawRect(rect);
  }
};
// 邊界 UI 類
class Edge_item: public QGraphicsObject {
  Q_OBJECT
public:
  int m_edge_id;
  QPointF p1, p2;
  QColor color= Qt::white;
  Edge_item(int edge_id, QPointF start, QPointF end)
      : m_edge_id(edge_id), p1(start), p2(end) {
    setFlag(QGraphicsItem::ItemIsSelectable);
    // 開啟滑鼠懸停效果
    setAcceptHoverEvents(true);
  }
  void set_color(const QColor& c) {
    color= c;
    update();
  }
  int get_id() const { return m_edge_id; }
signals:
  void edge_clicked(int edge_id);
public:
  // 覆寫滑鼠點擊事件
  void mousePressEvent(QGraphicsSceneMouseEvent* event) override {
    emit edge_clicked(m_edge_id);
    QGraphicsObject::mousePressEvent(event);
  }
  // 增加滑鼠懸停效果
  void hoverEnterEvent(QGraphicsSceneHoverEvent* event) override {
    if(color == Qt::white) setCursor(Qt::PointingHandCursor);
    QGraphicsObject::hoverEnterEvent(event);
  }
  void hoverLeaveEvent(QGraphicsSceneHoverEvent* event) override {
    setCursor(Qt::ArrowCursor);
    QGraphicsObject::hoverLeaveEvent(event);
  }
  // 碰撞箱判定
  QRectF boundingRect() const override {
    return QRectF(p1, p2).normalized().adjusted(-10, -10, 10, 10);
  }
  // 繪圖範圍擴展，增加點擊容錯
  QPainterPath shape() const override {
    QPainterPath path;
    path.moveTo(p1);
    path.lineTo(p2);
    QPainterPathStroker stroker;
    stroker.setWidth(20);
    return stroker.createStroke(path);
  }
  void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override {
    painter->setPen(QPen(color, 4, Qt::SolidLine, Qt::RoundCap));
    painter->drawLine(p1, p2);
  }
};
// 棋盤本體 UI 類
class Board_item: public QGraphicsObject {
  Q_OBJECT
public:
  std::vector<Edge_item*> edges;
  std::vector<Box_item*> boxes;
  Board_item() {
    // 1. 繪製格子 (Boxes)
    for(int row= 0; row < BOARD_H; row++) {
      for(int col= 0; col < BOARD_W; col++) {
        int x= col * BOX_SIZE;
        int y= row * BOX_SIZE;
        Box_item* b= new Box_item(0, 0, BOX_SIZE);
        b->setPos(x, y);
        b->setParentItem(this);
        b->setZValue(0); // 置於底層
        boxes.push_back(b);
      }
    }
    // 2. 繪製橫向邊 (Horizontal Edges)
    edges.resize(NUM_EDGES, nullptr);
    for(int row= 0; row <= BOARD_H; row++) {
      for(int col= 0; col < BOARD_W; col++) {
        int id= game_logic::move_to_edge(row, col, false);
        int x= col * BOX_SIZE;
        int y= row * BOX_SIZE;
        Edge_item* h= new Edge_item(id, QPointF(0, 0), QPointF(BOX_SIZE, 0));
        h->setPos(x, y);
        h->setParentItem(this);
        h->setZValue(1);
        connect(h, &Edge_item::edge_clicked, this, &Board_item::edge_clicked);
        edges[id]= h;
      }
    }
    // 3. 繪製縱向邊 (Vertical Edges)
    for(int row= 0; row < BOARD_H; row++) {
      for(int col= 0; col <= BOARD_W; col++) {
        int id= game_logic::move_to_edge(row, col, true);
        int x= col * BOX_SIZE;
        int y= row * BOX_SIZE;
        Edge_item* v= new Edge_item(id, QPointF(0, 0), QPointF(0, BOX_SIZE));
        v->setPos(x, y);
        v->setParentItem(this);
        v->setZValue(1);
        connect(v, &Edge_item::edge_clicked, this, &Board_item::edge_clicked);
        edges[id]= v;
      }
    }
    // 4. 繪製點 (純裝飾，位於最上層)
    for(int i= 0; i <= BOARD_H; i++) {
      for(int j= 0; j <= BOARD_W; j++) {
        int x= j * BOX_SIZE;
        int y= i * BOX_SIZE;
        auto* dot= new QGraphicsEllipseItem(
            -DOT_SIZE / 2.0, -DOT_SIZE / 2.0, DOT_SIZE, DOT_SIZE);
        dot->setBrush(Qt::black);
        dot->setPen(Qt::NoPen);
        dot->setParentItem(this);
        dot->setPos(x, y);
        dot->setZValue(2);
      }
    }
  }
  // 透過 bitboard 更新狀態
  void update_state(const Game_state& game, int last_edge, bool is_gained_box) {
    const QColor red= QColor(220, 0, 0);
    const QColor blue= QColor(0, 122, 255);
    // 判斷上一步是誰下的，因為 current_player 是布林值，這裡先轉為整數邏輯
    int prev_player= game.current_player;
    if(!is_gained_box) { prev_player= 1 - prev_player; }
    QColor color= (prev_player == 0) ? red : blue;
    // 1. 塗色邊界
    if(last_edge >= 0 && last_edge < (int)edges.size() && edges[last_edge]) {
      edges[last_edge]->set_color(color);
    }
    // 2. 塗色格子 (若有佔領，透過遮罩判定格子是否完成)
    if(is_gained_box && last_edge >= 0) {
      auto [a, b]= game_logic::edge_to_box(last_edge);
      if(a >= 0 && (game.edges & game_logic::box_masks[a]) == game_logic::box_masks[a]) {
        boxes[a]->set_color(color);
      }
      if(b >= 0 && (game.edges & game_logic::box_masks[b]) == game_logic::box_masks[b]) {
        boxes[b]->set_color(color);
      }
    }
  }
  void undo_state(int edge) {
    edges[edge]->set_color(Qt::white);
    auto [b1, b2]= game_logic::edge_to_box(edge);
    if(b1 != -1) { boxes[b1]->set_color(Qt::white); }
    if(b2 != -1) { boxes[b2]->set_color(Qt::white); }
  }
  void reset_board() {
    const QColor white= QColorConstants::White;
    for(size_t i= 0; i < edges.size(); ++i) { edges[i]->set_color(white); }
    for(size_t i= 0; i < boxes.size(); ++i) { boxes[i]->set_color(white); }
  }
  // 根據 bitboard 重載整個盤面
  void load_board(const Game_state& game) {
    reset_board();
    for(size_t i= 0; i < edges.size(); ++i) {
      if(game_logic::test_bit(game.edges, i)) { edges[i]->set_color(Qt::lightGray); }
    }
    for(size_t i= 0; i < boxes.size(); ++i) {
      if((game.edges & game_logic::box_masks[i]) == game_logic::box_masks[i]) {
        boxes[i]->set_color(Qt::lightGray);
      }
    }
  }
  QRectF boundingRect() const override {
    return QRectF(0, 0, BOARD_W * BOX_SIZE, BOARD_H * BOX_SIZE);
  }
  void paint(QPainter*, const QStyleOptionGraphicsItem*, QWidget*) override {}
signals:
  void edge_clicked(int edge_id);
public:
  QPointF get_edge_center_scene_pos(int edge_id) const {
    if(edge_id >= 0 && edge_id < (int)edges.size() && edges[edge_id]) {
      return edges[edge_id]->scenePos() + edges[edge_id]->boundingRect().center();
    }
    return QPointF();
  }
};
// 對外的棋盤 Widget
class Board_widget: public QGraphicsView {
  Q_OBJECT
public:
  explicit Board_widget(QWidget* parent= nullptr): QGraphicsView(parent) {
    m_scene= new QGraphicsScene(this);
    setScene(m_scene);
    // 設定 View 屬性
    setRenderHint(QPainter::Antialiasing);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setAlignment(Qt::AlignCenter);
    setFrameShape(QFrame::NoFrame);
    setMouseTracking(true);
    m_scene->clear();
    m_overlays.clear();
    m_board_item= new Board_item();
    m_scene->addItem(m_board_item);
    // 轉接信號
    connect(m_board_item, &Board_item::edge_clicked, this, &Board_widget::edge_clicked);
    m_scene->setSceneRect(m_board_item->boundingRect());
    fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);
  }
signals:
  void edge_clicked(int edge_id);
public slots:
  void update_game_state(const Game_state& game, int last_edge, bool is_gained_box) {
    if(m_board_item) { m_board_item->update_state(game, last_edge, is_gained_box); }
  }
  void undo_state(int edge) {
    if(m_board_item) { m_board_item->undo_state(edge); }
  }
  void reset_board() {
    if(m_board_item) { m_board_item->reset_board(); }
  }
  void load_board(const Game_state& game) {
    if(m_board_item) { m_board_item->load_board(game); }
  }
  // 提供給 Solver 的文字標記覆蓋功能
  void show_edge_overlay(int edge_id, const QString& text, QColor color= Qt::black) {
    if(!m_board_item) return;
    QPointF pos= m_board_item->get_edge_center_scene_pos(edge_id);
    auto* text_item= m_scene->addSimpleText(text);
    QFont f= text_item->font();
    f.setBold(true);
    f.setPixelSize(BOX_SIZE / 3);
    text_item->setFont(f);
    text_item->setBrush(color);
    QRectF b= text_item->boundingRect();
    text_item->setPos(pos.x() - b.width() / 2, pos.y() - b.height() / 2);
    text_item->setZValue(10);
    m_overlays.append(text_item);
  }
  void clear_overlays() {
    for(auto* item: m_overlays) {
      if(m_scene->items().contains(item)) { m_scene->removeItem(item); }
      delete item;
    }
    m_overlays.clear();
  }
protected:
  // 自動適應視窗縮放
  void resizeEvent(QResizeEvent* event) override {
    QGraphicsView::resizeEvent(event);
    if(m_scene) {
      QRectF rect= m_scene->sceneRect();
      qreal padding= 20.0;
      QRectF padded_rect= rect.adjusted(-padding, -padding, padding, padding);
      fitInView(padded_rect, Qt::KeepAspectRatio);
    }
  }
private:
  QGraphicsScene* m_scene;
  Board_item* m_board_item= nullptr;
  QList<QGraphicsItem*> m_overlays;
};

#pragma once
#include "QtCore/qnamespace.h"
#include <QtGui/QPainterPath>
#include <QtGui/QResizeEvent>
#include <QtWidgets/QGraphicsEllipseItem>
#include <QtWidgets/QGraphicsObject>
#include <QtWidgets/QGraphicsRectItem>
#include <QtWidgets/QGraphicsScene>
#include <QtWidgets/QGraphicsSimpleTextItem>
#include <QtWidgets/QGraphicsView>
#include <game.hpp> // dots_and_boxes 專案，提供常數
static constexpr int BOX_SIZE= 80;
static constexpr int DOT_SIZE= 8;
/*
 */
class Box: public QGraphicsObject {
  Q_OBJECT
private:
  QRectF rect;
  QColor color= Qt::white;
public:
  Box(int x, int y, int size): rect(x, y, size, size) {
    // Not interact
    setFlag(QGraphicsItem::ItemIsSelectable, false);
  }
  void setColor(const QColor& c) {
    color= c;
    update();
  }
  QRectF boundingRect() const override { return rect; }
protected:
  void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override {
    painter->setPen(Qt::NoPen);
    painter->setBrush(color);
    painter->drawRect(rect);
  }
};
/*
 */
class EdgeItem: public QGraphicsObject {
  Q_OBJECT
public:
  int m_edgeId;
  QPointF p1, p2;
  QColor color= Qt::white;
  EdgeItem(int edgeId, QPointF start, QPointF end): m_edgeId(edgeId), p1(start), p2(end) {
    setFlag(QGraphicsItem::ItemIsSelectable);
    // 滑鼠懸停效果
    setAcceptHoverEvents(true);
  }
  void setColor(const QColor& c) {
    color= c;
    update();
  }
  int get_id() const { return m_edgeId; }
signals:
  void clicked(int edgeId);
public:
  void mousePressEvent(QGraphicsSceneMouseEvent* event) override {
    emit clicked(m_edgeId);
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
  // 碰撞箱
  QRectF boundingRect() const override {
    return QRectF(p1, p2).normalized().adjusted(-10, -10, 10, 10);
  }
  // 繪圖範圍
  QPainterPath shape() const override {
    QPainterPath path;
    path.moveTo(p1);
    path.lineTo(p2);
    QPainterPathStroker stroker;
    stroker.setWidth(20); // 擴大點擊範圍
    return stroker.createStroke(path);
  }
  void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override {
    // 先畫黑底
    //painter->setPen(QPen(Qt::black, 4, Qt::SolidLine, Qt::RoundCap));
    //painter->drawLine(p1, p2);
    // 再畫顏色 (如果是白色，看起來就像空的)
    //if(color != Qt::white) {
    painter->setPen(QPen(color, 4, Qt::SolidLine, Qt::RoundCap));
    painter->drawLine(p1, p2);
    //}
  }
};
/*
 */
class BoardItem: public QGraphicsObject {
  Q_OBJECT
public:
  std::vector<EdgeItem*> edges;
  std::vector<Box*> boxes;
  BoardItem() {
    // 1. Draw Boxes
    for(int row= 0; row < BOARD_H; row++) {
      for(int col= 0; col < BOARD_W; col++) {
        int x= col * BOX_SIZE;
        int y= row * BOX_SIZE;
        Box* b= new Box(0, 0, BOX_SIZE);
        b->setPos(x, y);
        b->setParentItem(this);
        b->setZValue(0); // 底層
        boxes.push_back(b);
      }
    }
    // 2. Draw Horizontal Edges (ID: 0 ~ NUM_H_EDGES-1)
    edges.resize(NUM_EDGES, nullptr);
    for(int row= 0; row <= BOARD_H; row++) {
      for(int col= 0; col < BOARD_W; col++) {
        int id= Game_logic::move_to_edge(row, col, false);
        int x= col * BOX_SIZE;
        int y= row * BOX_SIZE;
        EdgeItem* h= new EdgeItem(id, QPointF(0, 0), QPointF(BOX_SIZE, 0));
        h->setPos(x, y);
        h->setParentItem(this);
        h->setZValue(1);
        // 統一信號
        connect(h, &EdgeItem::clicked, this, &BoardItem::edgeClicked);
        edges[id]= h;
      }
    }
    // 3. Draw Vertical Edges (ID: NUM_H_EDGES ~ Total)
    for(int row= 0; row < BOARD_H; row++) {
      for(int col= 0; col <= BOARD_W; col++) {
        int id= Game_logic::move_to_edge(row, col, true);
        int x= col * BOX_SIZE;
        int y= row * BOX_SIZE;
        EdgeItem* v= new EdgeItem(id, QPointF(0, 0), QPointF(0, BOX_SIZE));
        v->setPos(x, y);
        v->setParentItem(this);
        v->setZValue(1);
        connect(v, &EdgeItem::clicked, this, &BoardItem::edgeClicked);
        edges[id]= v;
      }
    }
    // 5. Draw Dots (純裝飾)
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
        // 最上層
        dot->setZValue(2);
      }
    }
  }
  // 使用 Game_state 更新
  void updateState(const Game_state& game, int lastEdge, bool isGainedBox) {
    const QColor red= QColor(220, 0, 0);
    const QColor blue= QColor(0, 122, 255);
    // 判斷上一步是誰下的
    // 如果 gaining box，當前玩家沒變，所以上一步就是當前玩家
    // 如果沒 gaining box，當前玩家換了，所以上一步是對方
    int prevPlayer= game.current_player;
    if(!isGainedBox) { prevPlayer= 1 - prevPlayer; }
    QColor color= (prevPlayer == 0) ? red : blue;
    // 1. 塗邊
    if(lastEdge >= 0 && lastEdge < (int)edges.size() && edges[lastEdge]) {
      edges[lastEdge]->setColor(color);
    }
    // 2. 塗格子 (如果有佔領)
    if(isGainedBox && lastEdge >= 0) {
      auto [a, b]= Game_logic::edge_to_box(lastEdge);
      if(a >= 0 && game.boxes_captured[a]) boxes[a]->setColor(color);
      if(b >= 0 && game.boxes_captured[b]) boxes[b]->setColor(color);
    }
  }
  void undoState(int edge) {
    // 1. 塗邊
    edges[edge]->setColor(Qt::white);
    // 2. 塗格子，直接圖白色
    auto [b1, b2]= Game_logic::edge_to_box(edge);
    if(b1 != -1) { boxes[b1]->setColor(Qt::white); }
    if(b2 != -1) { boxes[b2]->setColor(Qt::white); }
  }
  void resetBoard() {
    const QColor white= QColorConstants::White;
    for(size_t i= 0; i < edges.size(); ++i) { edges[i]->setColor(white); }
    for(size_t i= 0; i < boxes.size(); ++i) { boxes[i]->setColor(white); }
  }
  void loadBoard(const Game_state& game) {
    resetBoard();
    for(size_t i= 0; i < edges.size(); ++i) {
      if(game.edges[i] == 1) { edges[i]->setColor(Qt::lightGray); }
    }
    for(size_t i= 0; i < boxes.size(); ++i) {
      if(game.boxes_captured[i] == 1) { boxes[i]->setColor(Qt::lightGray); }
    }
  }
  QRectF boundingRect() const override {
    return QRectF(0, 0, BOARD_W * BOX_SIZE, BOARD_H * BOX_SIZE);
  }
  void paint(QPainter*, const QStyleOptionGraphicsItem*, QWidget*) override {}
signals:
  void edgeClicked(int edgeId);
public:
  // 獲取邊在 Scene 中的中心座標
  QPointF getEdgeCenterScenePos(int edgeId) const {
    if(edgeId >= 0 && edgeId < (int)edges.size() && edges[edgeId]) {
      // mapToScene 把 Item 內部的 (0,0) 轉成 Scene 座標
      // EdgeItem 的中心大約是 p1 和 p2 的中間
      QLineF line(edges[edgeId]->pos(),
          edges[edgeId]->pos() + (edges[edgeId]->boundingRect().center()));
      // 簡化：因為 EdgeItem 繪製是從 (0,0) 到 (Len,0) 或 (0,Len)
      // 直接拿 Item 的中心點
      return edges[edgeId]->scenePos() + edges[edgeId]->boundingRect().center();
    }
    return QPointF();
  }
};
// Board Widget
// 對外唯一的接口類別
class BoardWidget: public QGraphicsView {
  Q_OBJECT
public:
  explicit BoardWidget(QWidget* parent= nullptr): QGraphicsView(parent) {
    // Scene
    m_scene= new QGraphicsScene(this);
    setScene(m_scene);
    // View
    setRenderHint(QPainter::Antialiasing);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setAlignment(Qt::AlignCenter);
    setFrameShape(QFrame::NoFrame); // 無邊框風格
    // 允許滑鼠追蹤 (為了 hover 效果)
    setMouseTracking(true);
    // Init Board
    m_scene->clear();
    m_overlays.clear();
    m_boardItem= new BoardItem();
    m_scene->addItem(m_boardItem);
    // 傳遞 edgeClicked 信號
    connect(m_boardItem, &BoardItem::edgeClicked, this, &BoardWidget::edgeClicked);
    // 更新 Scene 大小
    m_scene->setSceneRect(m_boardItem->boundingRect());
    fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);
  }
signals:
  void edgeClicked(int edgeId);
public slots:
  // wrapper for boarditem
  void updateGameState(const Game_state& game, int lastEdge, bool isGainedBox) {
    if(m_boardItem) { m_boardItem->updateState(game, lastEdge, isGainedBox); }
  }
  void undoState(int edge) {
    if(m_boardItem) { m_boardItem->undoState(edge); }
  }
  void resetBoard() {
    if(m_boardItem) { m_boardItem->resetBoard(); }
  }
  void loadBoard(const Game_state& game) {
    if(m_boardItem) { m_boardItem->loadBoard(game); }
  }
  // --- Solver 用接口 (Overlay) ---
  void showEdgeOverlay(int edgeId, const QString& text, QColor color= Qt::black) {
    if(!m_boardItem) return;
    QPointF pos= m_boardItem->getEdgeCenterScenePos(edgeId);
    auto* textItem= m_scene->addSimpleText(text);
    // 設定字體
    QFont f= textItem->font();
    f.setBold(true);
    f.setPixelSize(BOX_SIZE / 3); // 字體大小隨格子大小調整
    textItem->setFont(f);
    textItem->setBrush(color);
    // 置中
    QRectF b= textItem->boundingRect();
    textItem->setPos(pos.x() - b.width() / 2, pos.y() - b.height() / 2);
    // 確保在最上層
    textItem->setZValue(10);
    m_overlays.append(textItem);
  }
  void clearOverlays() {
    for(auto* item: m_overlays) {
      if(m_scene->items().contains(item)) { m_scene->removeItem(item); }
      delete item;
    }
    m_overlays.clear();
  }
protected:
  // 自動縮放功能
  void resizeEvent(QResizeEvent* event) override {
    QGraphicsView::resizeEvent(event);
    if(m_scene) {
      // 向外擴張 20 pixel (或是大於你線條寬度的一半)
      QRectF rect= m_scene->sceneRect();
      qreal padding= 20.0;
      QRectF paddedRect= rect.adjusted(-padding, -padding, padding, padding);
      // 讓 fitInView 把 20px 的空白包進去，避免貼邊切掉
      fitInView(paddedRect, Qt::KeepAspectRatio);
    }
  }
private:
  QGraphicsScene* m_scene;
  BoardItem* m_boardItem= nullptr;
  QList<QGraphicsItem*> m_overlays; // 追蹤 Overlay 物件以便清除
};

#pragma once
//#include <QtWidgets/QGraphicsScene>
#include <QtWidgets/QGraphicsRectItem>
#include <QtWidgets/QGraphicsView>
#include <config.hpp>
#include <game.hpp>
static constexpr int BOX= 80; // box size
static constexpr int DOT= 8;  // dot size
/*
 */
class Box: public QGraphicsObject {
  Q_OBJECT
private:
  int row, col;
  QRectF rect;
  QColor color= Qt::white;
public:
  Box(int row, int col, int x, int y, int size)
      : row(row), col(col), rect(x, y, size, size) {
    // 設置可點擊
    setFlag(QGraphicsItem::ItemIsSelectable);
  }
  // 修改顏色後重新繪製
  void setColor(const QColor& c) {
    color= c;
    update();
  }
  QRectF boundingRect() const override { return rect; }
protected:
  void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override {
    painter->setPen(QPen(Qt::black, 2));
    painter->setBrush(color);
    painter->drawRect(rect);
  }
  //void mousePressEvent(QGraphicsSceneMouseEvent* event) override {
  //std::cout << "Box clicked at (" << row << "," << col << ")" << std::endl;
  //QGraphicsObject::mousePressEvent(event);
  //}
};
/*
 */
class HEdge: public QGraphicsObject {
  Q_OBJECT
private:
  int row, col;
  QPointF p1, p2;
  QColor color= Qt::white;
public:
  HEdge(int row, int col, int x1, int y, int x2)
      : row(row), col(col), p1(x1, y), p2(x2, y) {
    setFlag(QGraphicsItem::ItemIsSelectable);
  }
  void setColor(const QColor& c) {
    color= c;
    update();
  }
protected:
  void mousePressEvent(QGraphicsSceneMouseEvent* event) override {
    emit clicked(Game_logic::move_to_edge(row, col, false));
    //std::cout << "HEdge clicked at (" << row << "," << col << ")" << std::endl;
    QGraphicsObject::mousePressEvent(event);
  }
  // 設置繪圖更新區域
  QRectF boundingRect() const override {
    return QRectF(p1, p2).normalized().adjusted(-10, -10, 10, 10);
  }
  // 設置精確碰撞箱
  QPainterPath shape() const override {
    // 建立一條線，並左右拓張各 10 單位
    QPainterPath path;
    path.moveTo(p1);
    path.lineTo(p2);
    QPainterPathStroker stroker;
    stroker.setWidth(20);
    return stroker.createStroke(path);
  }
  // 設定繪圖函數
  void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override {
    painter->setPen(QPen(Qt::black, 4));
    painter->drawLine(p1, p2);
    painter->setPen(QPen(color, 4));
    painter->drawLine(p1, p2);
  }
signals:
  void clicked(int idx);
};
/*
 */
class VEdge: public QGraphicsObject {
  Q_OBJECT
private:
  int row, col;
  QPointF p1, p2;
  QColor color= Qt::white; // default
public:
  VEdge(int row, int col, int x, int y1, int y2)
      : row(row), col(col), p1(x, y1), p2(x, y2) {
    setFlag(QGraphicsItem::ItemIsSelectable);
  }
  void setColor(const QColor& c) {
    color= c;
    update(); // 通知重繪
  }
protected:
  void mousePressEvent(QGraphicsSceneMouseEvent* event) override {
    emit clicked(Game_logic::move_to_edge(row, col, true));
    //std::cout << "VEdge clicked at (" << row << "," << col << ")" << std::endl;
    QGraphicsObject::mousePressEvent(event);
  }
  QRectF boundingRect() const override {
    return QRectF(p1, p2).normalized().adjusted(-10, -10, 10, 10);
  }
  QPainterPath shape() const override {
    QPainterPath path;
    path.moveTo(p1);
    path.lineTo(p2);
    QPainterPathStroker stroker;
    stroker.setWidth(20);
    return stroker.createStroke(path);
  }
  void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override {
    painter->setPen(QPen(Qt::black, 4)); // 外框越厚可視感越明顯
    painter->drawLine(p1, p2);
    painter->setPen(QPen(color, 4));
    painter->drawLine(p1, p2);
  }
signals:
  void clicked(int idx);
};
/*
 */
class Board: public QGraphicsObject {
  Q_OBJECT
public:
  std::vector<HEdge*> hedges;
  std::vector<VEdge*> vedges;
  std::vector<Box*> boxes;
private:
  int last_idx= -1;
  bool last_is_blue= false;
public:
  Board() {
    // Draw boxes
    for(int row= 0; row < BOARD_H; row++) {
      for(int col= 0; col < BOARD_W; col++) {
        int x= col * BOX;
        int y= row * BOX;
        Box* b= new Box(row, col, 0, 0, BOX);
        boxes.push_back(b);
        b->setZValue(1);
        b->setParentItem(this);
        b->setPos(x, y);
      }
    }
    // Draw horizontal edges
    for(int row= 0; row <= BOARD_H; row++) {
      for(int col= 0; col < BOARD_W; col++) {
        int x1= col * BOX;
        int y= row * BOX;
        int x2= x1 + BOX;
        HEdge* h= new HEdge(row, col, 0, 0, x2 - x1);
        hedges.push_back(h);
        h->setZValue(2);
        h->setParentItem(this);
        h->setPos(x1, y);
      }
    }
    // Draw vertical edges
    for(int row= 0; row < BOARD_H; row++) {
      for(int col= 0; col <= BOARD_W; col++) {
        int x= col * BOX;
        int y1= row * BOX;
        int y2= y1 + BOX;
        VEdge* v= new VEdge(row, col, 0, 0, y2 - y1);
        vedges.push_back(v);
        v->setZValue(2);
        v->setParentItem(this);
        v->setPos(x, y1);
      }
    }
    // Draw dots
    for(int i= 0; i <= BOARD_H; i++) {
      for(int j= 0; j <= BOARD_W; j++) {
        int x= j * BOX;
        int y= i * BOX;
        QGraphicsEllipseItem* dot=
            new QGraphicsEllipseItem(-DOT / 2.0, -DOT / 2.0, DOT, DOT);
        dot->setZValue(3);
        dot->setPos(x, y);
        dot->setBrush(Qt::black);
        dot->setPen(QPen(Qt::black));
        dot->setParentItem(this);
      }
    }
  }
  QRectF boundingRect() const override {
    return QRectF(0, 0, BOARD_W * BOX, BOARD_H * BOX);
  }
  // Board 本身不畫任何東西，所有內容都是子 item, 但需要重載父類
  void paint(QPainter*, const QStyleOptionGraphicsItem*, QWidget*) override {}
public slots:
  void onGameChanged(const Game_state& game, int edge, bool is_gained_box) {
    //const QColor brightBlue= QColor(0, 180, 255); // 比原本藍色更亮、更鮮豔
    const QColor red= QColor(220, 0, 0);
    const QColor blue= QColor(0, 122, 255);
    // 繪製的是"上一條邊"，需要回推下棋者。
    // 下棋之後會修改玩家，所以是反過來的。
    // 當前是 player 0 且 上一步取得 box，上一步是 player 0
    // 當前是 player 1 且 上一步沒取得 box，上一步是 player 0
    bool is_player0= (game.current_player == 0 && is_gained_box) ||
                     (game.current_player == 1 && !is_gained_box);
    if(is_player0) {
      paint_edge(edge, red);
    } else {
      paint_edge(edge, blue);
    }
    if(!is_gained_box) return;
    auto [a, b]= Game_logic::edge_to_box(edge);
    if(is_player0) {
      if(a >= 0 && game.boxes_captured[a]) { paint_box(a, red); }
      if(b >= 0 && game.boxes_captured[b]) { paint_box(b, red); }
    } else {
      if(a >= 0 && game.boxes_captured[a]) { paint_box(a, blue); }
      if(b >= 0 && game.boxes_captured[b]) { paint_box(b, blue); }
    }
  }
private:
  void paint_edge(int idx, QColor color) {
    if(idx < NUM_H_EDGES) {
      hedges[idx]->setColor(color);
    } else {
      vedges[idx - NUM_H_EDGES]->setColor(color);
    }
  }
  void paint_box(int idx, QColor color) { boxes[idx]->setColor(color); }
};

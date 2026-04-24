#pragma once
#include "board.hpp"
#include "messagebox.hpp"
class AutoFitView: public QGraphicsView {
public:
  explicit AutoFitView(QGraphicsScene* s): QGraphicsView(s) {
    setRenderHint(QPainter::Antialiasing);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  }
protected:
  void resizeEvent(QResizeEvent* event) override {
    QGraphicsView::resizeEvent(event);
    if(scene()) fitInView(scene()->sceneRect(), Qt::KeepAspectRatio);
  }
};
/*
 */
class GameScene: public QGraphicsScene {
public:
  GameScene(QObject* parent= nullptr, int x= 0, int y= 0): QGraphicsScene(parent) {
    setSceneRect(itemsBoundingRect());
    // board
    this->board= new Board();
    board->setPos(x, y);
    addItem(board);
    // msgBox
    this->msgBox= new MessageBox();
    // 放在 board 左邊
    qreal margin= 10;
    qreal msgBoxWidth= msgBox->boundingRect().width();
    msgBox->setPos(board->x() - msgBoxWidth - margin, board->y());
    addItem(msgBox);
    // 最後更新 Scene 範圍
    setSceneRect(itemsBoundingRect());
  }
public:
  Board* board;
  MessageBox* msgBox;
};

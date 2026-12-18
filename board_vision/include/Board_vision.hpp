#pragma once
#include <algorithm>
#include <cmath>
#include <iostream> // 新增 iostream 以便輸出錯誤訊息
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <string>
#include <vector>
class Board_vision {
public:
  struct point_coord {
    int x;
    int y;
  };
  Board_vision(int dot_rows, int dot_cols): rows_(dot_rows), cols_(dot_cols) {}
  std::vector<int> get_board_state(const std::string& image_path) {
    cv::Mat img= cv::imread(image_path);
    std::vector<int> state;
    if(img.empty()) return state;
    cv::Mat hsv;
    cv::cvtColor(img, hsv, cv::COLOR_BGR2HSV);
    // [修復] 必須存入成員變數 last_dots_，才能在後續點擊時調用
    last_dots_= detect_dots(img);
    if(last_dots_.size() != static_cast<size_t>(rows_ * cols_)) {
      std::cerr << "[DEBUG] Expected " << (rows_ * cols_) << " dots, but found "
                << last_dots_.size() << ".\n";
      return state;
    }
    for(int r= 0; r < rows_; ++r) {
      for(int c= 0; c < cols_ - 1; ++c) {
        state.push_back(
            check_edge(hsv, last_dots_[r * cols_ + c], last_dots_[r * cols_ + c + 1]));
      }
    }
    for(int r= 0; r < rows_ - 1; ++r) {
      for(int c= 0; c < cols_; ++c) {
        state.push_back(
            check_edge(hsv, last_dots_[r * cols_ + c], last_dots_[(r + 1) * cols_ + c]));
      }
    }
    return state;
  }
  // --- 新增：將邊的索引轉換為圖片中的像素座標 ---
  point_coord get_edge_midpoint(int edge_idx) {
    if(last_dots_.empty()) return { -1, -1 };
    int num_horiz= rows_ * (cols_ - 1);
    point_coord p1, p2;
    if(edge_idx < num_horiz) {
      // 水平邊
      int r= edge_idx / (cols_ - 1);
      int c= edge_idx % (cols_ - 1);
      p1= last_dots_[r * cols_ + c];
      p2= last_dots_[r * cols_ + c + 1];
    } else {
      // 垂直邊
      int v_idx= edge_idx - num_horiz;
      int r= v_idx / cols_;
      int c= v_idx % cols_;
      p1= last_dots_[r * cols_ + c];
      p2= last_dots_[(r + 1) * cols_ + c];
    }
    // 回傳兩點的中間點
    return { (p1.x + p2.x) / 2, (p1.y + p2.y) / 2 };
  }
private:
  int rows_;
  int cols_;
  std::vector<point_coord> last_dots_; // 新增成員變數來儲存黑點座標
  // 內部輔助函數：偵測黑點座標
  std::vector<point_coord> detect_dots(const cv::Mat& bgr_img) {
    cv::Mat binary;
    // 嚴格過濾純黑色：BGR 通道的值都在 0~50 之間
    cv::inRange(bgr_img, cv::Scalar(0, 0, 0), cv::Scalar(50, 50, 50), binary);
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(binary, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    std::vector<point_coord> detected_dots;
    for(const auto& cnt: contours) {
      // 面積閥值稍微放寬至 10，適應不同解析度
      if(cv::contourArea(cnt) > 10) {
        cv::Moments m= cv::moments(cnt);
        if(m.m00 > 0) { // 防止除以零
          detected_dots.push_back(
              { static_cast<int>(m.m10 / m.m00), static_cast<int>(m.m01 / m.m00) });
        }
      }
    }
    // 排序：先 y 後 x，容差設為 15 像素以適應些微傾斜或誤差
    std::sort(detected_dots.begin(), detected_dots.end(),
        [](const point_coord& a, const point_coord& b) {
          return std::abs(a.y - b.y) > 15 ? a.y < b.y : a.x < b.x;
        });
    return detected_dots;
  }
  // 內部輔助函數：檢測兩點之間是否有紅邊或藍邊
  int check_edge(const cv::Mat& hsv_img, point_coord p1, point_coord p2) {
    int mid_x= (p1.x + p2.x) / 2;
    int mid_y= (p1.y + p2.y) / 2;
    // 在兩點中間取 10x10 的採樣框
    cv::Rect roi(mid_x - 5, mid_y - 5, 10, 10);
    // 邊界保護
    if(roi.x < 0 || roi.y < 0 || roi.x + roi.width > hsv_img.cols ||
        roi.y + roi.height > hsv_img.rows) {
      return 0;
    }
    cv::Mat region= hsv_img(roi);
    cv::Mat mask_red1, mask_red2, mask_red, mask_blue;
    // HSV 紅色檢測 (紅色橫跨 0 與 180 的邊界)
    cv::inRange(region, cv::Scalar(0, 100, 100), cv::Scalar(10, 255, 255), mask_red1);
    cv::inRange(region, cv::Scalar(160, 100, 100), cv::Scalar(180, 255, 255), mask_red2);
    cv::bitwise_or(mask_red1, mask_red2, mask_red);
    // HSV 藍色檢測
    cv::inRange(region, cv::Scalar(100, 150, 50), cv::Scalar(140, 255, 255), mask_blue);
    // 只要有 5 個像素符合條件即判定有邊線
    return (cv::countNonZero(mask_red) > 5 || cv::countNonZero(mask_blue) > 5) ? 1 : 0;
  }
};

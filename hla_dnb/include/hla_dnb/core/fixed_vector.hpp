#pragma once
#include <cstddef>
namespace hla_dnb::core {
template<typename T, size_t MaxCapacity> class Fixed_vector {
private:
  T data[MaxCapacity];
  size_t current_size= 0;
public:
  // 邊界檢查省略, 自我約束不超過 MaxCapacity
  inline void push_back(const T& value) { data[current_size++]= value; }
  inline void clear() { current_size= 0; }
  inline size_t size() const { return current_size; }
  inline bool empty() const { return current_size == 0; }
  inline T& operator[](size_t index) { return data[index]; }
  inline const T& operator[](size_t index) const { return data[index]; }
  // 支援 Range-based for loop (for(auto x : vec))
  inline T* begin() { return data; }
  inline T* end() { return data + current_size; }
  inline const T* begin() const { return data; }
  inline const T* end() const { return data + current_size; }
};
} // namespace hla_dnb::core

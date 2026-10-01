#ifndef DEEP_CPP_ALLOCATOR_H
#define DEEP_CPP_ALLOCATOR_H

#include <cstddef>

class Allocator {
 public:
  Allocator() = default;

  Allocator(const Allocator&) = delete;
  Allocator& operator=(const Allocator&) = delete;

  void makeAllocator(std::size_t maxSize);
  char* alloc(std::size_t size);
  void reset();
  ~Allocator();

 private:
  char* memory_ = nullptr;
  std::size_t capacity_ = 0;
  std::size_t offset_ = 0;
};

#endif

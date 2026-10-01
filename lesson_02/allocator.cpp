#include "allocator.h"

void Allocator::makeAllocator(std::size_t maxSize) {
  delete[] memory_;

  memory_ = nullptr;
  capacity_ = 0;
  offset_ = 0;

  if (maxSize != 0) {
    memory_ = new char[maxSize];
    capacity_ = maxSize;
  }
}

char* Allocator::alloc(std::size_t size) {
  if (memory_ == nullptr || size == 0 || size > capacity_ - offset_) {
    return nullptr;
  }

  char* result = memory_ + offset_;
  offset_ += size;
  return result;
}

void Allocator::reset() { offset_ = 0; }

Allocator::~Allocator() { delete[] memory_; }

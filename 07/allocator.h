#ifndef LESSON_10_ALLOCATOR_H_
#define LESSON_10_ALLOCATOR_H_

#include <cstddef>
#include <limits>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

template <class T>
class Allocator {
 public:
  using value_type = T;
  using size_type = std::size_t;
  using difference_type = std::ptrdiff_t;
  using is_always_equal = std::true_type;

  template <class U>
  struct rebind {
    using other = Allocator<U>;
  };

  Allocator() noexcept = default;

  template <class U>
  Allocator(const Allocator<U>&) noexcept {}

  [[nodiscard]] T* allocate(size_type count) {
    if (count > max_size()) {
      throw std::bad_array_new_length();
    }
    const auto bytes = count * sizeof(T);
    if constexpr (alignof(T) > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
      return static_cast<T*>(
          ::operator new(bytes, std::align_val_t(alignof(T))));
    } else {
      return static_cast<T*>(::operator new(bytes));
    }
  }

  void deallocate(T* pointer, size_type) noexcept {
    if constexpr (alignof(T) > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
      ::operator delete(pointer, std::align_val_t(alignof(T)));
    } else {
      ::operator delete(pointer);
    }
  }

  constexpr size_type max_size() const noexcept {
    return std::numeric_limits<size_type>::max() / sizeof(T);
  }

  template <class U, class... Args>
  void construct(U* pointer, Args&&... args) {
    std::construct_at(pointer, std::forward<Args>(args)...);
  }

  template <class U>
  void destroy(U* pointer) noexcept(std::is_nothrow_destructible_v<U>) {
    std::destroy_at(pointer);
  }
};

template <class T, class U>
constexpr bool operator==(const Allocator<T>&, const Allocator<U>&) noexcept {
  return true;
}

template <class T, class U>
constexpr bool operator!=(const Allocator<T>&, const Allocator<U>&) noexcept {
  return false;
}

#endif

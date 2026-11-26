#ifndef LESSON_10_AVL_H_
#define LESSON_10_AVL_H_

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

template <class Key, class T, class Compare = std::less<Key>,
          class Allocator = std::allocator<std::pair<const Key, T>>>
class avl {
 public:
  using key_type = Key;
  using mapped_type = T;
  using value_type = std::pair<const Key, T>;
  using key_compare = Compare;
  using allocator_type = Allocator;
  using size_type = std::size_t;
  using difference_type = std::ptrdiff_t;
  using reference = value_type&;
  using const_reference = const value_type&;
  using pointer = typename std::allocator_traits<Allocator>::pointer;
  using const_pointer =
      typename std::allocator_traits<Allocator>::const_pointer;

 private:
  struct NodeBase {
    NodeBase* parent = nullptr;
    NodeBase* left = nullptr;
    NodeBase* right = nullptr;
    int height = 1;
  };

  struct Node : NodeBase {
    union {
      value_type value;
    };

    Node() noexcept {}
    ~Node() {}
  };

  using AllocTraits = std::allocator_traits<Allocator>;
  using NodeAllocator = typename AllocTraits::template rebind_alloc<Node>;
  using NodeTraits = std::allocator_traits<NodeAllocator>;

  static_assert(std::is_same_v<typename AllocTraits::value_type, value_type>);

  static Node* AsNode(NodeBase* node) noexcept {
    return static_cast<Node*>(node);
  }

  static NodeBase* Minimum(NodeBase* node) noexcept {
    while (node->left) {
      node = node->left;
    }
    return node;
  }

  static NodeBase* Maximum(NodeBase* node) noexcept {
    while (node->right) {
      node = node->right;
    }
    return node;
  }

  static NodeBase* Next(NodeBase* node) noexcept {
    if (node->right) {
      return Minimum(node->right);
    }
    auto* parent = node->parent;
    while (parent->height != 0 && node == parent->right) {
      node = parent;
      parent = parent->parent;
    }
    return parent;
  }

  static NodeBase* Previous(NodeBase* node) noexcept {
    if (node->height == 0) {
      return node->right;
    }
    if (node->left) {
      return Maximum(node->left);
    }
    auto* parent = node->parent;
    while (parent->height != 0 && node == parent->left) {
      node = parent;
      parent = parent->parent;
    }
    return parent;
  }

 public:
  template <bool kIsConst>
  class Iterator {
    friend class avl;
    template <bool>
    friend class Iterator;

    NodeBase* node_ = nullptr;

    explicit Iterator(NodeBase* node) noexcept : node_(node) {}

   public:
    using iterator_category = std::bidirectional_iterator_tag;
    using iterator_concept = std::bidirectional_iterator_tag;
    using value_type = typename avl::value_type;
    using difference_type = typename avl::difference_type;
    using reference =
        std::conditional_t<kIsConst, const value_type&, value_type&>;
    using pointer =
        std::conditional_t<kIsConst, const value_type*, value_type*>;

    Iterator() noexcept = default;

    template <bool kOtherConst,
              std::enable_if_t<kIsConst && !kOtherConst, int> = 0>
    Iterator(const Iterator<kOtherConst>& other) noexcept
        : node_(other.node_) {}

    reference operator*() const noexcept { return AsNode(node_)->value; }
    pointer operator->() const noexcept { return std::addressof(operator*()); }

    Iterator& operator++() noexcept {
      node_ = Next(node_);
      return *this;
    }

    Iterator operator++(int) noexcept {
      auto old = *this;
      ++*this;
      return old;
    }

    Iterator& operator--() noexcept {
      node_ = Previous(node_);
      return *this;
    }

    Iterator operator--(int) noexcept {
      auto old = *this;
      --*this;
      return old;
    }

    template <bool kOtherConst>
    bool operator==(const Iterator<kOtherConst>& other) const noexcept {
      return node_ == other.node_;
    }

    template <bool kOtherConst>
    bool operator!=(const Iterator<kOtherConst>& other) const noexcept {
      return !(*this == other);
    }
  };

  using iterator = Iterator<false>;
  using const_iterator = Iterator<true>;
  using reverse_iterator = std::reverse_iterator<iterator>;
  using const_reverse_iterator = std::reverse_iterator<const_iterator>;

  avl() = default;

  explicit avl(const Compare& compare, const Allocator& allocator = Allocator())
      : compare_(compare), allocator_(allocator) {}

  explicit avl(const Allocator& allocator) : allocator_(allocator) {}

  avl(const avl& other)
      : avl(other, AllocTraits::select_on_container_copy_construction(
                       other.allocator_)) {}

  avl(const avl& other, const Allocator& allocator)
      : compare_(other.compare_), allocator_(allocator) {
    header_.parent = Clone(other.header_.parent, &header_);
    size_ = other.size_;
    RefreshExtremes();
  }

  avl(avl&& other) noexcept(std::is_nothrow_move_constructible_v<Compare> &&
                            std::is_nothrow_move_constructible_v<Allocator>)
      : compare_(std::move(other.compare_)),
        allocator_(std::move(other.allocator_)) {
    TakeTree(other);
  }

  avl& operator=(const avl& other) {
    if (this == &other) {
      return *this;
    }
    constexpr bool kPropagate =
        AllocTraits::propagate_on_container_copy_assignment::value;
    avl replacement(other, kPropagate ? other.allocator_ : allocator_);
    clear();
    if constexpr (kPropagate) {
      allocator_ = other.allocator_;
    }
    compare_ = other.compare_;
    TakeTree(replacement);
    return *this;
  }

  avl& operator=(avl&& other) {
    if (this == &other) {
      return *this;
    }
    if constexpr (AllocTraits::propagate_on_container_move_assignment::value) {
      clear();
      compare_ = std::move(other.compare_);
      allocator_ = std::move(other.allocator_);
      TakeTree(other);
    } else if constexpr (AllocTraits::is_always_equal::value) {
      clear();
      compare_ = std::move(other.compare_);
      TakeTree(other);
    } else if (allocator_ == other.allocator_) {
      clear();
      compare_ = std::move(other.compare_);
      TakeTree(other);
    } else {
      avl replacement(other.compare_, allocator_);
      for (auto& value : other) {
        replacement.insert(std::move(value));
      }
      clear();
      compare_ = std::move(other.compare_);
      TakeTree(replacement);
      other.clear();
    }
    return *this;
  }

  ~avl() { clear(); }

  allocator_type get_allocator() const { return allocator_; }
  key_compare key_comp() const { return compare_; }

  bool empty() const noexcept { return size_ == 0; }
  size_type size() const noexcept { return size_; }

  iterator begin() noexcept { return iterator(header_.left); }
  const_iterator begin() const noexcept { return const_iterator(header_.left); }
  const_iterator cbegin() const noexcept { return begin(); }
  iterator end() noexcept { return iterator(&header_); }
  const_iterator end() const noexcept {
    return const_iterator(const_cast<NodeBase*>(&header_));
  }
  const_iterator cend() const noexcept { return end(); }
  reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
  const_reverse_iterator rbegin() const noexcept {
    return const_reverse_iterator(end());
  }
  const_reverse_iterator crbegin() const noexcept { return rbegin(); }
  reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
  const_reverse_iterator rend() const noexcept {
    return const_reverse_iterator(begin());
  }
  const_reverse_iterator crend() const noexcept { return rend(); }

  iterator find(const Key& key) { return iterator(FindNode(key)); }
  const_iterator find(const Key& key) const {
    return const_iterator(FindNode(key));
  }
  bool contains(const Key& key) const { return find(key) != end(); }

  iterator lower_bound(const Key& key) { return iterator(LowerBoundNode(key)); }

  const_iterator lower_bound(const Key& key) const {
    return const_iterator(LowerBoundNode(key));
  }

  iterator upper_bound(const Key& key) { return iterator(UpperBoundNode(key)); }

  const_iterator upper_bound(const Key& key) const {
    return const_iterator(UpperBoundNode(key));
  }

  T& at(const Key& key) {
    const auto found = find(key);
    if (found == end()) {
      throw std::out_of_range("avl::at: key not found");
    }
    return found->second;
  }

  const T& at(const Key& key) const {
    const auto found = find(key);
    if (found == end()) {
      throw std::out_of_range("avl::at: key not found");
    }
    return found->second;
  }

  T& operator[](const Key& key) {
    auto found = find(key);
    if (found != end()) {
      return found->second;
    }

    auto [it, inserted] = InsertValue(key, key, T{});
    return it->second;
  }

  T& operator[](Key&& key) {
    auto found = find(key);
    if (found != end()) {
      return found->second;
    }

    auto [it, inserted] = InsertValue(key, std::move(key), T{});
    return it->second;
  }

  std::pair<iterator, bool> insert(const value_type& value) {
    return InsertValue(value.first, value);
  }

  std::pair<iterator, bool> insert(value_type&& value) {
    return InsertValue(value.first, std::move(value));
  }

  size_type erase(const Key& key) {
    const auto found = find(key);
    if (found == end()) {
      return 0;
    }
    erase(found);
    return 1;
  }

  iterator erase(iterator position) { return erase(const_iterator(position)); }

  iterator erase(const_iterator position) {
    NodeBase* node = position.node_;
    const auto following = iterator(Next(node));
    NodeBase* start = node->parent;
    if (!node->left || !node->right) {
      Replace(node, node->left ? node->left : node->right);
    } else {
      NodeBase* successor = Minimum(node->right);
      if (successor->parent == node) {
        start = successor;
      } else {
        start = successor->parent;
        Replace(successor, successor->right);
        successor->right = node->right;
        successor->right->parent = successor;
      }
      Replace(node, successor);
      successor->left = node->left;
      successor->left->parent = successor;
      successor->height = node->height;
    }
    DestroyNode(AsNode(node));
    --size_;
    Rebalance(start);
    RefreshExtremes();
    return following;
  }

  iterator erase(const_iterator first, const_iterator last) {
    while (first != last) {
      first = erase(first);
    }
    return iterator(last.node_);
  }

  void clear() noexcept {
    DestroyTree(header_.parent);
    ResetHeader();
  }

 private:
  friend struct AvlTestAccess;

  Compare compare_{};
  Allocator allocator_{};
  NodeBase header_{nullptr, &header_, &header_, 0};
  size_type size_ = 0;

  void ResetHeader() noexcept {
    header_.parent = nullptr;
    header_.left = header_.right = &header_;
    size_ = 0;
  }

  void RefreshExtremes() noexcept {
    header_.left = header_.parent ? Minimum(header_.parent) : &header_;
    header_.right = header_.parent ? Maximum(header_.parent) : &header_;
  }

  void TakeTree(avl& other) noexcept {
    if (other.empty()) {
      ResetHeader();
      return;
    }
    header_.parent = other.header_.parent;
    header_.left = other.header_.left;
    header_.right = other.header_.right;
    header_.parent->parent = &header_;
    size_ = other.size_;
    other.ResetHeader();
  }

  template <class... Args>
  Node* CreateNode(Args&&... args) {
    NodeAllocator allocator(allocator_);
    const auto storage = NodeTraits::allocate(allocator, 1);
    Node* node = std::to_address(storage);
    std::construct_at(node);
    try {
      AllocTraits::construct(allocator_, std::addressof(node->value),
                             std::forward<Args>(args)...);
    } catch (...) {
      std::destroy_at(node);
      NodeTraits::deallocate(allocator, storage, 1);
      throw;
    }
    return node;
  }

  void DestroyNode(Node* node) noexcept {
    NodeAllocator allocator(allocator_);
    const auto storage =
        std::pointer_traits<typename NodeTraits::pointer>::pointer_to(*node);
    AllocTraits::destroy(allocator_, std::addressof(node->value));
    std::destroy_at(node);
    NodeTraits::deallocate(allocator, storage, 1);
  }

  void DestroyTree(NodeBase* node) noexcept {
    if (node) {
      DestroyTree(node->left);
      DestroyTree(node->right);
      DestroyNode(AsNode(node));
    }
  }

  NodeBase* Clone(NodeBase* source, NodeBase* parent) {
    if (!source) {
      return nullptr;
    }
    Node* node = CreateNode(AsNode(source)->value);
    node->parent = parent;
    node->height = source->height;
    try {
      node->left = Clone(source->left, node);
      node->right = Clone(source->right, node);
    } catch (...) {
      DestroyTree(node);
      throw;
    }
    return node;
  }

  NodeBase* FindNode(const Key& key) const {
    NodeBase* node = header_.parent;
    while (node) {
      if (compare_(key, AsNode(node)->value.first)) {
        node = node->left;
      } else if (compare_(AsNode(node)->value.first, key)) {
        node = node->right;
      } else {
        return node;
      }
    }
    return const_cast<NodeBase*>(&header_);
  }

  NodeBase* LowerBoundNode(const Key& key) const {
    NodeBase* node = header_.parent;
    NodeBase* candidate = const_cast<NodeBase*>(&header_);
    while (node) {
      if (!compare_(AsNode(node)->value.first, key)) {
        candidate = node;
        node = node->left;
      } else {
        node = node->right;
      }
    }
    return candidate;
  }

  NodeBase* UpperBoundNode(const Key& key) const {
    NodeBase* node = header_.parent;
    NodeBase* candidate = const_cast<NodeBase*>(&header_);
    while (node) {
      if (compare_(key, AsNode(node)->value.first)) {
        candidate = node;
        node = node->left;
      } else {
        node = node->right;
      }
    }
    return candidate;
  }

  template <class... Args>
  std::pair<iterator, bool> InsertValue(const Key& key, Args&&... args) {
    NodeBase* parent = &header_;
    NodeBase* current = header_.parent;
    bool left = false;
    while (current) {
      parent = current;
      if (compare_(key, AsNode(current)->value.first)) {
        left = true;
        current = current->left;
      } else if (compare_(AsNode(current)->value.first, key)) {
        left = false;
        current = current->right;
      } else {
        return {iterator(current), false};
      }
    }

    Node* node = CreateNode(std::forward<Args>(args)...);
    node->parent = parent;
    if (parent == &header_) {
      header_.parent = node;
    } else if (left) {
      parent->left = node;
    } else {
      parent->right = node;
    }
    ++size_;
    Rebalance(parent);
    RefreshExtremes();
    return {iterator(node), true};
  }

  static int Height(NodeBase* node) noexcept { return node ? node->height : 0; }

  static int Balance(NodeBase* node) noexcept {
    return Height(node->left) - Height(node->right);
  }

  static void UpdateHeight(NodeBase* node) noexcept {
    node->height = 1 + std::max(Height(node->left), Height(node->right));
  }

  void Replace(NodeBase* node, NodeBase* replacement) noexcept {
    auto* parent = node->parent;
    if (parent == &header_) {
      header_.parent = replacement;
    } else if (parent->left == node) {
      parent->left = replacement;
    } else {
      parent->right = replacement;
    }
    if (replacement) {
      replacement->parent = parent;
    }
  }

  NodeBase* RotateLeft(NodeBase* node) noexcept {
    NodeBase* pivot = node->right;
    Replace(node, pivot);
    node->right = pivot->left;
    if (node->right) {
      node->right->parent = node;
    }
    pivot->left = node;
    node->parent = pivot;
    UpdateHeight(node);
    UpdateHeight(pivot);
    return pivot;
  }

  NodeBase* RotateRight(NodeBase* node) noexcept {
    NodeBase* pivot = node->left;
    Replace(node, pivot);
    node->left = pivot->right;
    if (node->left) {
      node->left->parent = node;
    }
    pivot->right = node;
    node->parent = pivot;
    UpdateHeight(node);
    UpdateHeight(pivot);
    return pivot;
  }

  void Rebalance(NodeBase* node) noexcept {
    while (node != &header_) {
      UpdateHeight(node);
      if (Balance(node) > 1) {
        if (Balance(node->left) < 0) {
          RotateLeft(node->left);
        }
        node = RotateRight(node);
      } else if (Balance(node) < -1) {
        if (Balance(node->right) > 0) {
          RotateRight(node->right);
        }
        node = RotateLeft(node);
      }
      node = node->parent;
    }
  }
};

#endif

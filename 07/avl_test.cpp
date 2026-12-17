#include "avl.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "allocator.h"

struct AvlTestAccess {
  template <class Tree>
  static void Check(const Tree& tree) {
    EXPECT_EQ(tree.header_.height, 0);
    const auto visit = [&](auto&& self, const auto* node,
                           const auto* parent) -> std::pair<std::size_t, int> {
      if (node == nullptr) {
        return {0, 0};
      }
      EXPECT_EQ(node->parent, parent);
      const auto [left_count, left_height] = self(self, node->left, node);
      const auto [right_count, right_height] = self(self, node->right, node);
      const int height = 1 + std::max(left_height, right_height);
      EXPECT_EQ(node->height, height);
      EXPECT_LE(left_height - right_height, 1);
      EXPECT_LE(right_height - left_height, 1);
      return {left_count + right_count + 1, height};
    };
    const auto [count, height] =
        visit(visit, tree.header_.parent, &tree.header_);
    (void)height;
    EXPECT_EQ(count, tree.size());
    if (tree.empty()) {
      EXPECT_EQ(tree.header_.parent, nullptr);
      EXPECT_EQ(tree.header_.left, &tree.header_);
      EXPECT_EQ(tree.header_.right, &tree.header_);
      return;
    }
    const auto* first = tree.header_.parent;
    const auto* last = tree.header_.parent;
    while (first->left != nullptr) {
      first = first->left;
    }
    while (last->right != nullptr) {
      last = last->right;
    }
    EXPECT_EQ(tree.header_.left, first);
    EXPECT_EQ(tree.header_.right, last);
    auto previous = tree.begin();
    for (auto current = std::next(previous); current != tree.end(); ++current) {
      EXPECT_TRUE(tree.key_comp()(previous->first, current->first));
      previous = current;
    }
  }
};

namespace {

using IntTree = avl<int, int>;

static_assert(std::bidirectional_iterator<IntTree::iterator>);
static_assert(std::bidirectional_iterator<IntTree::const_iterator>);
static_assert(
    std::is_convertible_v<IntTree::iterator, IntTree::const_iterator>);
static_assert(
    !std::is_convertible_v<IntTree::const_iterator, IntTree::iterator>);
static_assert(std::is_const_v<std::remove_reference_t<
                  decltype((std::declval<IntTree::iterator>()->first))>>);
static_assert(std::is_same_v<
              decltype((std::declval<IntTree::iterator>()->second)), int&>);
static_assert(
    std::is_same_v<decltype((std::declval<IntTree::const_iterator>()->second)),
                   const int&>);

template <class Tree, class Reference>
void ExpectSame(const Tree& tree, const Reference& reference) {
  ASSERT_EQ(tree.size(), reference.size());
  EXPECT_EQ(tree.empty(), reference.empty());
  auto actual = tree.begin();
  for (const auto& expected : reference) {
    ASSERT_NE(actual, tree.end());
    EXPECT_EQ(actual->first, expected.first);
    EXPECT_EQ(actual->second, expected.second);
    ++actual;
  }
  EXPECT_EQ(actual, tree.end());
  auto reverse = tree.rbegin();
  for (auto expected = reference.rbegin(); expected != reference.rend();
       ++expected) {
    ASSERT_NE(reverse, tree.rend());
    EXPECT_EQ(reverse->first, expected->first);
    EXPECT_EQ(reverse->second, expected->second);
    ++reverse;
  }
  EXPECT_EQ(reverse, tree.rend());
  AvlTestAccess::Check(tree);
}

template <class Tree, class Reference>
void ExpectBoundsMatch(Tree& tree, const Reference& reference,
                       const typename Tree::key_type& key) {
  const auto check = [&](auto actual, auto expected) {
    ASSERT_EQ(actual == tree.end(), expected == reference.end());
    if (expected != reference.end()) {
      EXPECT_EQ(actual->first, expected->first);
      EXPECT_EQ(actual->second, expected->second);
    }
  };
  check(tree.lower_bound(key), reference.lower_bound(key));
  check(tree.upper_bound(key), reference.upper_bound(key));
}

TEST(Avl, BoundsOnEmptyAndSingleElementTree) {
  IntTree tree;
  std::map<int, int> reference;
  ExpectBoundsMatch(tree, reference, 0);
  ExpectBoundsMatch(std::as_const(tree), reference, 0);

  tree[10] = reference[10] = 100;
  for (const int query : {0, 10, 20}) {
    ExpectBoundsMatch(tree, reference, query);
    ExpectBoundsMatch(std::as_const(tree), reference, query);
  }
  tree.clear();
  reference.clear();
  ExpectBoundsMatch(tree, reference, 10);
  AvlTestAccess::Check(tree);
}

TEST(Avl, BoundsForExactKeysGapsAndEdges) {
  IntTree tree;
  for (const int key : {30, 10, 40, 20}) {
    tree[key] = key;
  }

  struct BoundCase {
    int query;
    int lower;
    int upper;
  };
  const std::array<BoundCase, 9> cases{{
      {0, 10, 10},
      {10, 10, 20},
      {11, 20, 20},
      {20, 20, 30},
      {29, 30, 30},
      {30, 30, 40},
      {39, 40, 40},
      {40, 40, -1},
      {50, -1, -1},
  }};

  for (const auto& item : cases) {
    SCOPED_TRACE(item.query);
    EXPECT_EQ(tree.lower_bound(item.query),
              item.lower == -1 ? tree.end() : tree.find(item.lower));
    EXPECT_EQ(tree.upper_bound(item.query),
              item.upper == -1 ? tree.end() : tree.find(item.upper));
  }
  AvlTestAccess::Check(tree);
}

TEST(Avl, BoundsHaveMutableAndConstOverloads) {
  static_assert(std::same_as<decltype(std::declval<IntTree&>().lower_bound(0)),
                             IntTree::iterator>);
  static_assert(std::same_as<decltype(std::declval<IntTree&>().upper_bound(0)),
                             IntTree::iterator>);
  static_assert(
      std::same_as<decltype(std::declval<const IntTree&>().lower_bound(0)),
                   IntTree::const_iterator>);
  static_assert(
      std::same_as<decltype(std::declval<const IntTree&>().upper_bound(0)),
                   IntTree::const_iterator>);

  IntTree tree;
  tree[10] = 100;
  tree[20] = 200;
  const auto& constant = tree;

  EXPECT_EQ(constant.lower_bound(0), constant.begin());
  EXPECT_EQ(constant.lower_bound(10), constant.find(10));
  EXPECT_EQ(constant.lower_bound(11), constant.find(20));
  EXPECT_EQ(constant.lower_bound(21), constant.end());
  EXPECT_EQ(constant.upper_bound(0), constant.begin());
  EXPECT_EQ(constant.upper_bound(10), constant.find(20));
  EXPECT_EQ(constant.upper_bound(20), constant.end());

  const auto lower = tree.lower_bound(0);
  const auto upper = tree.upper_bound(10);
  ASSERT_NE(lower, tree.end());
  ASSERT_NE(upper, tree.end());
  lower->second = 101;
  upper->second = 201;
  EXPECT_EQ(constant.at(10), 101);
  EXPECT_EQ(constant.at(20), 201);
}

TEST(Avl, BoundsWithDescendingComparatorMatchStdMap) {
  avl<int, int, std::greater<int>> tree;
  std::map<int, int, std::greater<int>> reference;
  for (const int key : {30, 10, 40, 20}) {
    tree[key] = reference[key] = key;
  }

  for (const int query : {0, 10, 11, 19, 20, 21, 29, 30, 31, 40, 41, 50}) {
    SCOPED_TRACE(query);
    ExpectBoundsMatch(tree, reference, query);
    ExpectBoundsMatch(std::as_const(tree), reference, query);
  }
  AvlTestAccess::Check(tree);
}

TEST(Avl, EmptyTree) {
  IntTree tree;
  EXPECT_TRUE(tree.empty());
  EXPECT_EQ(tree.size(), 0U);
  EXPECT_EQ(tree.begin(), tree.end());
  EXPECT_EQ(tree.rbegin(), tree.rend());
  EXPECT_EQ(tree.find(7), tree.end());
  EXPECT_FALSE(tree.contains(7));
  EXPECT_EQ(tree.erase(7), 0U);
  EXPECT_THROW(tree.at(7), std::out_of_range);
  AvlTestAccess::Check(tree);
}

TEST(Avl, InsertReportsDuplicatesWithoutReplacingValue) {
  IntTree tree;
  const IntTree::value_type value{4, 40};
  const auto [first, inserted] = tree.insert(value);
  ASSERT_TRUE(inserted);
  EXPECT_EQ(first->second, 40);
  const auto [duplicate, inserted_again] = tree.insert({4, 99});
  EXPECT_FALSE(inserted_again);
  EXPECT_EQ(first, duplicate);
  EXPECT_EQ(tree.at(4), 40);
  EXPECT_EQ(tree.size(), 1U);
  AvlTestAccess::Check(tree);
}

TEST(Avl, SubscriptAndConstAccess) {
  avl<std::string, int> tree;
  const std::string key = "answer";
  EXPECT_EQ(tree[key], 0);
  tree[key] = 42;
  tree[std::string("other")] = 7;
  const auto& constant = tree;
  EXPECT_EQ(constant.at(key), 42);
  EXPECT_EQ(constant.find(key)->second, 42);
  EXPECT_TRUE(constant.contains(key));
  EXPECT_EQ(constant.find("missing"), constant.end());
  EXPECT_THROW(constant.at("missing"), std::out_of_range);
  EXPECT_EQ(tree.size(), 2U);
  AvlTestAccess::Check(tree);
}

TEST(Avl, AllFourInsertionRotations) {
  for (const auto& keys : std::array<std::array<int, 3>, 4>{
           {{3, 2, 1}, {1, 2, 3}, {3, 1, 2}, {1, 3, 2}}}) {
    IntTree tree;
    std::map<int, int> reference;
    for (const int key : keys) {
      tree[key] = key * 10;
      reference[key] = key * 10;
      ExpectSame(tree, reference);
    }
  }
}

TEST(Avl, BidirectionalAndReverseIterators) {
  IntTree tree;
  for (int key : {4, 1, 7, 2, 6}) {
    tree[key] = key;
  }
  auto it = tree.begin();
  EXPECT_EQ((it++)->first, 1);
  EXPECT_EQ(it->first, 2);
  EXPECT_EQ((++it)->first, 4);
  EXPECT_EQ((it--)->first, 4);
  EXPECT_EQ(it->first, 2);
  EXPECT_EQ((--it)->first, 1);
  it = tree.end();
  EXPECT_EQ((--it)->first, 7);
  it->second = 70;
  const IntTree::const_iterator constant = it;
  EXPECT_EQ(constant, it);
  EXPECT_EQ(it, constant);
  EXPECT_EQ(constant->second, 70);
  const auto& const_tree = tree;
  EXPECT_EQ(const_tree.cbegin(), const_tree.begin());
  EXPECT_EQ(const_tree.cend(), const_tree.end());
  EXPECT_EQ(const_tree.crbegin()->first, 7);
  EXPECT_EQ(const_tree.crend(), const_tree.rend());
  EXPECT_EQ(std::distance(tree.begin(), tree.end()), 5);
  AvlTestAccess::Check(tree);
}

TEST(Avl, IteratorAndReferenceSurviveRotations) {
  IntTree tree;
  tree[20] = 200;
  const auto saved = tree.find(20);
  const auto* address = &*saved;
  const auto end = tree.end();
  for (int key = 0; key < 100; ++key) {
    tree.insert({key, key});
  }
  EXPECT_EQ(saved, tree.find(20));
  EXPECT_EQ(address, &*tree.find(20));
  EXPECT_EQ(saved->second, 200);
  auto last = end;
  EXPECT_EQ((--last)->first, 99);
  AvlTestAccess::Check(tree);
}

TEST(Avl, EraseLeafOneChildAndTwoChildren) {
  for (const auto& keys : std::vector<std::vector<int>>{
           {2}, {2, 1}, {2, 1, 3}, {8, 4, 12, 2, 6, 10, 14, 9, 11}}) {
    for (const int erased : keys) {
      IntTree tree;
      std::map<int, int> reference;
      for (const int key : keys) {
        tree[key] = reference[key] = key;
      }
      EXPECT_EQ(tree.erase(erased), reference.erase(erased));
      EXPECT_EQ(tree.erase(erased), 0U);
      ExpectSame(tree, reference);
    }
  }
}

TEST(Avl, ErasePreservesOtherNodesAndReturnsSuccessor) {
  IntTree tree;
  for (const int key : {8, 4, 12, 2, 6, 10, 14, 9, 11}) {
    tree[key] = key;
  }
  const auto successor = tree.find(9);
  const auto* address = &*successor;
  EXPECT_EQ(tree.erase(tree.find(8)), successor);
  EXPECT_EQ(&*tree.find(9), address);
  EXPECT_EQ(successor->first, 9);
  const auto& const_tree = tree;
  EXPECT_EQ(tree.erase(const_tree.find(14)), tree.end());
  AvlTestAccess::Check(tree);
}

TEST(Avl, EraseRangeAndClear) {
  IntTree tree;
  std::map<int, int> reference;
  for (int key = 0; key < 10; ++key) {
    tree[key] = reference[key] = key;
  }
  EXPECT_EQ(tree.erase(tree.find(2), tree.find(7)), tree.find(7));
  reference.erase(reference.find(2), reference.find(7));
  ExpectSame(tree, reference);
  EXPECT_EQ(tree.erase(tree.begin(), tree.begin()), tree.begin());
  tree.clear();
  tree.clear();
  AvlTestAccess::Check(tree);
  tree[3] = 30;
  EXPECT_EQ(tree.at(3), 30);
  EXPECT_EQ(tree.erase(tree.cbegin(), tree.cend()), tree.end());
  AvlTestAccess::Check(tree);
}

TEST(Avl, DescendingComparator) {
  avl<int, int, std::greater<int>> tree;
  std::map<int, int, std::greater<int>> reference;
  for (int key : {1, 7, 4, 9, 2, 6}) {
    tree[key] = reference[key] = key;
  }
  EXPECT_EQ(tree.begin()->first, 9);
  EXPECT_EQ(tree.rbegin()->first, 1);
  tree.erase(4);
  reference.erase(4);
  ExpectSame(tree, reference);
}

TEST(Avl, OrderedInsertionsAndDeletionsStayBalanced) {
  for (const bool reverse : {false, true}) {
    IntTree tree;
    std::map<int, int> reference;
    for (int key = 0; key < 256; ++key) {
      tree[key] = reference[key] = key;
      AvlTestAccess::Check(tree);
    }
    for (int index = 0; index < 256; ++index) {
      const int key = reverse ? 255 - index : index;
      EXPECT_EQ(tree.erase(key), reference.erase(key));
      ExpectSame(tree, reference);
    }
  }
}

TEST(Avl, RandomOperationsMatchStdMap) {
  for (const unsigned seed : {17U, 2026U, 123456U}) {
    SCOPED_TRACE(seed);
    std::mt19937 generator(seed);
    IntTree tree;
    std::map<int, int> reference;
    for (int step = 0; step < 3000; ++step) {
      SCOPED_TRACE(step);
      const int key = static_cast<int>(generator() % 151) - 75;
      const int value = static_cast<int>(generator() % 1000);
      switch (generator() % 6) {
        case 0: {
          const auto actual = tree.insert({key, value});
          const auto expected = reference.insert({key, value});
          EXPECT_EQ(actual.second, expected.second);
          EXPECT_EQ(actual.first->first, expected.first->first);
          EXPECT_EQ(actual.first->second, expected.first->second);
          break;
        }
        case 1:
          tree[key] = reference[key] = value;
          break;
        case 2:
          EXPECT_EQ(tree.erase(key), reference.erase(key));
          break;
        case 3: {
          const auto actual = tree.find(key);
          const auto expected = reference.find(key);
          EXPECT_EQ(actual == tree.end(), expected == reference.end());
          EXPECT_EQ(tree.contains(key), reference.contains(key));
          if (expected != reference.end()) {
            ASSERT_NE(actual, tree.end());
            EXPECT_EQ(actual->second, expected->second);
            EXPECT_EQ(tree.at(key), reference.at(key));
          } else {
            EXPECT_THROW(tree.at(key), std::out_of_range);
          }
          break;
        }
        case 4: {
          if (reference.empty()) {
            break;
          }
          auto expected = reference.begin();
          std::advance(expected, generator() % reference.size());
          auto actual = tree.find(expected->first);
          expected = reference.erase(expected);
          actual = tree.erase(actual);
          EXPECT_EQ(actual == tree.end(), expected == reference.end());
          if (expected != reference.end()) {
            ASSERT_NE(actual, tree.end());
            EXPECT_EQ(actual->first, expected->first);
          }
          break;
        }
        default:
          if (step % 97 == 0) {
            tree.clear();
            reference.clear();
          }
          break;
      }
      ExpectSame(tree, reference);
      for (const int query : {key - 1, key, key + 1}) {
        ExpectBoundsMatch(tree, reference, query);
        ExpectBoundsMatch(std::as_const(tree), reference, query);
      }
    }
  }
}

struct TokenKey {
  int value;
};

struct DecadeLess {
  bool operator()(const TokenKey& left, const TokenKey& right) const {
    return left.value / 10 < right.value / 10;
  }
};

TEST(Avl, KeyEquivalenceUsesOnlyComparator) {
  avl<TokenKey, int, DecadeLess> tree;
  EXPECT_TRUE(tree.insert({TokenKey{12}, 1}).second);
  EXPECT_FALSE(tree.insert({TokenKey{19}, 2}).second);
  EXPECT_TRUE(tree.insert({TokenKey{25}, 3}).second);
  EXPECT_EQ(tree.size(), 2U);
  EXPECT_EQ(tree.find(TokenKey{15})->first.value, 12);
  EXPECT_EQ(tree.at(TokenKey{11}), 1);
  EXPECT_TRUE(tree.contains(TokenKey{29}));
  EXPECT_EQ(tree.erase(TokenKey{17}), 1U);
  EXPECT_FALSE(tree.contains(TokenKey{12}));
  AvlTestAccess::Check(tree);
}

TEST(Avl, BoundsUseComparatorEquivalence) {
  avl<TokenKey, int, DecadeLess> tree;
  tree.insert({TokenKey{12}, 1});
  tree.insert({TokenKey{25}, 2});
  tree.insert({TokenKey{38}, 3});

  struct BoundCase {
    int query;
    int lower;
    int upper;
  };
  const std::array<BoundCase, 8> cases{{
      {0, 12, 12},
      {10, 12, 25},
      {19, 12, 25},
      {20, 25, 38},
      {29, 25, 38},
      {30, 38, -1},
      {39, 38, -1},
      {40, -1, -1},
  }};

  for (const auto& item : cases) {
    SCOPED_TRACE(item.query);
    EXPECT_EQ(tree.lower_bound(TokenKey{item.query}),
              item.lower == -1 ? tree.end() : tree.find(TokenKey{item.lower}));
    EXPECT_EQ(tree.upper_bound(TokenKey{item.query}),
              item.upper == -1 ? tree.end() : tree.find(TokenKey{item.upper}));
  }
  AvlTestAccess::Check(tree);
}

struct DirectionLess {
  bool descending;
  bool operator()(int left, int right) const {
    return descending ? left > right : left < right;
  }
};

TEST(Avl, StatefulComparatorIsPreservedByCopy) {
  avl<int, int, DirectionLess> tree(DirectionLess{true});
  std::map<int, int, DirectionLess> reference(DirectionLess{true});
  for (int key : {3, 8, 1, 4}) {
    tree[key] = reference[key] = key;
  }
  auto copy = tree;
  EXPECT_TRUE(copy.key_comp().descending);
  ExpectSame(copy, reference);
}

struct NoDefault {
  int value;
  NoDefault() = delete;
  explicit NoDefault(int initial) : value(initial) {}
};

TEST(Avl, InsertDoesNotRequireDefaultConstructibleMappedType) {
  avl<int, NoDefault> tree;
  EXPECT_TRUE(tree.insert({2, NoDefault{20}}).second);
  EXPECT_TRUE(tree.insert({1, NoDefault{10}}).second);
  EXPECT_EQ(tree.at(2).value, 20);
  EXPECT_EQ(tree.erase(2), 1U);
  AvlTestAccess::Check(tree);
}

TEST(Avl, MoveOnlyMappedValues) {
  avl<int, std::unique_ptr<int>> tree;
  tree.insert({2, std::make_unique<int>(20)});
  tree.insert({1, std::make_unique<int>(10)});
  tree.insert({3, std::make_unique<int>(30)});
  EXPECT_EQ(*tree.at(2), 20);
  const auto saved = tree.find(3);
  tree.erase(2);
  EXPECT_EQ(*saved->second, 30);
  auto moved = std::move(tree);
  EXPECT_EQ(*moved.at(1), 10);
  EXPECT_EQ(*moved.at(3), 30);
  AvlTestAccess::Check(moved);
  AvlTestAccess::Check(tree);
}

TEST(Avl, CopyConstructionAndAssignmentAreIndependent) {
  IntTree original;
  for (int key : {5, 2, 8, 1, 3, 6, 9}) {
    original[key] = key;
  }
  IntTree copy(original);
  copy.at(5) = 500;
  copy.erase(2);
  EXPECT_EQ(original.at(5), 5);
  EXPECT_TRUE(original.contains(2));
  IntTree assigned;
  assigned[100] = 100;
  assigned = original;
  EXPECT_FALSE(assigned.contains(100));
  assigned[7] = 7;
  EXPECT_FALSE(original.contains(7));
  IntTree& alias = original;
  original = alias;
  EXPECT_EQ(original.size(), 7U);
  AvlTestAccess::Check(original);
  AvlTestAccess::Check(copy);
  AvlTestAccess::Check(assigned);
}

TEST(Avl, MoveConstructionAndAssignmentTransferNodes) {
  IntTree source;
  for (int key : {4, 2, 6, 1, 3, 5, 7}) {
    source[key] = key;
  }
  auto saved = source.find(5);
  const auto* address = &*saved;
  IntTree moved(std::move(source));
  EXPECT_EQ(&*moved.find(5), address);
  EXPECT_EQ((++saved)->first, 6);
  EXPECT_EQ((++saved)->first, 7);
  EXPECT_EQ(++saved, moved.end());
  IntTree assigned;
  assigned[42] = 42;
  assigned = std::move(moved);
  EXPECT_EQ(&*assigned.find(5), address);
  EXPECT_FALSE(assigned.contains(42));
  source[10] = 10;
  moved[20] = 20;
  AvlTestAccess::Check(source);
  AvlTestAccess::Check(moved);
  AvlTestAccess::Check(assigned);
}

struct AllocationState {
  std::size_t allocated = 0;
  std::size_t deallocated = 0;
  std::size_t constructed = 0;
  std::size_t destroyed = 0;
  bool fail_allocation = false;
};

template <class T, bool kPropagate = false>
struct CountingAllocator {
  using value_type = T;
  using propagate_on_container_copy_assignment = std::bool_constant<kPropagate>;
  using propagate_on_container_move_assignment = std::bool_constant<kPropagate>;
  using is_always_equal = std::false_type;
  template <class U>
  struct rebind {
    using other = CountingAllocator<U, kPropagate>;
  };

  std::shared_ptr<AllocationState> state;

  CountingAllocator() : state(std::make_shared<AllocationState>()) {}
  explicit CountingAllocator(std::shared_ptr<AllocationState> shared)
      : state(std::move(shared)) {}
  template <class U>
  CountingAllocator(const CountingAllocator<U, kPropagate>& other) noexcept
      : state(other.state) {}

  T* allocate(std::size_t count) {
    if (state->fail_allocation) {
      throw std::bad_alloc();
    }
    T* result = std::allocator<T>{}.allocate(count);
    state->allocated += count;
    return result;
  }

  void deallocate(T* pointer, std::size_t count) noexcept {
    state->deallocated += count;
    std::allocator<T>{}.deallocate(pointer, count);
  }

  template <class U, class... Args>
  void construct(U* pointer, Args&&... args) {
    std::construct_at(pointer, std::forward<Args>(args)...);
    ++state->constructed;
  }

  template <class U>
  void destroy(U* pointer) noexcept {
    std::destroy_at(pointer);
    ++state->destroyed;
  }

  template <class U>
  bool operator==(
      const CountingAllocator<U, kPropagate>& other) const noexcept {
    return state == other.state;
  }
};

using CountAllocator = CountingAllocator<std::pair<const int, int>>;
using CountTree = avl<int, int, std::less<int>, CountAllocator>;

TEST(AvlAllocator, ReboundAllocatorOwnsAllNodes) {
  const auto state = std::make_shared<AllocationState>();
  {
    CountTree tree{CountAllocator{state}};
    for (int key = 0; key < 40; ++key) {
      tree[key] = key;
    }
    EXPECT_EQ(tree.get_allocator().state, state);
    EXPECT_EQ(state->allocated - state->deallocated, 40U);
    EXPECT_EQ(state->constructed - state->destroyed, 40U);
    tree.erase(20);
    EXPECT_EQ(state->allocated - state->deallocated, 39U);
    tree.clear();
    EXPECT_EQ(state->allocated, state->deallocated);
    EXPECT_EQ(state->constructed, state->destroyed);
    tree[1] = 10;
  }
  EXPECT_EQ(state->allocated, state->deallocated);
  EXPECT_EQ(state->constructed, state->destroyed);
}

TEST(AvlAllocator, AllocationFailureLeavesTreeUnchanged) {
  const auto state = std::make_shared<AllocationState>();
  CountTree tree{CountAllocator{state}};
  tree[1] = 10;
  state->fail_allocation = true;
  EXPECT_THROW(tree.insert({2, 20}), std::bad_alloc);
  EXPECT_EQ(tree.at(1), 10);
  EXPECT_EQ(tree.size(), 1U);
  state->fail_allocation = false;
  AvlTestAccess::Check(tree);
}

TEST(AvlAllocator, CopyWithExplicitAllocator) {
  const auto first = std::make_shared<AllocationState>();
  const auto second = std::make_shared<AllocationState>();
  {
    CountTree source{CountAllocator{first}};
    source[1] = 10;
    source[2] = 20;
    CountTree copy(source, CountAllocator{second});
    EXPECT_EQ(copy.get_allocator().state, second);
    EXPECT_EQ(copy.at(2), 20);
    copy.at(1) = 100;
    EXPECT_EQ(source.at(1), 10);
    AvlTestAccess::Check(copy);
  }
  EXPECT_EQ(first->allocated, first->deallocated);
  EXPECT_EQ(second->allocated, second->deallocated);
}

TEST(AvlAllocator, NonPropagatingAssignmentsKeepDestinationAllocator) {
  const auto first = std::make_shared<AllocationState>();
  const auto second = std::make_shared<AllocationState>();
  {
    CountTree source{CountAllocator{first}};
    CountTree destination{CountAllocator{second}};
    source[1] = 10;
    source[2] = 20;
    destination[9] = 90;
    destination = source;
    EXPECT_EQ(destination.get_allocator().state, second);
    EXPECT_EQ(destination.at(2), 20);
    source[3] = 30;
    destination = std::move(source);
    EXPECT_EQ(destination.get_allocator().state, second);
    EXPECT_EQ(destination.at(3), 30);
    AvlTestAccess::Check(destination);
    AvlTestAccess::Check(source);
  }
  EXPECT_EQ(first->allocated, first->deallocated);
  EXPECT_EQ(second->allocated, second->deallocated);
}

TEST(AvlAllocator, PropagatingAssignmentsTransferAllocator) {
  using PropAllocator = CountingAllocator<std::pair<const int, int>, true>;
  using PropTree = avl<int, int, std::less<int>, PropAllocator>;
  const auto first = std::make_shared<AllocationState>();
  const auto second = std::make_shared<AllocationState>();
  {
    PropTree source{PropAllocator{first}};
    PropTree destination{PropAllocator{second}};
    source[1] = 10;
    destination[2] = 20;
    destination = source;
    EXPECT_EQ(destination.get_allocator().state, first);
    EXPECT_EQ(destination.at(1), 10);
    PropTree moved{PropAllocator{second}};
    moved[3] = 30;
    moved = std::move(destination);
    EXPECT_EQ(moved.get_allocator().state, first);
    EXPECT_EQ(moved.at(1), 10);
    AvlTestAccess::Check(moved);
  }
  EXPECT_EQ(first->allocated, first->deallocated);
  EXPECT_EQ(second->allocated, second->deallocated);
}

struct ThrowOnCopy {
  static inline int alive = 0;
  static inline int copies_remaining = -1;
  int value;
  explicit ThrowOnCopy(int initial) : value(initial) { ++alive; }
  ThrowOnCopy(const ThrowOnCopy& other) : value(other.value) {
    if (copies_remaining == 0) {
      throw std::runtime_error("copy failed");
    }
    if (copies_remaining > 0) {
      --copies_remaining;
    }
    ++alive;
  }
  ThrowOnCopy(ThrowOnCopy&& other) noexcept : value(other.value) { ++alive; }
  ~ThrowOnCopy() { --alive; }
};

TEST(AvlExceptions, FailedValueConstructionReleasesAllocatedNode) {
  using A = CountingAllocator<std::pair<const int, ThrowOnCopy>>;
  using Tree = avl<int, ThrowOnCopy, std::less<int>, A>;
  const auto state = std::make_shared<AllocationState>();
  {
    Tree tree{A{state}};
    tree.insert({1, ThrowOnCopy{10}});
    const Tree::value_type value{2, ThrowOnCopy{20}};
    const int alive_before = ThrowOnCopy::alive;
    ThrowOnCopy::copies_remaining = 0;
    EXPECT_THROW(tree.insert(value), std::runtime_error);
    ThrowOnCopy::copies_remaining = -1;
    EXPECT_EQ(ThrowOnCopy::alive, alive_before);
    EXPECT_EQ(tree.size(), 1U);
    EXPECT_EQ(state->allocated - state->deallocated, 1U);
    EXPECT_EQ(tree.at(1).value, 10);
    AvlTestAccess::Check(tree);
  }
  EXPECT_EQ(ThrowOnCopy::alive, 0);
  EXPECT_EQ(state->allocated, state->deallocated);
}

TEST(AvlExceptions, FailedCopyConstructionDestroysPartialCopy) {
  using A = CountingAllocator<std::pair<const int, ThrowOnCopy>>;
  using Tree = avl<int, ThrowOnCopy, std::less<int>, A>;
  const auto state = std::make_shared<AllocationState>();
  {
    Tree source{A{state}};
    for (int key = 0; key < 6; ++key) {
      source.insert({key, ThrowOnCopy{key}});
    }
    ThrowOnCopy::copies_remaining = 2;
    EXPECT_THROW({ Tree copy(source); }, std::runtime_error);
    ThrowOnCopy::copies_remaining = -1;
    EXPECT_EQ(ThrowOnCopy::alive, 6);
    EXPECT_EQ(state->allocated - state->deallocated, 6U);
    EXPECT_EQ(source.size(), 6U);
    AvlTestAccess::Check(source);
  }
  EXPECT_EQ(ThrowOnCopy::alive, 0);
  EXPECT_EQ(state->allocated, state->deallocated);
}

struct ThrowingDefault {
  static inline bool fail = false;
  int value = 0;
  ThrowingDefault() {
    if (fail) {
      throw std::runtime_error("default construction failed");
    }
  }
};

TEST(AvlExceptions, ExistingSubscriptDoesNotConstructMappedValue) {
  avl<int, ThrowingDefault> tree;
  tree[1].value = 10;
  ThrowingDefault::fail = true;
  EXPECT_NO_THROW(EXPECT_EQ(tree[1].value, 10));
  EXPECT_THROW(tree[2], std::runtime_error);
  ThrowingDefault::fail = false;
  EXPECT_EQ(tree.size(), 1U);
  AvlTestAccess::Check(tree);
}

struct ThrowingLess {
  std::shared_ptr<bool> fail;
  bool operator()(int left, int right) const {
    if (*fail) {
      throw std::runtime_error("comparison failed");
    }
    return left < right;
  }
};

TEST(AvlExceptions, ComparatorFailureLeavesTreeUnchanged) {
  const auto fail = std::make_shared<bool>(false);
  avl<int, int, ThrowingLess> tree(ThrowingLess{fail});
  tree[2] = 20;
  tree[1] = 10;
  *fail = true;
  EXPECT_THROW(tree.insert({3, 30}), std::runtime_error);
  EXPECT_THROW(tree.erase(1), std::runtime_error);
  EXPECT_THROW(tree.lower_bound(1), std::runtime_error);
  EXPECT_THROW(tree.upper_bound(1), std::runtime_error);
  *fail = false;
  EXPECT_EQ(tree.size(), 2U);
  EXPECT_EQ(tree.at(1), 10);
  EXPECT_EQ(tree.at(2), 20);
  AvlTestAccess::Check(tree);
}

TEST(Allocator, CustomAllocatorWorksWithAvl) {
  using A = Allocator<std::pair<const int, std::string>>;
  avl<int, std::string, std::less<int>, A> tree;
  tree[2] = "two";
  tree.insert({1, "one"});
  tree.insert({3, "three"});
  EXPECT_EQ(tree.at(2), "two");
  tree.erase(2);
  EXPECT_EQ(tree.begin()->second, "one");
  EXPECT_EQ(tree.rbegin()->second, "three");
  AvlTestAccess::Check(tree);
}

struct DereferenceLess {
  bool operator()(const std::unique_ptr<int>& left,
                  const std::unique_ptr<int>& right) const {
    return *left < *right;
  }
};

TEST(Allocator, AlwaysEqualAllocatorSupportsMovingMoveOnlyKeys) {
  using Key = std::unique_ptr<int>;
  using A = Allocator<std::pair<const Key, int>>;
  using Tree = avl<Key, int, DereferenceLess, A>;
  Tree source;
  source[std::make_unique<int>(2)] = 20;
  source[std::make_unique<int>(1)] = 10;
  Tree destination;
  destination[std::make_unique<int>(9)] = 90;
  destination = std::move(source);
  EXPECT_EQ(destination.at(std::make_unique<int>(2)), 20);
  EXPECT_EQ(destination.size(), 2U);
  EXPECT_EQ(*destination.begin()->first, 1);
  AvlTestAccess::Check(source);
  AvlTestAccess::Check(destination);
}

struct alignas(64) OverAlignedValue {
  int value;
};

TEST(Allocator, AllocatesAlignedArraysForStandardContainer) {
  std::vector<OverAlignedValue, Allocator<OverAlignedValue>> values;
  for (int index = 0; index < 129; ++index) {
    values.push_back(OverAlignedValue{index});
  }
  EXPECT_EQ(reinterpret_cast<std::uintptr_t>(values.data()) %
                alignof(OverAlignedValue),
            0U);
  for (int index = 0; index < 129; ++index) {
    EXPECT_EQ(values[static_cast<std::size_t>(index)].value, index);
  }
}

TEST(Allocator, HandlesEmptyAllocationAndRejectsSizeOverflow) {
  Allocator<int> allocator;
  int* empty = allocator.allocate(0);
  allocator.deallocate(empty, 0);
  const auto excessive = allocator.max_size() + 1;
  EXPECT_THROW(static_cast<void>(allocator.allocate(excessive)),
               std::bad_array_new_length);
  EXPECT_EQ(allocator, Allocator<double>{});
}

}

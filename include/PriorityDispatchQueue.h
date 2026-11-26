#pragma once
// PriorityDispatchQueue.h - generic priority queue template (UNIT IV). Header-only, complete.  [Owner: Rishi]
// Compare(a, b) == true means "a must be dispatched BEFORE b" (same convention as std::sort).
// For missions use MissionPriorityComparator (priority first, then mission ID).
#include <algorithm>
#include <functional>
#include <utility>
#include <vector>
#include "Exceptions.h"

namespace ReliefOps::Logistics {

template <typename T, typename Compare = std::less<T>>
class PriorityDispatchQueue {
public:
    explicit PriorityDispatchQueue(Compare comp = Compare()) : comp_(std::move(comp)) {}

    void insert(const T& item) {                              // inserting elements
        heap_.push_back(item);
        std::push_heap(heap_.begin(), heap_.end(), heapOrder());
    }
    T removeHighest() {                                       // removing the highest-priority element
        if (heap_.empty()) throw EmptyQueueException();
        std::pop_heap(heap_.begin(), heap_.end(), heapOrder());
        T top = std::move(heap_.back());
        heap_.pop_back();
        return top;
    }
    const T& viewNext() const {                               // viewing the next dispatch
        if (heap_.empty()) throw EmptyQueueException();
        return heap_.front();
    }
    bool empty() const noexcept { return heap_.empty(); }     // emptiness check
    std::size_t size() const noexcept { return heap_.size(); }
    void clear() noexcept { heap_.clear(); }

    // Copy of the contents in dispatch order (uses std::sort with the same comparator).
    std::vector<T> sortedView() const {
        std::vector<T> copy(heap_);
        std::sort(copy.begin(), copy.end(), comp_);
        return copy;
    }
    // Visit every queued element (std::for_each over the underlying vector).
    template <typename Func>
    void forEach(Func f) const { std::for_each(heap_.begin(), heap_.end(), f); }

private:
    // std heap algorithms keep the "largest" element at the front, so we invert Compare:
    // element x is "smaller" than y when y must be dispatched before x.
    auto heapOrder() const {
        return [this](const T& a, const T& b) { return comp_(b, a); };
    }
    std::vector<T> heap_;
    Compare comp_;
};

}  // namespace ReliefOps::Logistics

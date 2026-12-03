// src/memory/context_builder.cpp — YOU IMPLEMENT. Spec §4.4.

#include "memory/context_builder.h"
#include "util/min_heap.h"

#include <algorithm>
#include <utility>

ContextPlan select_context(const std::vector<ContextItem>& items,
                           std::size_t budget, std::size_t keep_recent) { // returns a plan for which items to keep, in ascending index order
    ContextPlan plan; 
    for (const auto& item : items) plan.total_tokens += item.tokens;

    std::vector<bool> keep(items.size(), true);
    if (plan.total_tokens > budget) {
        MinHeap<std::pair<int, std::size_t>> candidates;
        const auto recent_start = items.size() - std::min(keep_recent, items.size());
        for (std::size_t i = 0; i < recent_start; ++i) {
            if (!items[i].pinned && items[i].role != Role::System) {
                candidates.push({drop_rank(items[i].role), i});
            }
        }
        //The index breaks ties so older messages are the first to go
        while (plan.total_tokens > budget && !candidates.empty()) {
            const auto index = candidates.pop().second;
            keep[index] = false;
            plan.total_tokens -= items[index].tokens;
        }
    }

    for (std::size_t i = 0; i < items.size(); ++i) {
        if (keep[i]) plan.keep.push_back(i);
    }
    plan.over_budget = plan.total_tokens > budget;
    return plan;
}

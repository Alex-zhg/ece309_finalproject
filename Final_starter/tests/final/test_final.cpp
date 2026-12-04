// tests/final/test_final.cpp — YOUR TEST SUITE (spec §8).
//
// You need at least 20 tests. The 8 examples below are given and count:
//   Memory  (4): heap, lru, bst, ctx
//   Policy  (2): pol x2
//   Skills  (2): graph, index
// Write at least 12 more of your own, covering the list in spec §8.
// Name tests <area>_<what> with the areas heap, lru, bst, ctx, pol, graph,
// index, so the summary groups them.
//
//   ./build/test_final              run everything
//   ./build/test_final lru_         only tests whose names start with lru_
//   ./build/test_final =lru_evicts_least_recently_used    one test, exactly
//   ./build/test_final --list       list test names
//
// If a sanitizer error (ASan/UBSan) aborts the run, the tests after it do
// not run: rerun the failing test alone with =its_name and read the FIRST
// stack frame that is in your own file.
//
// CHECK_EQ(a, b) prints both values when it fails (vectors too), so prefer
// it over CHECK(a == b).
//
// Helpers you can use (tests/test_helpers.h): TempDir, write_text,
// write_skill, FixedPolicy, ScriptedConfirmer, LinesInput, StringOutput,
// parse_ok, args1. ManualClock is in policy/policy.h.

#include "../mini_test.h"
#include "../test_helpers.h"

#include "memory/context_builder.h"
#include "memory/memory_index.h"
#include "memory/memory_store.h"
#include "policy/policies.h"
#include "policy/policy_chain.h"
#include "skills/dep_graph.h"
#include "skills/skill_catalog.h"
#include "skills/skill_index.h"
#include "util/lru_cache.h"
#include "util/min_heap.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

// =========================================================================
// Memory — 4 examples
// =========================================================================

// Example 1 (heap): items come back smallest first, duplicates included.
TEST(heap_pops_in_order) {
    MinHeap<int> h;
    for (int x : {5, 1, 4, 1, 3}) h.push(x);
    CHECK_EQ(h.size(), std::size_t{5});
    CHECK_EQ(h.top(), 1);
    std::vector<int> got;
    while (!h.empty()) got.push_back(h.pop());
    CHECK_EQ(got, (std::vector<int>{1, 1, 3, 4, 5}));
}

TEST(heap_empty_operations_throw) { //Top and pop throw out of range when heap empty
    MinHeap<int> heap;
    CHECK_THROWS(heap.top(), std::out_of_range);
    CHECK_THROWS(heap.pop(), std::out_of_range);
}

TEST(heap_top_k_boundaries_and_comparator) { // top_k() capable of handling k=0, empty input, k>n, and a custom comparator
    const std::vector<int> values{4, 1, 7, 1};
    CHECK(top_k(values, 0).empty());
    CHECK(top_k(std::vector<int>{}, 3).empty());
    CHECK_EQ(top_k(values, 9), (std::vector<int>{7, 4, 1, 1}));
    auto greater = [](int a, int b) { return a > b; };
    CHECK_EQ(top_k(values, 3, greater), (std::vector<int>{1, 1, 4}));
}

TEST(heap_top_k_matches_sort) { // top_k() returns the same k largest items as a sort (faster when k << n)
    std::mt19937 random(050507);
    std::vector<unsigned> values(100000);
    for (auto& value : values) value = random();

    using Clock = std::chrono::steady_clock;
    using Milliseconds = std::chrono::duration<double, std::milli>;
    const auto start = Clock::now();
    const auto best = top_k(values, 10);
    const auto after_heap = Clock::now();
    std::sort(values.begin(), values.end(), std::greater<unsigned>{});
    const auto after_sort = Clock::now();

    values.resize(10);
    CHECK_EQ(best, values);
    std::printf("100000 values, k=10: top_k %.3f ms, full sort %.3f ms\n",
                Milliseconds(after_heap - start).count(),
                Milliseconds(after_sort - after_heap).count());
}

// Example 2 (lru): the least recently USED entry is evicted, and get()
// counts as a use.
TEST(lru_evicts_least_recently_used) {
    LruCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    REQUIRE(c.get("a") != nullptr);   // "a" is now the most recent
    c.put("c", 3);                    // full: "b" must go
    CHECK(c.contains("a"));
    CHECK(!c.contains("b"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));
    CHECK_EQ(c.stats().evictions, std::size_t{1});
}

TEST(lru_zero_and_one_capacity) { // Capacity 0 never stores anything; capacity 1 replaces the single entry
    LruCache<int, int> zero(0);
    zero.put(1, 10);
    CHECK_EQ(zero.size(), std::size_t{0});
    CHECK(zero.get(1) == nullptr);
    CHECK_EQ(zero.stats().misses, std::size_t{1});
    CHECK_EQ(zero.stats().evictions, std::size_t{0});

    LruCache<int, int> one(1);
    one.put(1, 10);
    one.put(1, 11);
    const int* value = one.get(1);
    REQUIRE(value != nullptr);
    CHECK_EQ(*value, 11);
    one.put(2, 20);
    CHECK(one.get(1) == nullptr);
    one.clear();
    CHECK(one.keys_mru_to_lru().empty());
    CHECK_EQ(one.stats().hits, std::size_t{1});
    CHECK_EQ(one.stats().misses, std::size_t{1});
    CHECK_EQ(one.stats().evictions, std::size_t{1});
    one.put(3, 30);
    CHECK(one.contains(3));
}

TEST(lru_update_and_erase_order) { //Updating an existing key moves it to the front, and erase() removes a key and updates the order
    LruCache<int, int> cache(4);
    for (int key : {1, 2, 3, 4}) cache.put(key, key);
    cache.put(2, 20);
    CHECK(cache.contains(1));
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<int>{2, 4, 3, 1}));
    REQUIRE(cache.erase(2));
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<int>{4, 3, 1}));
    REQUIRE(cache.erase(3));
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<int>{4, 1}));
    REQUIRE(cache.erase(1));
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<int>{4}));
    CHECK(!cache.erase(1));
    CHECK_EQ(cache.stats().hits, std::size_t{0});
    CHECK_EQ(cache.stats().misses, std::size_t{0});
    CHECK_EQ(cache.stats().evictions, std::size_t{0});
}

// Example 3 (bst): removing a node with two children keeps the tree sorted,
// keeps every other record, and lowers size() by exactly one.
TEST(bst_remove_two_children) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 60, 80}) REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(t.remove(70));
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 60, 80}));
    CHECK(t.find(70) == nullptr);
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{4});
}

TEST(bst_remove_root_and_reuse_tree) { //Removing the root node with two children keeps the tree sorted, and the tree can be reused after that
    MemoryIndex tree;
    for (std::uint64_t id : {5, 2, 9, 7, 8}) {
        REQUIRE(tree.insert({id, std::to_string(id)}));
    }
    CHECK_EQ(tree.height(), std::size_t{4});
    CHECK(!tree.insert({7, "duplicate"}));
    CHECK(!tree.remove(4));
    REQUIRE(tree.remove(5));
    REQUIRE(tree.find(7) != nullptr);
    CHECK_EQ(tree.find(7)->text, std::string("7"));
    std::vector<std::uint64_t> ids;
    tree.for_each_in_order([&](const MemoryRecord& rec) { ids.push_back(rec.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{2, 7, 8, 9}));
    REQUIRE(tree.remove(9));
    REQUIRE(tree.remove(2));
    REQUIRE(tree.remove(7));
    REQUIRE(tree.find(8) != nullptr);
    CHECK_EQ(tree.size(), std::size_t{1});
    REQUIRE(tree.remove(8));
    CHECK_EQ(tree.height(), std::size_t{0});
    REQUIRE(tree.insert({3, "new"}));
    tree.clear();
    CHECK_EQ(tree.size(), std::size_t{0});
    CHECK(tree.find(3) == nullptr);
}

TEST(bst_ordered_and_shuffled_heights) { 
    MemoryIndex ordered, shuffled;
    std::vector<std::uint64_t> ids;
    for (std::uint64_t id = 1; id <= 1000; ++id) {
        ids.push_back(id);
        REQUIRE(ordered.insert({id, ""}));
    }
    std::mt19937 rng(050507);
    std::shuffle(ids.begin(), ids.end(), rng);
    for (auto id : ids) REQUIRE(shuffled.insert({id, ""}));
    std::printf("1000 IDs: ordered height %zu, shuffled height %zu\n",
                ordered.height(), shuffled.height());
    CHECK_EQ(ordered.height(), std::size_t{1000});
    for (std::uint64_t id = 1001; id <= 5000; ++id) REQUIRE(ordered.insert({id, ""}));
    CHECK_EQ(ordered.height(), std::size_t{5000});
    std::uint64_t visited = 0;
    ordered.for_each_in_order([&](const MemoryRecord& rec) { CHECK_EQ(rec.id, ++visited); });
    CHECK_EQ(visited, std::uint64_t{5000});
}

// Example 4 (ctx): the worked example in spec §4.4.
TEST(ctx_spec_example) {
    std::vector<ContextItem> items{
        {Role::System, 10, false},     // 0  protected
        {Role::User, 10, false},       // 1
        {Role::Assistant, 10, false},  // 2  dropped 3rd (oldest assistant)
        {Role::Tool, 10, false},       // 3  dropped 1st
        {Role::Assistant, 10, false},  // 4
        {Role::Tool, 10, false},       // 5  dropped 2nd
        {Role::User, 10, false},       // 6  recent: protected
        {Role::Assistant, 10, false}}; // 7  recent: protected
    ContextPlan p = select_context(items, 50, 2);
    CHECK_EQ(p.keep, (std::vector<std::size_t>{0, 1, 4, 6, 7}));
    CHECK_EQ(p.total_tokens, std::size_t{50});
    CHECK(!p.over_budget);
}

TEST(ctx_protected_items_exceed_budget) { //If the protected items exceed the budget, they are all kept and over_budget is true
    std::vector<ContextItem> items{
        {Role::System, 3, false}, {Role::Tool, 5, true},
        {Role::User, 4, false}, {Role::Tool, 2, false}};
    const auto plan = select_context(items, 9, 1);
    CHECK_EQ(plan.keep, (std::vector<std::size_t>{0, 1, 3}));
    CHECK_EQ(plan.total_tokens, std::size_t{10});
    CHECK(plan.over_budget);
}

TEST(ctx_budget_and_recent_boundaries) { //If budget is the sum of all items, they are all kept. If keep_recent is larger than the number of items, all items are recent and none are dropped.
    const std::vector<ContextItem> items{{Role::User, 2, false}, {Role::Tool, 1, false}};
    const std::vector<std::size_t> both{0, 1};
    const auto exact = select_context(items, 3, 0);
    CHECK_EQ(exact.keep, both);
    CHECK_EQ(exact.total_tokens, std::size_t{3});
    CHECK(!exact.over_budget);

    const auto all_recent = select_context(items, 0, 5);
    CHECK_EQ(all_recent.keep, both);
    CHECK(all_recent.over_budget);

    const auto none = select_context(items, 0, 0);
    CHECK(none.keep.empty());
    CHECK_EQ(none.total_tokens, std::size_t{0});
    CHECK(!none.over_budget);
}

// =========================================================================
// Policy — 2 examples
// =========================================================================

// Example 5 (pol): the sliding window. A request exactly `window` seconds
// after an allowed one no longer counts it.
TEST(pol_rate_limit_window_boundary) {
    ManualClock clock(100);
    RateLimitPolicy p(2, 10.0, clock);   // at most 2 per 10 s
    CommandRequest req;
    req.program = "ls";
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 100
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 101
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Deny);    // t = 102: two in the window
    clock.advance(8);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 110: 100 has left (110 - 100 = 10)
    CHECK(p.tracked() <= 2u);
}

// Example 6 (pol): first Deny wins and later policies are not asked; with no
// Deny, the FIRST Ask is returned unchanged.
TEST(pol_chain_first_deny_stops_first_ask_wins) {
    auto ask1 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask1");
    auto ask2 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask2");
    PolicyChain chain;
    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok")));
    REQUIRE(chain.add(std::move(ask1)));
    REQUIRE(chain.add(std::move(ask2)));
    CommandRequest req;
    req.program = "git";
    Decision d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("ask1"));

    auto deny = std::make_unique<FixedPolicy>(Decision::Kind::Deny, "no");
    auto after = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "after");
    FixedPolicy* after_ptr = after.get();   // still valid: the chain owns it now
    REQUIRE(chain.add(std::move(deny)));
    REQUIRE(chain.add(std::move(after)));
    d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("no"));
    CHECK_EQ(after_ptr->calls, 0);     // never evaluated: the chain stopped at the Deny
}

TEST(pol_program_and_argument_rules) { //Policies that check the program name and arguments behave as expected, returning Allow, Ask, or Deny based on the rules defined
    using Kind = Decision::Kind;
    AllowlistPolicy allowed({"git"});
    ConfirmPolicy confirm({"git"});
    ArgumentPatternPolicy patterns({"", "git push"});
    CommandRequest req{"git", {"status"}, ""};
    CHECK(allowed.evaluate(req).kind == Kind::Allow);
    CHECK(confirm.evaluate(req).kind == Kind::Ask);
    CHECK(patterns.evaluate(req).kind == Kind::Allow);
    req.args = {"push", "origin"};
    CHECK(patterns.evaluate(req).kind == Kind::Deny);
    req.program = "git-helper";
    CHECK(allowed.evaluate(req).kind == Kind::Deny);
    CHECK(confirm.evaluate(req).kind == Kind::Allow);
}

TEST(pol_nested_chain_preserves_leaf_decisions) { //policy chains nested inside other chains preserve the leaf policy's decision and reason
    using Kind = Decision::Kind;
    PolicyChain outer;
    CommandRequest req{"echo", {}, ""};
    CHECK(!outer.add(nullptr));
    CHECK_EQ(outer.size(), std::size_t{0});
    CHECK(outer.evaluate(req).kind == Kind::Deny);

    auto inner = std::make_unique<PolicyChain>();
    inner->add(std::make_unique<ArgumentPatternPolicy>(std::vector<std::string>{"blocked"}));
    outer.add(std::move(inner));
    auto decision = outer.evaluate(req);
    CHECK(decision.kind == Kind::Allow);
    CHECK_EQ(decision.policy, std::string("chain"));
    req.args = {"blocked"};
    decision = outer.evaluate(req);
    CHECK(decision.kind == Kind::Deny);
    CHECK_EQ(decision.policy, std::string("patterns"));
    CHECK(!decision.reason.empty());
}

TEST(pol_zero_limit_never_records) { //A RateLimitPolicy with a limit of 0 always denies and never records any timestamps
    ManualClock clock;
    RateLimitPolicy policy(0, 10, clock);
    CHECK(policy.evaluate({}).kind == Decision::Kind::Deny);
    CHECK_EQ(policy.tracked(), std::size_t{0});
}

// =========================================================================
// Skills — 2 examples
// =========================================================================

// Example 7 (graph): post-order load order, and a cycle message that lists
// only the nodes still on the DFS path (b is already finished).
TEST(graph_order_and_cycle_message) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    g.add_edge("a", "b");   // a requires b
    g.add_edge("a", "c");
    g.add_edge("b", "d");
    g.add_edge("c", "d");   // diamond: d is reached twice, but it is not a cycle
    std::vector<std::string> order;
    std::string error;
    REQUIRE(g.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "b", "c", "a"}));

    g.add_edge("c", "a");   // now a -> c -> a is a cycle
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> c -> a"));
}

// Example 8 (index): rank by number of distinct query words; ties go to the
// smaller doc id.
TEST(index_ranking_and_ties) {
    SkillIndex ix;
    ix.add(0, "format numbers");
    ix.add(1, "csv report with table and numbers");
    ix.add(2, "table format");
    ix.add(3, "unrelated");
    CHECK_EQ(ix.search("csv table numbers", 10), (std::vector<std::size_t>{1, 0, 2}));
    CHECK_EQ(ix.search("format table", 1), (std::vector<std::size_t>{2}));
    REQUIRE(ix.postings("numbers") != nullptr);
    CHECK_EQ(*ix.postings("numbers"), (std::vector<std::size_t>{0, 1}));
}

// =========================================================================
// Your tests (at least 12 more). Spec §8 lists what they must cover.
// =========================================================================

TEST(graph_chain_and_errors) { //The graph can have missing requirements, and the first one encountered is reported in an error message
    DepGraph graph;
    for (auto node : {"a", "b", "c"}) REQUIRE(graph.add_node(node));
    CHECK(!graph.add_node("a"));
    CHECK(!graph.add_edge("missing", "a"));
    graph.add_edge("a", "b");
    graph.add_edge("b", "c");
    CHECK(!graph.add_edge("a", "b"));
    std::vector<std::string> order;
    std::string error = "unchanged";
    REQUIRE(graph.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"c", "b", "a"}));
    CHECK_EQ(error, std::string("unchanged"));
    graph.add_edge("c", "a");
    graph.add_edge("c", "gone");
    CHECK(!graph.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> b -> c -> a"));
    CHECK(!graph.order_from("gone", &order, &error));
    CHECK_EQ(error, std::string("unknown: gone"));
    graph.add_node("self");
    graph.add_edge("self", "self");
    CHECK(!graph.order_from("self", &order, &error));
    CHECK_EQ(error, std::string("cycle: self -> self"));
}

TEST(graph_dependents_of_missing_skill) { //The dependents() function can be called on a skill that is not in the graph, and it returns all skills that require it directly or indirectly, sorted by BFS distance and alphabetically within the same distance
    DepGraph graph;
    for (auto node : {"z", "b", "a"}) graph.add_node(node);
    graph.add_edge("z", "gone");
    graph.add_edge("b", "gone");
    graph.add_edge("a", "b");
    graph.add_edge("a", "z");
    graph.add_edge("b", "a");
    CHECK_EQ(graph.node_count(), std::size_t{3});
    CHECK_EQ(graph.dependents("gone"), (std::vector<std::string>{"b", "z", "a"}));
    CHECK_EQ(graph.dependents("b"), (std::vector<std::string>{"a"}));
    std::vector<std::string> order;
    std::string error;
    CHECK(!graph.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("missing: gone (required by b)"));
}

TEST(index_repeated_words_and_empty_results) { //Index can handle repeated words, and search returns empty results for unknown words, empty queries, or k=0
    SkillIndex index;
    index.add(3, "CSV csv table");
    index.add(8, "csv format table");
    REQUIRE(index.postings("csv") != nullptr);
    CHECK_EQ(*index.postings("csv"), (std::vector<std::size_t>{3, 8}));
    CHECK_EQ(index.word_count(), std::size_t{3});
    CHECK(index.postings("unknown") == nullptr);
    CHECK_EQ(index.search("format csv CSV", 5), (std::vector<std::size_t>{8, 3}));
    CHECK(index.search("unknown", 2).empty());
    CHECK(index.search("", 2).empty());
    CHECK(index.search("csv", 0).empty());
}

TEST(index_matches_linear_search) { //skill_index search() returns the same results as a linear search of the original documents, and it is faster for large numbers of documents
    using Clock = std::chrono::steady_clock;
    using Milliseconds = std::chrono::duration<double, std::milli>;
    const std::vector<std::string> queries{"topic7", "group3 topic1", "topic42 group0", "missing"};
    for (std::size_t count : {100, 1000, 5000}) {
        SkillIndex index;
        std::vector<std::string> docs;
        for (std::size_t id = 0; id < count; ++id) {
            docs.push_back("topic" + std::to_string(id % 50) + " group" + std::to_string(id % 11));
            index.add(id, docs.back());
        }
        double index_ms = 0, linear_ms = 0;
        for (const auto& query : queries) {
            const auto start = Clock::now();
            const auto actual = index.search(query, 10);
            const auto middle = Clock::now();
            const auto expected = linear_search(docs, query, 10);
            const auto end = Clock::now();
            CHECK_EQ(actual, expected);
            index_ms += Milliseconds(middle - start).count();
            linear_ms += Milliseconds(end - middle).count();
        }
        std::printf("%zu docs: index %.3f ms/query, linear %.3f ms/query\n",
                    count, index_ms / queries.size(), linear_ms / queries.size());
    }
}

int main(int argc, char** argv) { return mt::run_all(argc, argv); }

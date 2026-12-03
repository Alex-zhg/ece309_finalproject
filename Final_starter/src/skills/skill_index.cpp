#include "skills/skill_index.h"
#include "util/min_heap.h"
#include "util/text.h"

void SkillIndex::add(std::size_t doc_id, std::string_view text) {
    for (const auto& word : unique_tokens(text)) postings_[word].push_back(doc_id);
}

const std::vector<std::size_t>* SkillIndex::postings(std::string_view word) const {
    auto it = postings_.find(std::string(word));
    return it == postings_.end() ? nullptr : &it->second;
}

std::size_t SkillIndex::word_count() const noexcept { return postings_.size(); }

std::vector<std::size_t> SkillIndex::search(std::string_view query, std::size_t k) const {
    if (k == 0) return {};
    std::unordered_map<std::size_t, std::size_t> scores;
    for (const auto& word : unique_tokens(query)) {
        if (const auto* ids = postings(word)) {
            for (auto id : *ids) ++scores[id];
        }
    }
    struct Match { std::size_t id, score; };
    std::vector<Match> matches;
    for (const auto& [id, score] : scores) matches.push_back({id, score});
    auto worse = [](const Match& a, const Match& b) {
        if (a.score == b.score) return a.id > b.id;
        return a.score < b.score;
    };
    std::vector<std::size_t> result;
    for (const auto& match : top_k(matches, k, worse)) result.push_back(match.id);
    return result;
}

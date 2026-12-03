// src/skills/dep_graph.cpp — YOU IMPLEMENT. Spec §6.2.

#include "skills/dep_graph.h"

#include <algorithm>

std::size_t DepGraph::find_skill(const std::string& name) const {
    for (std::size_t i = 0; i < skills_.size(); ++i) {
        if (skills_[i].name == name) return i;
    }
    return skills_.size();
}

bool DepGraph::add_node(const std::string& name) {
    if (has_node(name)) return false;
    skills_.push_back({name, {}});
    return true;
}

bool DepGraph::add_edge(const std::string& from, const std::string& to) {
    const auto source = find_skill(from);
    if (source == skills_.size()) return false;
    auto& edges = skills_[source].requirements;
    if (std::find(edges.begin(), edges.end(), to) != edges.end()) return false;
    edges.push_back(to);
    return true;
}

bool DepGraph::has_node(const std::string& name) const { return find_skill(name) < skills_.size(); }

std::size_t DepGraph::node_count() const noexcept { return skills_.size(); }

const std::vector<std::string>& DepGraph::requirements(const std::string& name) const {
    static const std::vector<std::string> empty;
    const auto index = find_skill(name);
    return index == skills_.size() ? empty : skills_[index].requirements;
}

bool DepGraph::visit(std::size_t node, std::vector<Color>& colors,
                     std::vector<std::string>& path, std::vector<std::string>& order,
                     std::string& error) const {
    const auto& skill = skills_[node];
    colors[node] = Color::Gray;
    path.push_back(skill.name);
    for (const auto& dep : skill.requirements) {
        const auto target = find_skill(dep);
        if (target == skills_.size()) {
            error = "missing: " + dep + " (required by " + skill.name + ")";
            return false;
        }
        const Color color = colors[target];
        if (color == Color::Gray) {
            error = "cycle: ";
            for (auto it = std::find(path.begin(), path.end(), dep); it != path.end(); ++it) {
                error += *it + " -> ";
            }
            error += dep;
            return false;
        }
        if (color == Color::White && !visit(target, colors, path, order, error)) return false;
    }
    path.pop_back();
    colors[node] = Color::Black;
    order.push_back(skill.name);
    return true;
}

bool DepGraph::order_from(const std::string& root, std::vector<std::string>* out,
                          std::string* error) const {
    const auto start = find_skill(root);
    if (start == skills_.size()) {
        *error = "unknown: " + root;
        return false;
    }
    std::vector<Color> colors(skills_.size(), Color::White);
    std::vector<std::string> path;
    out->clear();
    return visit(start, colors, path, *out, *error);
}

std::vector<std::string> DepGraph::dependents(const std::string& name) const {
    std::vector<bool> seen(skills_.size(), false);
    const auto start = find_skill(name);
    if (start < skills_.size()) seen[start] = true;
    std::vector<std::string> level{name}, result;
    while (!level.empty()) {
        std::vector<std::string> next;
        for (const auto& target : level) {
            for (std::size_t i = 0; i < skills_.size(); ++i) {
                if (seen[i]) continue;
                const auto& edges = skills_[i].requirements;
                if (std::find(edges.begin(), edges.end(), target) != edges.end()) {
                    seen[i] = true;
                    next.push_back(skills_[i].name);
                }
            }
        }
        //Alphabetize only skills at the same dist
        std::sort(next.begin(), next.end());
        result.insert(result.end(), next.begin(), next.end());
        level.swap(next);
    }
    return result;
}

#include "policy/policy_chain.h"

#include <utility>

bool PolicyChain::add(std::unique_ptr<Policy> child) {
    if (!child) return false;
    children_.push_back(std::move(child));
    return true;
}

std::size_t PolicyChain::size() const noexcept { return children_.size(); }

Decision PolicyChain::evaluate(const CommandRequest& req) {
    if (children_.empty()) return Decision::deny("No policies configured", name());

    Decision result = Decision::allow("All policies allowed the command", name());
    for (const auto& child : children_) {
        auto decision = child->evaluate(req);
        if (decision.kind == Decision::Kind::Deny) return decision;
        // Keep the first confirmation request while checking for a later denial.
        if (decision.kind == Decision::Kind::Ask && result.kind == Decision::Kind::Allow) {
            result = std::move(decision);
        }
    }
    return result;
}

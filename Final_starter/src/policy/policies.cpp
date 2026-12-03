    #include "policy/policies.h"

#include <utility>

AllowlistPolicy::AllowlistPolicy(const std::vector<std::string>& programs)
    : programs_(programs.begin(), programs.end()) {}

Decision AllowlistPolicy::evaluate(const CommandRequest& req) {
    if (programs_.count(req.program)) {
        return Decision::allow("Listed program: " + req.program, name());
    }
    return Decision::deny("Unlisted program: " + req.program, name());
}

ArgumentPatternPolicy::ArgumentPatternPolicy(std::vector<std::string> patterns)
    : patterns_(std::move(patterns)) {}

Decision ArgumentPatternPolicy::evaluate(const CommandRequest& req) {
    const auto line = req.command_line();
    for (const auto& pattern : patterns_) {
        if (!pattern.empty() && line.find(pattern) != std::string::npos) {
            return Decision::deny("Blocked pattern: " + pattern, name());
        }
    }
    return Decision::allow("Passed pattern checks", name());
}

ConfirmPolicy::ConfirmPolicy(const std::vector<std::string>& programs)
    : programs_(programs.begin(), programs.end()) {}

Decision ConfirmPolicy::evaluate(const CommandRequest& req) {
    if (programs_.count(req.program)) {
        return Decision::ask("Confirmation needed for " + req.program, name());
    }
    return Decision::allow("Program may run without confirmation", name());
}

RateLimitPolicy::RateLimitPolicy(std::size_t max_commands, double window_seconds, const Clock& clock)
    : max_(max_commands), window_(window_seconds), clock_(clock) {}

Decision RateLimitPolicy::evaluate(const CommandRequest&) {
    const double now = clock_.now_seconds();
    while (!times_.empty() && now - times_.front() >= window_) {
        times_.pop();
    }
    if (times_.size() >= max_) return Decision::deny("Command rate limit reached", name());
    times_.push(now);
    return Decision::allow("Within command rate limit", name());
}

std::size_t RateLimitPolicy::tracked() const noexcept { return times_.size(); }

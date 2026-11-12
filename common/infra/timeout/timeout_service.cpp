#include "timeout_service.hpp"

namespace kcftp {

TimeoutService::TimeoutService(std::chrono::milliseconds timeout)
    : deadline(std::chrono::steady_clock::now() + timeout) {}

void TimeoutService::restart(std::chrono::milliseconds timeout) {
    deadline = std::chrono::steady_clock::now() + timeout;
}

bool TimeoutService::expired() const {
    return std::chrono::steady_clock::now() >= deadline;
}

std::uint32_t TimeoutService::remainingMilliseconds() const {
    const auto now = std::chrono::steady_clock::now();
    if (now >= deadline) return 0;
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now);
    return static_cast<std::uint32_t>(remaining.count() + (remaining.count() == 0));
}

}

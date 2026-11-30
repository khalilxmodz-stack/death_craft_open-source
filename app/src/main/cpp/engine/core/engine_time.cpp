#include "engine_time.hpp"

#include <time.h>

#include <algorithm>

namespace DeathEngine {
float EngineTime::update() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    const std::int64_t now = static_cast<std::int64_t>(ts.tv_sec) * 1000000000LL + ts.tv_nsec;
    if (previousNs_ != 0) {
        const float raw = static_cast<float>(now - previousNs_) / 1.0e9f;
        delta_ = std::clamp(raw, 0.001f, 0.10f);
    }
    previousNs_ = now;
    elapsed_ += delta_;
    ++frames_;
    return delta_;
}
}  // namespace DeathEngine

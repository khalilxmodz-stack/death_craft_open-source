#pragma once
#include <cstdint>

namespace DeathEngine {
// Central frame timing service. Delta is clamped to protect gameplay from long stalls.
class EngineTime {
   public:
    float update();
    float deltaSeconds() const {
        return delta_;
    }
    double elapsedSeconds() const {
        return elapsed_;
    }
    std::uint64_t frameCount() const {
        return frames_;
    }

   private:
    std::int64_t previousNs_ = 0;
    float delta_ = 1.0f / 60.0f;
    double elapsed_ = 0.0;
    std::uint64_t frames_ = 0;
};
}  // namespace DeathEngine

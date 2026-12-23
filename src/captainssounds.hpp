#pragma once
#include <rack.hpp>

namespace captainssounds {
    // Voltage clamps
    inline float clamp10VUnipolar(float x) {
        return rack::math::clamp(x, 0.f, 10.f);
    }

    inline float clamp5VBipolar(float x) {
        return rack::math::clamp(x, -5.f, 5.f);
    }
}  // namespace captainssounds

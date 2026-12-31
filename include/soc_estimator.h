#pragma once

#include <stdint.h>
#include <math.h>

class SocEstimator {
public:
    enum class Status {
        Unseeded,       // begin() hasn't been called or the inputs were invalid
        Primed,         // first valid current reading
        Tracking,       // updated SoC
        InvalidCurrent, // sensor disconnected or invalid reading
        Gap             // too much time between readings
    };

    bool begin(double capacityAh, double initialPct, uint32_t maxGapMs, bool positiveIsDischarge);
    Status update(uint32_t nowMs, float averageA, bool disconnectFault);

    double socPercent() const { return percent; }
    double netDischargedAh() const { return netAh; } // negative if more charge went in than out
    bool continuous() const { return haveSample && !missedCurrent; }

private:
    double percent = NAN;
    double netAh = 0;
    double percentPerAh = 0;
    uint32_t gapLimitMs = 0;
    bool flipCurrent = false;

    float previousA = 0;
    uint32_t previousMs = 0;
    bool haveSample = false;
    bool missedCurrent = false; // stays true until we know the starting SoC again
};

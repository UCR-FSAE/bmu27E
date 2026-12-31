#include "soc_estimator.h"

bool SocEstimator::begin(double capacityAh, double initialPct, uint32_t maxGapMs, bool positiveIsDischarge) {
    *this = SocEstimator{}; // clear old readings even if the new settings are invalid

    if (!isfinite(capacityAh) || capacityAh <= 0 || maxGapMs == 0) return false;
    if (!isfinite(initialPct) || initialPct < 0 || initialPct > 100) return false;

    percent = initialPct;
    percentPerAh = 100.0 / capacityAh; // ex. discharging 1 Ah from a 10 Ah pack drops SoC by 10%
    gapLimitMs = maxGapMs;
    flipCurrent = !positiveIsDischarge;
    return true;
}

SocEstimator::Status SocEstimator::update(uint32_t nowMs, float averageA, bool disconnectFault) {
    if (gapLimitMs == 0) return Status::Unseeded;

    if (disconnectFault || !isfinite(averageA)) {
        // Don't average the next reading with one from before the sensor disconnected
        haveSample = false;
        missedCurrent = true;
        return Status::InvalidCurrent;
    }

    const float currentA = flipCurrent ? -averageA : averageA; // positive = discharge
    const float lastA = previousA;
    const uint32_t elapsedMs = nowMs - previousMs; // still works when millis() rolls over

    // Save this reading for the next loop, even if we skipped an interval
    previousA = currentA;
    previousMs = nowMs;

    if (!haveSample) {
        haveSample = true;
        return Status::Primed;
    }

    if (elapsedMs > gapLimitMs) {
        missedCurrent = true;
        return Status::Gap;
    }

    // Average the two readings to estimate the current between them
    constexpr double hoursPerMs = 1.0 / 3600000.0;
    const double intervalA = (double(lastA) + currentA) * 0.5;
    const double dischargedAh = intervalA * elapsedMs * hoursPerMs;

    netAh += dischargedAh;
    percent -= dischargedAh * percentPerAh;
    if (percent > 100) percent = 100;
    if (percent < 0) percent = 0;

    return Status::Tracking;
}

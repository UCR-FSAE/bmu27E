#include "current_sense.h"
#include <Arduino.h>

CurrentReading CurrentFilter::update(float rawA) {
    CurrentReading reading;
    reading.disconnectFault = isfinite(rawA) && rawA < current_constants::disconnectBelowA;
    if (!isfinite(rawA) || reading.disconnectFault) {
        // As soon as an invalid reading comes in, reset the filter so that the next valid reading is not averaged with old values
        count = next = 0;
        return reading;
    }

    samples[next] = rawA;
    next = (next + 1) % current_constants::averageSamples;
    if (count < current_constants::averageSamples) ++count;

    // Recompute the sum to avoid accumulating rounding error over time
    float sum = 0.0f;
    for (unsigned i = 0; i < count; ++i) sum += samples[i];
    reading.averageA = sum / count;
    return reading;
}

float readCurrentA(uint8_t adcPin, float adcRatio, float zeroVolts) {
    if (adcPin == UINT8_MAX || !(adcRatio > 0.0f) || !isfinite(adcRatio)) return NAN;

    const float adcVolts = analogReadMilliVolts(adcPin) * current_constants::voltsPerMillivolt;
    const float sensorVolts = adcVolts / adcRatio;
    return (sensorVolts - zeroVolts) * current_constants::ampsPerVolt;
}

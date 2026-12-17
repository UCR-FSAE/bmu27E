#pragma once

#include "current_constants.h"
#include <math.h>

struct CurrentReading {
    float averageA = NAN; // average current in Amps, or NaN if no samples yet
    bool disconnectFault = false; // true if the current is below the disconnect threshold
};

class CurrentFilter {
public:
    CurrentReading update(float rawA);

private:
    float samples[current_constants::averageSamples] = {};
    unsigned next = 0;
    unsigned count = 0;
};

// Returns signed amps, or NaN if the pin is unset or the ratio is invalid.
float readCurrentA(uint8_t adcPin = current_constants::adcPin,
                   float adcRatio = current_constants::adcRatio,
                   float zeroVolts = current_constants::zeroVolts);

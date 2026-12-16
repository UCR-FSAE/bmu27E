#pragma once

#include "current_constants.h"

// Returns signed amps, or NaN if the pin is unset or the ratio is invalid.
float readCurrentA(uint8_t adcPin = current_constants::adcPin,
                   float adcRatio = current_constants::adcRatio,
                   float zeroVolts = current_constants::zeroVolts);

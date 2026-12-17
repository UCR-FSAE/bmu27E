#pragma once

#include <stdint.h>

namespace current_constants {
// Set values from the board schematic before using readCurrentA().
constexpr uint8_t adcPin = UINT8_MAX;  // GPIO
// ASSUMING STANDARD VOLTAGE DIVIDER: r1 between sensor and ADC, r2 between ADC and GND
constexpr float r1 = 10000.0f;
constexpr float r2 = 15000.0f;

constexpr float adcRatio = r2 / (r1 + r2);

// HOYS 100-S-0100
constexpr int nominalA = 100;

static_assert(nominalA == 100 || nominalA == 200 || nominalA == 400 ||
              nominalA == 500 || nominalA == 560, "Unsupported HOYS rating");
/* 
Sensor voltage at zero current 
(test sensor for actual value; 2.5v is based on the datasheet) */
constexpr float zeroVolts = 2.5f;  

/* 
from datasheet, same value across all models: 
nominal sensitivity (SN) * nominal primary current (IPN) = voltsAtNominalAboveZero 
so in this case, 8mV/A * 100A = 800mV = 0.8V */
constexpr float voltsAtNominalAboveZero = 0.800f; 

/* 
precalculated reciprocal of SN */
constexpr float ampsPerVolt = nominalA / voltsAtNominalAboveZero;

// Number of samples to average for current reading
constexpr unsigned averageSamples = 10;
static_assert(averageSamples > 0, "Current average needs at least one sample");

/* 
Near-ground cutoff (0.1 V at the sensor)
Validate on the board w/ appropriate value*/
constexpr float disconnectBelowA = (0.1f - zeroVolts) * ampsPerVolt;

// SI conversion
constexpr float voltsPerMillivolt = 0.001f;
}  // namespace current_constants

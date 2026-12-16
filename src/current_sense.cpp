#include "current_sense.h"
#include <Arduino.h>

float readCurrentA(uint8_t adcPin, float adcRatio, float zeroVolts) {
    if (adcPin == UINT8_MAX || !(adcRatio > 0.0f) || !isfinite(adcRatio)) return NAN;

    const float adcVolts = analogReadMilliVolts(adcPin) * current_constants::voltsPerMillivolt;
    const float sensorVolts = adcVolts / adcRatio;
    return (sensorVolts - zeroVolts) * current_constants::ampsPerVolt;
}

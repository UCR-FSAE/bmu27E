# bmu27E
Custom BMU with Seeed Studio XIAO ESP32 S3 Plus communicating with TI BQ79600 bridge and BQ79616 battery monitor ICs


Current Sense: 
  1. Configure constants in current_constants.h before using the function, or it will return NaN. 
  2. Calling readCurrentA() returns a signed float that is the amperage reading of the sensor at (or very close to) the time of the call. 
  
  Signal chain: 
    100 A                 Actual current
    ↓
    3.30 V                HOYS output
    ↓ × adcRatio
    1.98 V                Voltage divider output
    ↓
    1980 mV               MCU ADC reading
    ↓ × 0.001
    1.98 V                adcVolts
    ↓ ÷ adcRatio
    3.30 V                sensorVolts
    ↓ − zeroVolts
    0.80 V                Voltage above zero-current offset
    ↓ × ampsPerVolt
    100 A                 Calculated current
  3. CurrentFilter averages the current readings across an arbitrary sized buffer (size def in constants), updating global bms input 'current'. The CurrentReading struct has two return values; float .averageA and bool 
  .disconnectFault. 
  
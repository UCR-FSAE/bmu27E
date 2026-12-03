#include <Arduino.h>
#include "ESP32_CAN.h"

#include "fsm.h"
#include "bq_comm.h"

#ifndef LED_BUILTIN
#define LED_BUILTIN 21
#endif
unsigned long prevMillis = 0;

// CAN messages
ESP32_CAN Can;
static CAN_message_t CAN_outMsg1;
static CAN_message_t CAN_outMsg2;

// ------------- BMS Types -------------
CurrentState curState;
Inputs in;
Outputs out;

// Registers used for verification
#define BRIDGE_PARTID_REG 0x2120   // BQ79600 PARTID (silicon rev, 0x01 = A1 on your board)
#define BQ616_DIR0_ADDR_REG 0x0306 // device address
#define BQ616_PARTID_REG 0x0500    // 0x21 = BQ79616

static bool addrOk = false;

// Stack-read one byte from every 616 and check it against `expected`.
// expected == -1 means "expect the device's own address" (used for DIR0_ADDR).
static bool checkStack(const char *name, uint16_t reg, int expected, uint8_t mask) {
    BmsStatus_t st = bqRead(STACK_READ_VAL, 0, reg, 1, NUM_STACK_DEVICES, &resp, 20);
    bool ok = (st == BMS_OK);
    Serial.printf("  %s: got %d/%d replies (status %d, %d CRC errors)\n", name, resp.num_valid, NUM_STACK_DEVICES,
                  (int)st, resp.crc_errors);
    for (int a = 1; a <= NUM_STACK_DEVICES; a++) {
        int want = (expected < 0) ? a : expected;
        bool good = resp.valid[a] && (resp.data[a][0] & mask) == want;
        if (!good) {
            if (resp.valid[a])
                Serial.printf("    dev %2d: BAD (got 0x%02X, want 0x%02X)\n", a, resp.data[a][0], want);
            else
                Serial.printf("    dev %2d: NO REPLY\n", a);
        }
        ok &= good;
    }
    return ok;
}

int testPower();
int testOvUv(bool cellVoltagesVerified);

void setup() {
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, HIGH);

    Serial.begin(115200);
    delay(2000);

    bqUartInit();
    delay(10);

    bq_wake();

    addrOk = bq_auto_address();
    Serial.printf("bq_auto_address(): %s\n", addrOk ? "PASS" : "FAIL");

    /*BIST TESTS */
    if (!addrOk) {
        Serial.println("Skipping BISTs: device addressing failed.");
    } else {
        Serial.println("Starting power BIST...");
        int powerResult = testPower();

        if (powerResult != 0) {
            Serial.printf("Power BIST failed (result %d); skipping OV/UV BIST.\n", powerResult);
        } else {
            Serial.println("Power BIST passed.");

            // Set true only after you've actually verified cell voltages
            // against the configured OV/UV thresholds.
            int ovuvResult = testOvUv(true);

            if (ovuvResult != 0) {
                Serial.printf("OV/UV BIST did not pass (result %d).\n", ovuvResult);
            } else {
                Serial.println("Both BISTs passed.");
            }
        }
    }

    /* ------------------------------------------------------------------------ */

    Serial.printf("\n\tReading fault summary..\n");

    /*FAULT READING TEST*/
    FaultSummary faultSummary[NUM_STACK_DEVICES]{};
    BridgeFaultSummary bridgeFaultSummary;
    FaultRegisters faultRegs{};
    BridgeFaultRegisters bridgeFaultRegs{};

    BmsStatus_t status = readFaultSummary(faultSummary);

    if (status != BMS_OK) {
        Serial.printf("Reading stack fault summaries failed: %d\n", (int)status);
    } else {
        for (int dev = 0; dev < NUM_STACK_DEVICES; ++dev) {
            FaultSummary &f = faultSummary[dev]; //alias

            Serial.printf("Device %d summary: comm=%d compADC=%d otp=%d temp=%d "
                          "OVUV=%d power=%d protection=%d system=%d\n",
                          dev + 1, f.communication, f.comparatorADC, f.otp, f.overTempUnderTemp,
                          f.overVoltageUnderVoltage, f.power, f.protection, f.system);

            status = handleFaultSummary(&f, &faultRegs);

            if (status != BMS_OK) {
                Serial.printf("Reading details for device %d failed: %d\n", dev + 1, (int)status);
                continue;
            }

            if (f.overVoltageUnderVoltage) {
                Serial.printf("  Device %d: OV1=%02X OV2=%02X UV1=%02X UV2=%02X\n", dev + 1, faultRegs.ov1[dev + 1],
                              faultRegs.ov2[dev + 1], faultRegs.uv1[dev + 1], faultRegs.uv2[dev + 1]);
            }

            if (f.power) {
                Serial.printf("  Device %d: PWR1=%02X PWR2=%02X PWR3=%02X\n", dev + 1, faultRegs.pwr1[dev + 1],
                              faultRegs.pwr2[dev + 1], faultRegs.pwr3[dev + 1]);
            }

            if (f.protection) {
                Serial.printf("  Device %d: PROT1=%02X PROT2=%02X\n", dev + 1, faultRegs.prot1[dev + 1],
                              faultRegs.prot2[dev + 1]);
            }
        }
    }

    status = readBridgeFaultSummary(&bridgeFaultSummary);
    if (status != BMS_OK) {
        Serial.printf("Reading bridge fault summary failed: %d\n", (int)status);
    } else {
        Serial.printf("Bridge summary: comm=%d reg=%d "
                      "power=%d system=%d\n",
                      bridgeFaultSummary.communication, bridgeFaultSummary.registers, bridgeFaultSummary.power,
                      bridgeFaultSummary.system);

        status = handleBridgeFaultSummary(&bridgeFaultSummary, &bridgeFaultRegs);

        if (status != BMS_OK) {
            Serial.printf("Reading details for bridge failed: %d\n", (int)status);
        }

        else if (bridgeFaultSummary.communication) {
            Serial.printf("Bridge: COMM1=%02X COMM2=%02X\n", bridgeFaultRegs.comm1, bridgeFaultRegs.comm2);
        }
    }
}

void loop() {
    unsigned long now = millis();
    if (now - prevMillis >= 500) {
        prevMillis = now;
        digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
    }
}
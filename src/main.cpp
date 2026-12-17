#include <Arduino.h>
#include "ESP32_CAN.h"
#include "SPI_CAN.h"
#include "fsm.h"
#include "bq_comm.h"

#ifndef LED_BUILTIN
#define LED_BUILTIN 21
#endif
unsigned long prevMillis = 0;

// CAN messages
ESP32_CAN espCan;
SPI_CAN spiCan;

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

    if (!enableTsref()) Serial.printf("TSREF enabling failed.\n");

    if (!setOvThreshold(0x22)) Serial.printf("OV threshold setting failed.\n");   //OV threshold set to 4175 mV
    if (!setUvThreshold(0x1B)) Serial.printf("UV threshold setting failed.\n");   //UV threshold set to 2550 mV
    if (!setOtUtThreshold(0xEF)) Serial.printf("UV threshold setting failed.\n"); //OTUT currently set to default value

    spiCan.init();

    while (!spiCan.begin()) {
        Serial.println("spiCan unable to init.");
    }
}

void loop() {
    unsigned long now = millis();
    if (now - prevMillis >= 500) {
        prevMillis = now;
        digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
    }

    delay(10);
}
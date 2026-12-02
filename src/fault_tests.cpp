#include <Arduino.h>
#include "bq_comm.h"

#define DIAG_PWR_CTRL 0x0337
#define FAULT_RST1 0x0331
#define DIAG_STAT 0x0526
#define FAULT_PWR1 0x0552
#define FAULT_PWR2 0x0553
#define FAULT_PROT2 0x053B
// #define FAULT_MSK1 0x0016
// #define MSK_OV 0x08
// #define MSK_UV 0x10

//
#define OVUV_CTRL 0x032C
#define DIAG_PROT_CTRL 0x033E

#define BIST_NO_RST_BIT 0x02
#define PROT_BIST_NO_RST 0x01
#define PWR_BIST_GO_BIT 0x01
#define OVUV_GO 0x04
#define OVUV_MODE 0x02

#define DRDY_BIST_PWR_BIT 0x01
#define DRDY_BIST_OVUV_BIT 0x02

#define PWRBIST_FAIL_BIT 0x40
#define OVUVBIST_FAIL_BIT 0x0F

struct PowerBistResult {
    uint8_t faultPwr1;
    uint8_t faultPwr2;
    bool pwrBistFail;
};

struct OvUvBistResult {
    uint8_t ov1;
    uint8_t ov2;
    uint8_t uv1;
    uint8_t uv2;
    bool OvCompFail;
    bool UvCompFail;
};

#define BQ_DEVICE_ADDR 1

static bool readOne(uint16_t reg, uint8_t *value) {
    if (value == nullptr) return false;

    BmsStatus_t status = bqRead(SINGLE_READ_VAL, BQ_DEVICE_ADDR, reg, 1, 1, &resp, 20);

    if (status != BMS_OK || !resp.valid[BQ_DEVICE_ADDR]) {
        Serial.printf("Read 0x%04X failed: status=%d, valid[1]=%d\n", reg, (int)status, resp.valid[BQ_DEVICE_ADDR]);
        return false;
    }

    *value = resp.data[BQ_DEVICE_ADDR][0];
    return true;
}

//CHECK IF *resetCommand or without *
static bool resetFaults(uint8_t resetCommand) { //valid for FaultRST1
    bool ok = bqWrite(SINGLE_WRITE_VAL, 1, FAULT_RST1, &resetCommand, 1);

    if (!ok) {
        Serial.println("Writing FAULT_RST failed");
    }
    return ok;
}

static bool startPowerBist() {
    // Clear any old results before starting.
    if (!resetFaults(0x01)) // RST_PWR
        return false;

    // Set BIST_NO_RST first, without starting the test yet.
    uint8_t noReset = BIST_NO_RST_BIT;
    if (!bqWrite(SINGLE_WRITE_VAL, 1, DIAG_PWR_CTRL, &noReset, 1)) {
        Serial.println("Setting BIST_NO_RST failed -- POWER");
        return false;
    }

    // Start the BIST in a separate write.
    uint8_t start = BIST_NO_RST_BIT | PWR_BIST_GO_BIT;
    if (!bqWrite(SINGLE_WRITE_VAL, 1, DIAG_PWR_CTRL, &start, 1)) {
        Serial.println("Starting power BIST failed");
        return false;
    }

    return true;
}

//repetedly checks DIAG_STAT --> If DRDY_BIST_PWR becomes 1 then returns true and means the BIST has completed its cycle
static bool waitForPowerBist(uint32_t timeoutMs) {
    uint32_t startTime = millis();

    while ((millis() - startTime) < timeoutMs) {
        uint8_t diagStatus;

        if (!readOne(DIAG_STAT, &diagStatus)) return false;

        if (diagStatus & DRDY_BIST_PWR_BIT) {
            return true;
        }

        delay(2);
    }

    Serial.println("Timed out waiting for power BIST completion");
    uint8_t diagCtrl = 0xFF;
    uint8_t diagStat = 0xFF;

    bool ctrlOk = readOne(DIAG_PWR_CTRL, &diagCtrl);
    bool statOk = readOne(DIAG_STAT, &diagStat);

    Serial.printf("DIAG_PWR_CTRL read %s: 0x%02X\n", ctrlOk ? "OK" : "FAILED", diagCtrl);
    Serial.printf("DIAG_STAT read %s:     0x%02X\n", statOk ? "OK" : "FAILED", diagStat);

    return false;
}

BmsStatus_t readPowerBistResult(PowerBistResult *result) {
    if (result == nullptr) return BMS_ERR_FAULT;

    if (!readOne(FAULT_PWR1, &result->faultPwr1)) {
        return BMS_ERR_TIMEOUT;
    }

    if (!readOne(FAULT_PWR2, &result->faultPwr2)) {
        return BMS_ERR_TIMEOUT;
    }

    result->pwrBistFail = (result->faultPwr2 & PWRBIST_FAIL_BIT) != 0;

    return BMS_OK;
}

int testPower() {
    PowerBistResult result = {};

    if (!startPowerBist()) {
        Serial.println("Could not start power BIST");
        return 1;
    }

    // Timeout is deliberately longer than the datasheet's 12.1 ms
    // maximum cycle time, while completion is determined by DIAG_STAT.
    if (!waitForPowerBist(100)) {
        return 2;
    }

    BmsStatus_t status = readPowerBistResult(&result);
    if (status != BMS_OK) {
        Serial.printf("Reading power BIST result failed: %d\n", (int)status);
        return 3;
    }

    Serial.printf("FAULT_PWR1 = 0x%02X\n", result.faultPwr1);
    Serial.printf("FAULT_PWR2 = 0x%02X\n", result.faultPwr2);
    Serial.printf("PWRBIST_FAIL = %u\n", result.pwrBistFail ? 1 : 0);

    if (result.pwrBistFail) {
        Serial.println("Power BIST reports a failure.");
    } else if (result.faultPwr1 == 0 && result.faultPwr2 == 0) {
        Serial.println("INCONCLUSIVE: no fault flags latched in BIST_NO_RST mode.");
    } else {
        Serial.println("BIST completed; inspect the latched fault bits against the datasheet.");
    }

    return 0;
}

static bool startOvUvBist() {
    // Clear any old results before starting.
    if (!resetFaults(0x98)) return false;

    // Set PROT_BIST_NO_RST first, without starting the test yet.
    uint8_t noReset = PROT_BIST_NO_RST;
    if (!bqWrite(SINGLE_WRITE_VAL, 1, DIAG_PROT_CTRL, &noReset, 1)) {
        Serial.println("Setting PROT_BIST_NO_RST failed -- OVUV");
        return false;
    }

    // Start the BIST in a separate write.
    uint8_t start = OVUV_GO | OVUV_MODE;
    if (!bqWrite(SINGLE_WRITE_VAL, 1, OVUV_CTRL, &start, 1)) {
        Serial.println("Starting OVUV BIST failed");
        return false;
    }

    return true;
}

//repetedly checks DIAG_STAT --> If DRDY_BIST_OVUV becomes 1 then returns true and means the BIST has completed its cycle
static bool waitForOvUvBist(uint32_t timeoutMs) {
    uint32_t startTime = millis();

    while ((millis() - startTime) < timeoutMs) {
        uint8_t diagStatus;

        if (!readOne(DIAG_STAT, &diagStatus)) return false;

        if (diagStatus & DRDY_BIST_OVUV_BIT) {
            return true;
        }

        delay(2);
    }

    Serial.println("Timed out waiting for OVUV BIST completion");
    uint8_t diagCtrl = 0xFF;
    uint8_t diagStat = 0xFF;

    bool ctrlOk = readOne(DIAG_PROT_CTRL, &diagCtrl);
    bool statOk = readOne(DIAG_STAT, &diagStat);

    Serial.printf("DIAG_PROT_CTRL read %s: 0x%02X\n", ctrlOk ? "OK" : "FAILED", diagCtrl);
    Serial.printf("DIAG_STAT read %s:     0x%02X\n", statOk ? "OK" : "FAILED", diagStat);

    return false;
}

BmsStatus_t readOvUvBistResult(OvUvBistResult *result) {
    if (result == nullptr) return BMS_ERR_FAULT;
    uint8_t fault_prot;

    if (!readOne(REG_FAULT_OV1, &result->ov1)) {
        return BMS_ERR_TIMEOUT;
    }

    if (!readOne(REG_FAULT_OV2, &result->ov2)) {
        return BMS_ERR_TIMEOUT;
    }

    if (!readOne(REG_FAULT_UV1, &result->uv1)) {
        return BMS_ERR_TIMEOUT;
    }

    if (!readOne(REG_FAULT_UV2, &result->uv2)) {
        return BMS_ERR_TIMEOUT;
    }

    if (!readOne(REG_FAULT_PROT2, &fault_prot)) {
        return BMS_ERR_TIMEOUT;
    }

    result->UvCompFail = (fault_prot & 0x01) != 0;
    result->OvCompFail = (fault_prot & 0x02) != 0;

    return BMS_OK;
}

int testOvUv() {
    OvUvBistResult result = {};

    if (!startOvUvBist()) {
        Serial.println("Could not start OVUV BIST");
        return 1;
    }

    // Timeout is deliberately longer than the datasheet's 24 ms
    // maximum cycle time, while completion is determined by DIAG_STAT.
    if (!waitForOvUvBist(100)) {
        return 2;
    }

    BmsStatus_t status = readOvUvBistResult(&result);
    if (status != BMS_OK) {
        Serial.printf("Reading OVUV BIST result failed: %d\n", (int)status);
        return 3;
    }

    Serial.printf("FAULT_OV1 = 0x%02X\n", result.ov1);
    Serial.printf("FAULT_OV2 = 0x%02X\n", result.ov2);
    Serial.printf("FAULT_UV1 = 0x%02X\n", result.uv1);
    Serial.printf("FAULT_UV2 = 0x%02X\n", result.uv2);
    Serial.printf("OVBIST_FAIL = %u\n", result.OvCompFail ? 1 : 0);
    Serial.printf("UVBIST_FAIL = %u\n", result.UvCompFail ? 1 : 0);

    if (result.OvCompFail || result.UvCompFail) {
        if (result.OvCompFail) Serial.println("OV BIST reports a failure.");

        if (result.UvCompFail) Serial.println("UV BIST reports a failure.");
    } else {
        Serial.println("BIST completed; inspect the latched fault bits against the datasheet.");
    }

    return 0;
}
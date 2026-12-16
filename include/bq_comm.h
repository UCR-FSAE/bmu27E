#pragma once

// BQ79600 / BQ79616 UART driver
// Software design ref (SDR): https://www.ti.com/lit/an/slvae86b/slvae86b.pdf
// Datasheet:                 https://www.ti.com/lit/gpn/bq79616-q1

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>
#include "bq_constants.h"

// ---------------------------------------------------------------------------
// Types
// ---------------------------------------------------------------------------
// Replies stored by the device address inside each reply
// (0 = BQ79600, 1..N = BQ79616s).
typedef struct {
    uint8_t data[BQ_MAX_DEVICES][BQ_MAX_RESP_BYTES];
    bool valid[BQ_MAX_DEVICES];
    int num_valid;
    int crc_errors;
} BqResponse;

extern BqResponse resp;

typedef enum {
    BMS_OK = 0,
    BMS_ERR_TIMEOUT, // no response (device asleep, wiring, broken daisy chain)
    BMS_ERR_CRC,     // response came back but CRC bad -> retry
    BMS_ERR_INIT,    // wakeup / auto-address / config failed
    BMS_ERR_FAULT,   // device reports a real fault (OV/UV/OT etc.)
    BMS_ERR_PARAM    // sending read request, requesting too many or too little bytes
} BmsStatus_t;

typedef enum { READ_VOLT, READ_TEMP, READ_FAULT, READ_BRIDGE, READ_COUNT } Meas;

// ---------------------------------------------------------------------------
// CRC
// ---------------------------------------------------------------------------

// CRC-16 (datasheet p56). Running it over a complete, intact frame returns 0.
uint16_t crc_compute(const uint8_t *data, size_t length);

// ---------------------------------------------------------------------------
// Frame builders (return total frame length, 0 on error)
// ---------------------------------------------------------------------------
// data_len: 1-8 payload bytes. dev_addr only used for SINGLE_WRITE_VAL.
uint8_t build_write_frame(uint8_t *buf, uint8_t msgType, uint8_t dev_addr, uint16_t reg_addr, const uint8_t *data,
                          uint8_t data_len);

// bytes_request: real byte count minus 1 (0x00 = 1 byte, 0x7F = 128 bytes).
// dev_addr only used for SINGLE_READ_VAL.
uint8_t build_read_frame(uint8_t *buf, uint8_t msgType, uint8_t dev_addr, uint16_t reg_addr, uint8_t bytes_request);

// ---------------------------------------------------------------------------
// Low-level UART
// ---------------------------------------------------------------------------
void sendFrame(uint8_t *frame, uint8_t len);

// ---------------------------------------------------------------------------
// High-level read / write
// ---------------------------------------------------------------------------
// Collect up to expected_frames replies of nbytes data bytes each.
// Returns the number of valid (CRC-checked) replies.
BmsStatus_t bqReadResponse(uint8_t nbytes, int expected_frames, BqResponse *out, uint32_t timeout_ms);

// Write 1-8 bytes. msgType = SINGLE_/STACK_/BROAD_WRITE_VAL.
bool bqWrite(uint8_t msgType, uint8_t dev_addr, uint16_t reg_addr, const uint8_t *data, uint8_t data_len);
bool bqWrite1(uint8_t msgType, uint8_t dev_addr, uint16_t reg_addr, uint8_t value);

BmsStatus_t bqReadOnce(uint8_t msgType, uint8_t dev_addr, uint16_t reg_addr, uint8_t nbytes, int expected_frames,
                       BqResponse *out, uint32_t timeout_ms);
// Read nbytes (real count, 1-128) and collect replies.
// msgType = SINGLE_/STACK_/BROAD_READ_VAL.
BmsStatus_t bqRead(uint8_t msgType, uint8_t dev_addr, uint16_t reg_addr, uint8_t nbytes, int expected_frames,
                   BqResponse *out, uint32_t timeout_ms);

// ---------------------------------------------------------------------------
// BQ init functions
// ---------------------------------------------------------------------------
void bq_wake();
void bqUartInit(); // Call once in setup(). Enlarges the RX buffer for stack reads.
void wakePing();   // wake ping
void bqFlushRx();  // Discard any stale bytes before a new read.
bool bq_auto_address();

// ---------------------------------------------------------------------------
// Application-level
// ---------------------------------------------------------------------------
void readVoltages();
void readTemps();
void readFaultFlags();
void rebalanceVoltages();
bool enableTsref();
BmsStatus_t readTsrefStatus(bool enabled[]);

// ---------------------------------------------------------------------------
// Message checking
// ---------------------------------------------------------------------------
void markOk(Meas m);
void resetAll();
bool commLost();

// ---------------------------------------------------------------------------
// Thresholds setting
// ---------------------------------------------------------------------------
bool setUvThreshold(uint8_t value);
bool setOvThreshold(uint8_t value);
bool setOtUtThreshold(uint8_t overTemp, uint8_t underTemp);

// ---------------------------------------------------------------------------
// Faults
// ---------------------------------------------------------------------------
#define REG_FAULT_SUMMARY 0x052D

#define REG_FAULT_COMM1 0x0530
#define REG_FAULT_COMM2 0x0531
#define REG_FAULT_COMM3 0x0532
#define REG_FAULT_OTP 0x0535
#define REG_FAULT_SYS 0x0536
#define REG_FAULT_PROT1 0x053A
#define REG_FAULT_PROT2 0x053B

#define REG_FAULT_OV1 0x053C
#define REG_FAULT_OV2 0x053D
#define REG_FAULT_UV1 0x053E
#define REG_FAULT_UV2 0x053F
#define REG_FAULT_OT 0x0540
#define REG_FAULT_UT 0x0541

#define REG_FAULT_COMP_GPIO 0x0543
#define REG_FAULT_COMP_VCCB1 0x0545
#define REG_FAULT_COMP_VCCB2 0x0546
#define REG_FAULT_COMP_VCOW1 0x0548
#define REG_FAULT_COMP_VCOW2 0x0549
#define REG_FAULT_COMP_VBOW1 0x054B
#define REG_FAULT_COMP_VBOW2 0x054C
#define REG_FAULT_COMP_CBFET1 0x054E
#define REG_FAULT_COMP_CBFET2 0x054F
#define REG_FAULT_COMP_MISC 0x0550

#define REG_FAULT_PWR1 0x0552
#define REG_FAULT_PWR2 0x0553
#define REG_FAULT_PWR3 0x0554

#define OV_THRESH 0x0009
#define UV_THRESH 0x000A
#define OTUT_THRESH 0x000B
#define OVUV_CTRL 0x032C
#define OTUT_CTRL 0x032D
#define CONTROL2 0x030A

typedef enum {
    FAULT_PWR,
    FAULT_SYS,
    FAULT_OVUV,
    FAULT_OTUT,
    FAULT_COMM,
    FAULT_OTP,
    FAULT_COMP_ADC,
    FAULT_PROT,
} FaultGroup;

typedef struct //# of registers for each fault --> see FaultRegisters
{
    bool protection;              //2
    bool comparatorADC;           //10
    bool otp;                     //1
    bool communication;           //3
    bool overTempUnderTemp;       //2
    bool overVoltageUnderVoltage; //4
    bool system;                  //1
    bool power;                   //3
} FaultSummary;

typedef struct {
    bool communication;
    bool registers;
    bool system;
    bool power;
} BridgeFaultSummary;

typedef struct {
    uint8_t summary[13]; //fault summary
    uint8_t comm1[13];
    uint8_t comm2[13];
    uint8_t comm3[13];
    uint8_t otp[13];
    uint8_t sys[13];
    uint8_t prot1[13];
    uint8_t prot2[13];
    uint8_t ov1[13];
    uint8_t ov2[13];
    uint8_t uv1[13];
    uint8_t uv2[13];
    uint8_t ot[13];
    uint8_t ut[13];
    uint8_t comp_gpio[13];
    uint8_t comp_vccb1[13];
    uint8_t comp_vccb2[13];
    uint8_t comp_vcow1[13];
    uint8_t comp_vcow2[13];
    uint8_t comp_cbow1[13];
    uint8_t comp_cbow2[13];
    uint8_t comp_cbfet1[13];
    uint8_t comp_cbfet2[13];
    uint8_t comp_misc[13];
    uint8_t pwr1[13];
    uint8_t pwr2[13];
    uint8_t pwr3[13];
} FaultRegisters;

typedef struct {
    uint8_t reg;
    uint8_t sys;
    uint8_t pwr;
    uint8_t comm1;
    uint8_t comm2;
} BridgeFaultRegisters;

struct FaultBit {
    uint8_t mask;
    const char *name;
};

constexpr FaultBit faultOtpBits[] = {
    {0x01, "GBLOVERR"}, {0x02, "FACTLDERR"}, {0x04, "CUSTLDERR"}, {0x08, "FACT_CRC"},
    {0x10, "CUST_CRC"}, {0x20, "SEC_DET"},   {0x40, "DED_DET"},
};

constexpr FaultBit faultSysBits[] = {
    {0x01, "TWARN"}, {0x02, "TSHUT"}, {0x04, "CTS"}, {0x08, "CTL"}, {0x10, "DRST"}, {0x20, "GPIO"}, {0x80, "LFO"},
};

constexpr FaultBit faultComm1Bits[] = {
    {0x01, "STOP_DET"}, {0x02, "COMMCLR_DET"}, {0x04, "UART_RC"}, {0x08, "UART_RR"}, {0x10, "UART_TR"},
};

constexpr FaultBit faultComm2Bits[] = {
    {0x01, "COMH_BIT"}, {0x02, "COMH_RC"}, {0x04, "COMH_RR"}, {0x08, "COMH_TR"},
    {0x10, "COML_BIT"}, {0x20, "COML_RC"}, {0x40, "COML_RR"}, {0x80, "COML_TR"},
};

constexpr FaultBit faultComm3Bits[] = {
    {0x01, "HB_FAST"},
    {0x02, "HB_FAIL"},
    {0x04, "FTONE_DET"},
    {0x08, "FCOMM_DET"},
};

constexpr FaultBit faultProt1Bits[] = {
    {0x01, "VPARITY_FAIL"}, // bit 0: OV/UV configuration parity fault
    {0x02, "TPARITY_FAIL"}, // bit 1: OT/UT configuration parity fault
};

constexpr FaultBit faultProt2Bits[] = {
    {0x01, "UVCOMP_FAIL"}, // bit 0
    {0x02, "OVCOMP_FAIL"}, // bit 1
    {0x04, "OTCOMP_FAIL"}, // bit 2
    {0x08, "UTCOMP_FAIL"}, // bit 3
    {0x10, "VPATH_FAIL"},  // bit 4
    {0x20, "TPATH_FAIL"},  // bit 5
    {0x40, "BIST_ABORT"},  // bit 6
};

constexpr FaultBit faultPwr1Bits[] = {
    {0x01, "AVDD_OV"}, {0x02, "AVDD_OSC"},   {0x04, "DVDD_OV"},   {0x08, "CVDD_OV"},
    {0x10, "CVDD_UV"}, {0x20, "REFHM_OPEN"}, {0x40, "DVSS_OPEN"}, {0x80, "CVSS_OPEN"},
};

constexpr FaultBit faultPwr2Bits[] = {
    {0x01, "TSREF_OV"}, {0x02, "TSREF_UV"}, {0x04, "TSREF_OSC"},
    {0x08, "NEG5V_UV"}, {0x10, "REFH_OSC"}, {0x40, "PWRBIST_FAIL"},
};

constexpr FaultBit faultPwr3Bits[] = {
    {0x01, "AVDDUV_DRST"},
};

constexpr FaultBit faultOv1Bits[] = {
    {0x01, "OV9_DET"},  {0x02, "OV10_DET"}, {0x04, "OV11_DET"}, {0x08, "OV12_DET"},
    {0x10, "OV13_DET"}, {0x20, "OV14_DET"}, {0x40, "OV15_DET"}, {0x80, "OV16_DET"},
};

constexpr FaultBit faultOv2Bits[] = {
    {0x01, "OV1_DET"}, {0x02, "OV2_DET"}, {0x04, "OV3_DET"}, {0x08, "OV4_DET"},
    {0x10, "OV5_DET"}, {0x20, "OV6_DET"}, {0x40, "OV7_DET"}, {0x80, "OV8_DET"},
};

constexpr FaultBit faultUv1Bits[] = {
    {0x01, "UV9_DET"},  {0x02, "UV10_DET"}, {0x04, "UV11_DET"}, {0x08, "UV12_DET"},
    {0x10, "UV13_DET"}, {0x20, "UV14_DET"}, {0x40, "UV15_DET"}, {0x80, "UV16_DET"},
};

constexpr FaultBit faultUv2Bits[] = {
    {0x01, "UV1_DET"}, {0x02, "UV2_DET"}, {0x04, "UV3_DET"}, {0x08, "UV4_DET"},
    {0x10, "UV5_DET"}, {0x20, "UV6_DET"}, {0x40, "UV7_DET"}, {0x80, "UV8_DET"},
};

constexpr FaultBit faultOtBits[] = {
    {0x01, "OT1_DET"}, {0x02, "OT2_DET"}, {0x04, "OT3_DET"}, {0x08, "OT4_DET"},
    {0x10, "OT5_DET"}, {0x20, "OT6_DET"}, {0x40, "OT7_DET"}, {0x80, "OT8_DET"},
};

constexpr FaultBit faultUtBits[] = {
    {0x01, "UT1_DET"}, {0x02, "UT2_DET"}, {0x04, "UT3_DET"}, {0x08, "UT4_DET"},
    {0x10, "UT5_DET"}, {0x20, "UT6_DET"}, {0x40, "UT7_DET"}, {0x80, "UT8_DET"},
};

constexpr FaultBit faultCompGpioBits[] = {
    {0x01, "GPIO1_FAIL"}, {0x02, "GPIO2_FAIL"}, {0x04, "GPIO3_FAIL"}, {0x08, "GPIO4_FAIL"},
    {0x10, "GPIO5_FAIL"}, {0x20, "GPIO6_FAIL"}, {0x40, "GPIO7_FAIL"}, {0x80, "GPIO8_FAIL"},
};

constexpr FaultBit faultCompVccb1Bits[] = {
    {0x01, "CELL9_FAIL"},  {0x02, "CELL10_FAIL"}, {0x04, "CELL11_FAIL"}, {0x08, "CELL12_FAIL"},
    {0x10, "CELL13_FAIL"}, {0x20, "CELL14_FAIL"}, {0x40, "CELL15_FAIL"}, {0x80, "CELL16_FAIL"},
};

constexpr FaultBit faultCompVccb2Bits[] = {
    {0x01, "CELL1_FAIL"}, {0x02, "CELL2_FAIL"}, {0x04, "CELL3_FAIL"}, {0x08, "CELL4_FAIL"},
    {0x10, "CELL5_FAIL"}, {0x20, "CELL6_FAIL"}, {0x40, "CELL7_FAIL"}, {0x80, "CELL8_FAIL"},
};

constexpr FaultBit faultCompVcow1Bits[] = {
    {0x01, "VCOW9_FAIL"},  {0x02, "VCOW10_FAIL"}, {0x04, "VCOW11_FAIL"}, {0x08, "VCOW12_FAIL"},
    {0x10, "VCOW13_FAIL"}, {0x20, "VCOW14_FAIL"}, {0x40, "VCOW15_FAIL"}, {0x80, "VCOW16_FAIL"},
};

constexpr FaultBit faultCompVcow2Bits[] = {
    {0x01, "VCOW1_FAIL"}, {0x02, "VCOW2_FAIL"}, {0x04, "VCOW3_FAIL"}, {0x08, "VCOW4_FAIL"},
    {0x10, "VCOW5_FAIL"}, {0x20, "VCOW6_FAIL"}, {0x40, "VCOW7_FAIL"}, {0x80, "VCOW8_FAIL"},
};

constexpr FaultBit faultCompCbow1Bits[] = {
    {0x01, "CBOW9_FAIL"},  {0x02, "CBOW10_FAIL"}, {0x04, "CBOW11_FAIL"}, {0x08, "CBOW12_FAIL"},
    {0x10, "CBOW13_FAIL"}, {0x20, "CBOW14_FAIL"}, {0x40, "CBOW15_FAIL"}, {0x80, "CBOW16_FAIL"},
};

constexpr FaultBit faultCompCbow2Bits[] = {
    {0x01, "CBOW1_FAIL"}, {0x02, "CBOW2_FAIL"}, {0x04, "CBOW3_FAIL"}, {0x08, "CBOW4_FAIL"},
    {0x10, "CBOW5_FAIL"}, {0x20, "CBOW6_FAIL"}, {0x40, "CBOW7_FAIL"}, {0x80, "CBOW8_FAIL"},
};

constexpr FaultBit faultCompCbfet1Bits[] = {
    {0x01, "CBFET9_FAIL"},  {0x02, "CBFET10_FAIL"}, {0x04, "CBFET11_FAIL"}, {0x08, "CBFET12_FAIL"},
    {0x10, "CBFET13_FAIL"}, {0x20, "CBFET14_FAIL"}, {0x40, "CBFET15_FAIL"}, {0x80, "CBFET16_FAIL"},
};

constexpr FaultBit faultCompCbfet2Bits[] = {
    {0x01, "CBFET1_FAIL"}, {0x02, "CBFET2_FAIL"}, {0x04, "CBFET3_FAIL"}, {0x08, "CBFET4_FAIL"},
    {0x10, "CBFET5_FAIL"}, {0x20, "CBFET6_FAIL"}, {0x40, "CBFET7_FAIL"}, {0x80, "CBFET8_FAIL"},
};

constexpr FaultBit faultCompMiscBits[] = {
    {0x02, "COMP_ADC_ABORT"},
    {0x01, "LPF_FAIL"},
};

constexpr FaultBit bridgeFaultRegBits[] = {
    {0x01, "FACT_CRC"},
    {0x02, "FACTLDERR"},
    {0x04, "CONF_MON_ERR"},
};

constexpr FaultBit bridgeFaultSysBits[] = {
    {0x01, "INH"},  {0x02, "TSHUT"},        {0x04, "CTS"}, {0x08, "CTL"},
    {0x10, "DRST"}, {0x20, "SHUTDOWN_REC"}, {0x40, "LFO"}, {0x80, "VALIDATE_DET"},
};

constexpr FaultBit bridgeFaultPwrBits[] = {
    {0x01, "AVAO_SW_FAIL"}, // bit 0
    {0x02, "AVDDREF_OV"},   // bit 1
    {0x04, "DVDD_OV"},      // bit 2
    {0x08, "CVDD_OV"},      // bit 3
    {0x10, "CVDD_UV_DRST"}, // bit 4
};

constexpr FaultBit bridgeFaultComm1Bits[] = {
    {0x01, "STOP_DET"},    // bit 0
    {0x02, "COMMCLR_DET"}, // bit 1
    {0x04, "UART_FRAME"},  // bit 2
    {0x08, "HB_FAST"},     // bit 3
    {0x10, "HB_FAIL"},     // bit 4
    {0x20, "FTONE_DET"},   // bit 5
    {0x40, "FCOMM_DET"},   // bit 6
};

constexpr FaultBit bridgeFaultComm2Bits[] = {
    {0x01, "COMH_PHY"},   // bit 0
    {0x02, "COMH_FRAME"}, // bit 1
    {0x04, "COML_PHY"},   // bit 2
    {0x08, "COML_FRAME"}, // bit 3
    {0x10, "SPI_PHY"},    // bit 4
    {0x20, "SPI_FRAME"},  // bit 5
};

extern FaultSummary summary[NUM_STACK_DEVICES];
extern BridgeFaultSummary bridgeSummary;
extern FaultRegisters registers;
extern BridgeFaultRegisters bridgeRegisters;

FaultSummary decodeFaultSummary(uint8_t summary); //decodes the 8 bits summary into a boolean struct
BridgeFaultSummary decodeBridgeFaultSummary(uint8_t summary);
BmsStatus_t readFaultSummary(FaultSummary out[]);            //reads summaries from all 12 BQ
BmsStatus_t readBridgeFaultSummary(BridgeFaultSummary *out); //reads bridge's summary
bool checkAnyFault(FaultSummary faults[],
                   BridgeFaultSummary *bridgeFaults); //checks if there's any fault in the summaries
BmsStatus_t
handleFaultSummary(FaultSummary *faultSummary,
                   FaultRegisters *faultRegisters); //in case a fault is true reads through the corresponding registers
BmsStatus_t handleBridgeFaultSummary(BridgeFaultSummary *bridgeFaultSummary,
                                     BridgeFaultRegisters *bridgeFaultRegisters);
bool hasAnyFault(const FaultSummary &f);
bool hasAnyFaultBridge(const BridgeFaultSummary &f);
void printDetailedFaults(const char *registerName, uint8_t value, const FaultBit *faults, size_t faultCount);
BmsStatus_t printFaults(const FaultSummary summaries[], const BridgeFaultSummary *bridgeSummary,
                        const BridgeFaultRegisters *bridgeFaultRegisters, const FaultRegisters *faultRegisters);

#include <Arduino.h>
#include <stdint.h>
#include <math.h>

#include "bq_comm.h"

/* ---=== TODO
DONE: remove one of the readTemps() func.s
	- removed the empty version in bqcomm.cpp
DONE: rename "measOK()" reference to "markOK()"
DONE: change timeout from 100ms to 5ms
TODO: initialize temps to NaN and temp_missing to True. don't trust readings until after first read.

DONE: if TSREF is outside of 4.9-5.1V, treat as missing.

DONE: 8 thermistors per chip, read from all of them.
		- cell_temps should be 2d, "cell_temps[12][8]"
		- stack read everything once. 
		- 18 bytes starting from 0x058C
			- 0:1 = TSREF
			- 2:17 = GPIO1 to GPIO8
		- assume anything outside 0.2V-4.8V is bad (missing)
*/


/* ---=== STEINHART NUMBERS
STEIN_<A-C> = based on thermistor material/manufacturing process. likely different for the current thermistor?
R_CONST = known fixed pullup resistor between TSREF and GPIO. old therm said 10k ohms, might be different now?
*/
#define STEIN_A 1.1395e-3f
#define STEIN_B 2.3230e-4f
#define STEIN_C 9.5816e-8f
#define R_CONST 10000.0f 	// BASED ON SOMETHING THAT PHYSICALLY EXISTS. CHANGE LATER? 


// ---=== RULES-RELATED VALUES
// TODO: figure out how we deal w/ bad reads
// TODO: find the max value for the cell's datasheet
#define TEMP_MAX_C 60.0f	// rules say temps have to be below 60*C of the cell's max on the datasheet
// temp_overheat = false;			// tracks if any overheats exist. these were initialized in bq_comm
// temp_missing = false;			// tracks if bad/missing reads exist


/* ---=== COMPUTE TEMP
helper function for readTemps()
	- converts register value to valid measurement of microvolts
	- uses two voltages to calculate resistance
	- uses resistance to calculate temperature in kelvin using steinhart formula
	- shift temp to return as celcius
*/
static float computeTemp(uint16_t gpio_raw, uint16_t tsref_raw){
	// GPIO and TSREF converted to microvolts
	// 2's compliment multiplied by scaling value from bq79616 datasheet
    float gpio_uV  = (float)(int16_t)gpio_raw * 152.59f;	// 152.59 is for GPIO*_HI/LO
    float tsref_uV = (float)(int16_t)tsref_raw * 169.54f; 	// 169.54 is for TSREF_HI/LO

	if (gpio_uV <= 0.0f || gpio_uV >= tsref_uV) return NAN;	// old thermistor code considered gpio_V <= 0 || >= tsref_V as errors.
	if (gpio_uV < 200000.0f || gpio_uV > 4800000.0f) return NAN; // assume missing/bad if GPIO outside 0.2-4.8V range
	if(tsref_uV < 4900000.0f || tsref_uV > 5100000.0f) return NAN;// assume missing/bad if TSREF outside 5V range

	float res = R_CONST * gpio_uV / (tsref_uV - gpio_uV); 	// calculate resistance

	// use steinhart to calculate temperature
	float ln_res = logf(res);
	float invTemp = STEIN_A + STEIN_B * ln_res + STEIN_C * ln_res * ln_res * ln_res; 	// 1/T = A + B·ln(R) + C·(ln(R))³
	float temp = 1.0f / invTemp - 273.15f; 												// - 273 to get temps in C. Steinhart gives Kelvin.

	return temp;
}


/* ---=== READ TEMP : STACK READ
get readings from BqResponse.
	- read stack for 12 boards, holding 1 TSREF value and 8 GPIO values
	
then calculate temps and update 
if a cell fails to read, mark as missing, that temp is stored as NaN
*/
void readTemps(){
	//data from bq
	BqResponse response;

	// --- raw values from bq boards
	// 13 boards total, 12 cells + master board
	// 8 thermistor chips per board.
	// 1 TSREF value, 8 GPIO values.
	uint16_t gpio_raw[BQ_MAX_DEVICES][8];
	uint16_t tsref_raw[BQ_MAX_DEVICES]; 
	bool valid_read[BQ_MAX_DEVICES];

	// --- clear cell_temps of old values
	// assume all temps missing by default, missing readings tracked with a NAN value
	for(int i = 0; i < NUM_STACK_DEVICES; i++){
		for(int j = 0; j < 8; j++)
		cell_temps[i][j] = NAN;
	}

	// --- clear bad read trackers
	temp_overheat = false;
	temp_missing = false;

	// --- stack read
 	// read from gpio and tsref registers & markOk. Ignore 1st decvice (master)
	// read + store 18 bytes starting from 0x058C: [0:1] = TSREF. [2:17] = GPIO1-GPIO8
	if(bqRead(STACK_READ_VAL, 0, 0x058C, 18, NUM_STACK_DEVICES, &response, 5) != BMS_OK){temp_missing = true; /*return;*/}
	for(int i = 1; i <= NUM_STACK_DEVICES; i++){
		valid_read[i] = response.valid[i];

		if(valid_read[i]){
			tsref_raw[i] = (uint16_t)((response.data[i][0] << 8) | response.data[i][1]);			

			int k = 0;
			for(int j = 2; j < 18; j+= 2){
				gpio_raw[i][k] = (uint16_t)((response.data[i][j] << 8) | response.data[i][j+1]);
				k++;
			}
		}
	}
	
	// --- compute each temp individually and update cell_temps 
	for(int i = 1; i <= NUM_STACK_DEVICES; i++){
			for(int j = 0; j < 8; j++){
				if(valid_read[i]){
					cell_temps[i-1][j] = computeTemp(gpio_raw[i][j], tsref_raw[i]);
				}

				// check for bad reads/values
				if(isnan(cell_temps[i-1][j])){temp_missing = true;}
				else if(cell_temps[i-1][j] > TEMP_MAX_C){temp_overheat = true;}
			}
	}

	// --- mark ok if nothing goes wrong
	if(!temp_missing){markOk(READ_TEMP);}
}

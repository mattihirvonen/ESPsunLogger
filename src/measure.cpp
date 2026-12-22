#include <Arduino.h>                 // TickType_t
//#include <stdint.h>
//#include <string.h>
//#include <freertos/FreeRTOS.h>     // TickType_t

#include <esp_adc/adc_oneshot.h>
#include <esp_adc/adc_continuous.h>

#include "pinMap.h"
#include "measure.h"
#include "INA219.h"

#define TASK_PERIOD   50     // in tick(s) [ms]

#if defined(ESP32S3)  ||  defined(CONFIG_IDF_TARGET_ESP32S3)
#define LOGSIZE     28000    // Data rows (3 colums contains 8 bytes)
#else
#define LOGSIZE      8000    // Data rows (3 colums contains 8 bytes)
#endif

static  TickType_t  xTaskPeriod = pdMS_TO_TICKS( TASK_PERIOD );

// Public object(s) for telnet and other source code modules
INA219  INA( INA219_ADDRESS );

//-----------------------------------------------------------------------------------------

// Calibration info:
// - Panel 1:  ESP32 Devkit1, ADC_DIFF=2200, Rshunt=82  (2026-07-28)
//
// 2022-07-29 sun from clear sky 942 W/m2 (99%), Rshunt 82 ohm (2.4 h kohdalla lokissa)
// - time=12:45, Udiff=1785, Upanel=2170 mV, ADC_REF=2200, intensity=81
// - fix ADC_REF: 2200 * 81 / 99 = 1800
//
// - time=13:20, Udiff=1795, Upanel=2175 mV, ADC_REF=2200, intensity=81
// - fix ADC_REF: 2200 * 81 / 99 = 1800

#if defined(ESP32S3)  ||  defined(CONFIG_IDF_TARGET_ESP32S3)
#define ADC_PANEL     AIN0
#define ADC_DIODE     AIN1
#else
#define ADC_PANEL     AIN6    // GPIO pin: Analog ADC1_CH6 - ESP32 DEVKIT V1
#define ADC_DIODE     AIN7    // GPIO pin: Analog ADC1_CH7 - ESP32 DEVKIT V1
#endif

#define ADC_CHANNELS     2    // 2: shunt and diode // 1: only shunt (fix voltage diode)
#define SPmax          950    // Sun's peak power [W/m2] at latitude 60 deg. north (summer time)
#define ADC_REF       1800    // Calibration value: "adcValue.diff" at "SPmax"

//-----------------------------------------------------------------------------------------

float         Iref   = 0.0270;      // Solar panel's measured "short circuit" current [A] at SPmax
float         Rshunt = 82.0;        // Current shunt resistance [ohm]: Select value <= (2.5V / Iref)
//
int           ADCref = ADC_REF;     // Calibration value: Measured "adcValue.diff" [mV] at SPmax (2100)
int           Ntaps  = 20;          // Filter coefficient
//
adcValue_t    adcValue;             // Work space variable (filtered ADC data)
//
logger_t      logger;
loggerData_t  loggerData[LOGSIZE];
battery_t     battery;

//-----------------------------------------------------------------------------------------

static void measure_solar( void );
static void measure_logger( void );


// Dummy IIR style filtering
static int floatingAverage( int32_t *sum, int x, int N )
{
    int avg = *sum / N;

    *sum -= avg;
    *sum += x;

    return *sum / N;
}


/*
// Template function to linearize ADC measurement result
int adcLinearize( int mV )
{
    // Raw: ADC linear range 200 mV ... 2500 mV:
    // - 2586/2.2V - 115/0.2V -> 1235/V
    // - 2961/2.5V - 115/0.2V -> 1238/V
    // - 2961/2.5V - 240/0.3V -> 1237/V

    // Schottky diode voltage drop (abt 300 mV at 1 mA)
    return (mV > 250) ? mV : 0;
}
*/


void taskMeasure( void UNUSED *pvParameters )
{
    static  TickType_t  xLastWakeTime;

    pinMode( ADC_DIODE, INPUT );
    pinMode( ADC_PANEL, INPUT );

    #if 0
    // https://randomnerdtutorials.com/esp32-adc-analog-read-arduino-ide/#more-85752
    // https://randomnerdtutorials.com/esp-idf-esp32-gpio-analog-adc/
    adc_attenuation_t  attenuation = ADC_11db;    // MH: ADC_ATTEN_DB_11 - DB_0=0  DB_2_5=1  DB_6=2  DB_11=3
    adc_bitwidth_t     resolution  = 12;          // MH: 12, 11, 10 or 9

    Serial.printf ("Configure ADC_WIDTH_BIT_12 and DB_11");
    analogReadResolution(resolution);
    analogSetAttenuation(ADC_PANEL, attenuation);
    analogSetAttenuation(ADC_DIODE, attenuation);
    #endif

    // https://docs.espressif.com/projects/arduino-esp32/en/latest/api/i2c.html)
    if ( Wire.begin() )  { Serial.println("I2C initialization ok");    }
    else                 { Serial.println("I2C initialization fail");  }

    Wire.setClock( 400000 );  // 10k, 100k (default), 400k, 1M, 3.4M

    // Wire transfer 27 bits per register access
    if ( INA.begin()  )  { Serial.println("I2C connect to INA ok");                        }
    else                 { Serial.println("Could not I2C connect to INA. Fix and Reboot"); }
    
    // Set INA219 chip mode continuous 16 samples averaging (+-320 mV)
    INA.reset();

    // Initialize logger
    logger.run     = 0;
    logger.count   = 0;
    logger.samples = 0;
    logger.data    = loggerData;

    // Initializetion: Get current uptime
    xLastWakeTime = xTaskGetTickCount();

    while ( 1 ) // Loop for ever
    {
        // Wait for the next cycle.
        BaseType_t UNUSED  xWasDelayed = xTaskDelayUntil( &xLastWakeTime, xTaskPeriod );

        measure_solar();
        measure_logger();
    }
}

//-----------------------------------------------------------------------------------------

// Calculate continuous floating average of small solar cell measured intensity.
// Work only using "NodeMCU" module (not ESP32S3 module, something fails),
static void measure_solar( void )
{
    #define DIODE_mV  265   // BAT85 typical: 250 mV / 0.3 mA - 300 mV / 1 mA

    static int32_t     sum_panel = 0, sum_diode = 0, sum_diff = 0;
           int          mV_panel,      mV_diode;
        // int          mV_diff;

    // ADC result offset and gain fixes required with raw uncalibrated ADC data
    #if defined(ESP32S3)  ||  defined(CONFIG_IDF_TARGET_ESP32S3)
    mV_panel = 0;                                         // ESP32S3 fail/crash with
    mV_diode = 0;                                         // analogRead() and
//  mV_panel = analogRead( ADC_PANEL );                   // analogReadMilliVolts()
//  mV_diode = analogRead( ADC_DIODE );                   // functions
    #else // ESP32S3
    mV_panel       = analogReadMilliVolts( ADC_PANEL );   // Factory calibrated !!!
    #if  ADC_CHANNELS > 1
    mV_diode       = analogReadMilliVolts( ADC_DIODE );   // Factory calibrated !!!
    #else  // ADC_CHANNELS > 1
    mV_diode       = DIODE_mV;                            // Single channel ADC measurement
    #endif // ADC_CHANNELS > 1
    adcValue.debug = analogReadMilliVolts( ADC_PANEL );   // Debug testing...
    #endif // ESP32S3

    // Filter measurement results
    adcValue.panel = floatingAverage( &sum_panel, mV_panel, Ntaps );
    adcValue.diode = floatingAverage( &sum_diode, mV_diode, Ntaps );
    adcValue.diff  = floatingAverage( &sum_diff,  adcValue.panel - adcValue.diode, Ntaps );
}

//-----------------------------------------------------------------------------------------
// Logger functions to measure voltage and current using INA219 or INA226

int measure_INA( int32_t *mV, int32_t *mA )
{
    # if 1
    if ( ! INA.isConnected() ) {
        *mV  = 0;
        *mA  = 0;
        return 0;
    }
    #endif
    int offset = -10;      // [uV]
    int Rshunt = 100;      // [mOhm]
    //
    int uV = INA.shunt_uV() - offset;

    *mA = uV / Rshunt;
    *mV = INA.bus_mV();
    return 1;
}


void measure_battery( int32_t mV, int32_t mA )
{
    float      ms = pdTICKS_TO_MS( xTaskPeriod );
    float current = mA;
    float voltage = mV;

    battery.current = current / 1000.0;
    battery.voltage = voltage / 1000.0;
    battery.cumulative += (ms / 1000.0) * battery.current; // [As]
}


// Set logging sample rate to "ms"
uint32_t measure_period( uint32_t ms )
{
    if ( ms ) {
        xTaskPeriod = pdMS_TO_TICKS( ms );
        INA.config( ms );
    }
    else {
        ms = pdTICKS_TO_MS( xTaskPeriod );        
    }
    Serial.print("\r\nMeasure period ");
    Serial.println(ms);
    return ms;
}


// Start logging for "seconds"
void measure_start( uint32_t seconds )
{
    uint32_t samples = seconds * 1000 / xTaskPeriod;

    if ( ! INA.isConnected() ) {
         Serial.println("\r\nError: INA is not connected!");
         return;
    }
    if ( samples > LOGSIZE ) {
         samples = LOGSIZE;
    }
    memset( logger.data, 0, LOGSIZE * sizeof(loggerData_t) );
    logger.samples = samples;
    logger.count = 0;
    logger.start = 0;
    logger.run = 1;
    Serial.println("\r\nMeasure start");
    return;
}


// Logger's "work horse" to collect data into "loggerData[]"
static void measure_logger( void )
{
            int64_t  us_now  = esp_timer_get_time(); // [us]
//  static  int64_t  us_prev;
//          int32_t  us_diff = us_now - us_prev;
//                   us_prev = us_now;
            int32_t  mV, mA;

    if ( ! measure_INA(&mV, &mA) ) {
        return;
    }
    measure_battery( mV, mA );

    if ( ! logger.run ) {
         return;
    }
    if ( ! logger.start ) {
        logger.start = us_now;
    }
    if ( logger.count >= logger.samples ) {
         logger.run = 0;
         Serial.println("\r\nMeasure stop");
         return;
    }

    logger.data[ logger.count ].us = us_now - logger.start;
    logger.data[ logger.count ].mV = mV;
    logger.data[ logger.count ].mA = mA;
    logger.count++;    
}

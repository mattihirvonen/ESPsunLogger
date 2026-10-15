
#include  <stdlib.h>    // strtol()
#include  "Arduino.h"
#include  <Wire.h>
#include  "INA219.h"

#define   RESET_BIT  (1<<15)

#define   CONFIG_BRNG            0x1   // 32V
#define   CONFIG_PG_GAIN_40mV    0x0   // 40  mV - gain /1
#define   CONFIG_PG_GAIN_80mV    0x1   // 80  mV - gain /2
#define   CONFIG_PG_GAIN_160mV   0x2   // 160 mV - gain /4
#define   CONFIG_PG_GAIN_320mV   0x3   // 320 mV - gain /8   (default)
#define   CONFIG_ADC_SAMPLES_1x  0x2   // 1  samples 276  us (adc averaging, 11bit)
#define   CONFIG_ADC_SAMPLES_1   0x8   // 1  samples 532  us (adc averaging, 12bit, default)
#define   CONFIG_ADC_SAMPLES_2   0x9   // 2  samples 1.06 ms (adc averaging, 12bit)
#define   CONFIG_ADC_SAMPLES_4   0xa   // 4  samples 2.13 ms (adc averaging, 12bit)
#define   CONFIG_ADC_SAMPLES_8   0xb   // 8  samples 4.26 ms (adc averaging, 12bit)
#define   CONFIG_ADC_SAMPLES_16  0xc   // 16 samples 8.51 ms (adc averaging, 12bit)
#define   CONFIG_MODE_SHUNT      0x5   // Only shunt,     continunuous
#define   CONFIG_MODE_BUS        0x6   // Only bus,       continunuous
#define   CONFIG_MODE_BOTH       0x7   // Shunt and bus,  continunuous (default)

#define   CONFIG_PG_GAIN         CONFIG_PG_GAIN_320mV
#define   CONFIG_BADC_SAMPLES    CONFIG_ADC_SAMPLES_1
#define   CONFIG_SADC_SAMPLES    CONFIG_ADC_SAMPLES_1
#define   CONFIG_MODE            CONFIG_MODE_BOTH

// Reset default value is 0x399f
#define  CONFIG_VALUE(gain, badc, sadc)   ((CONFIG_BRNG<<13) | (gain<<11) | (badc<<7) | (sadc<<3) | CONFIG_MODE)

////////////////////////////////////////////////////////
//
//  Constructor
//
/*!
 *  @brief  Instantiates a new INA219 class
 *  @param addr the I2C address the device can be found on. Default is 0x40
 */
INA219::INA219(const uint8_t address, TwoWire *wire)
{
  _address = address;
  _wire    = wire;
}


/*!
 *  @brief INA219 class destructor
 */
INA219::~INA219()
{
//delete i2c_dev;
}


bool INA219::begin()
{
  if ( isConnected() ) {
    return true;
  }
  return   false;
}


bool INA219::isConnected()
{
  _wire->beginTransmission(_address);
  return ( _wire->endTransmission() == 0);
}


uint8_t INA219::getAddress()
{
  return _address;
}

////////////////////////////////////////////////////////
//
//  Core functions
//
int16_t INA219::reg( int arg, uint8_t reg, uint16_t value )
{
    if ( arg == 0 ) {
        reset();
    }
    if ( arg == 1 ) {
        return readRegister( reg );
    }
    if ( arg == 2 ) {
        Serial.printf("write:register: [%i] <- 0x%04x \r\n", reg, value );
        return writeRegister( reg, value );
    }
    return 0;
}


int INA219::shunt_uV( void )
{
    // 10 uV/bit
    int value = (int16_t) readRegister( 1 );
    return 10 * value;
}


int INA219::bus_mV( void )
{
    // 4 mV/bit
    int value = readRegister( 2 ) >> 3;
    return  4 * value;
}


int INA219::config( int period_ms )
{
    if ( period_ms == 1 ) {
      writeRegister( 0,  CONFIG_VALUE(CONFIG_PG_GAIN, CONFIG_ADC_SAMPLES_1x, CONFIG_ADC_SAMPLES_1x) );
    }
    else if ( period_ms == 2 ) {
      writeRegister( 0,  CONFIG_VALUE(CONFIG_PG_GAIN, CONFIG_ADC_SAMPLES_1,  CONFIG_ADC_SAMPLES_2) );
    }
    else if ( period_ms == 3 ) {
      writeRegister( 0,  CONFIG_VALUE(CONFIG_PG_GAIN, CONFIG_ADC_SAMPLES_1,  CONFIG_ADC_SAMPLES_4) );
    }
    else if ( period_ms == 4 ) {
      writeRegister( 0,  CONFIG_VALUE(CONFIG_PG_GAIN, CONFIG_ADC_SAMPLES_2,  CONFIG_ADC_SAMPLES_4) );
    }
    else if ( period_ms == 5 ) {
      writeRegister( 0,  CONFIG_VALUE(CONFIG_PG_GAIN, CONFIG_ADC_SAMPLES_4,  CONFIG_ADC_SAMPLES_4) );
    }
    else {
      writeRegister( 0,  CONFIG_VALUE(CONFIG_PG_GAIN, CONFIG_ADC_SAMPLES_2,  CONFIG_ADC_SAMPLES_8) );
    }
    return period_ms;
}
////////////////////////////////////////////////////////
//
//  Configuration
//
bool INA219::reset()
{
    writeRegister( 0, CONFIG_VALUE(CONFIG_PG_GAIN, CONFIG_ADC_SAMPLES_2, CONFIG_ADC_SAMPLES_8) | RESET_BIT );
    delay( 10 );
    writeRegister( 0, CONFIG_VALUE(CONFIG_PG_GAIN, CONFIG_ADC_SAMPLES_2, CONFIG_ADC_SAMPLES_8) );
    return true;
}

////////////////////////////////////////////////////////
//
//  PRIVATE
//
uint16_t INA219::readRegister(uint8_t reg)
{
    _wire->beginTransmission(_address);
    _wire->write(reg);
    _wire->endTransmission();

    _wire->requestFrom(_address, (uint8_t)2);
    uint16_t value = _wire->read();
    value <<= 8;
    value |= _wire->read();
    return value;
}


uint16_t INA219::writeRegister(uint8_t reg, uint16_t value)
{
    _wire->beginTransmission(_address);
    _wire->write(reg);
    _wire->write(value >> 8);
    _wire->write(value & 0xFF);
    return _wire->endTransmission();
}

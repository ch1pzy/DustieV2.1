#include "CurrentSensor.h"
#include "configdustie.h"
#include <Arduino.h>
#include <string.h>
#include <Wire.h>
#include <EmonLib.h>
//#include<ADS1115_WE.h>                                                             // ##### ADC Change

// Add EmonLib object for AC sensing
extern EnergyMonitor emonAC1;
extern EnergyMonitor emonAC2;
extern EnergyMonitor emonAC3;
extern EnergyMonitor emonAC4;
//extern ADS1115_WE adc;                                                            // ##### ADC Change
extern bool remoteSensorCT;
extern bool remoteSensorGPIO;
extern int RemoteSensorCurrent;
//extern int RemoteSensorCTcurrent;
//extern struct ToolConfig Tool;

// ----------------------------------------------------------------------------------------------------
CurrentSensor::CurrentSensor(int type, int adcName, int pin, float calibration) : 
    _Type(type),
    adcObj(adcName),
    adcPin(pin),
    iCal(calibration)
{
}
// ----------------------------------------------------------------------------------------------------
void CurrentSensor::begin() {
    // Add error handling for invalid configurations
    if (_Type < 0 || _Type > 4) {                                   
        DEBUG_ERROR(F("Invalid sensor type"));
        return;
    }
    if (_Type == 0) {
        setupAC();
    }
    else if (_Type == 1) {
        setupDC();
    }
    else if (_Type == 2) {
        pinMode(adcPin, INPUT_PULLUP);
    }
    else if (_Type == 3) {
        //setupRemote();
    }
}
// ----------------------------------------------------------------------------------------------------
void CurrentSensor::setupDC() {
    // Configure for DC measurements
    //_AdcVref = 5010;
    //_AdcRes = 1024; 
    //_midPoint = _AdcVref / 2;
    _cycles = 10;                       // was 1000
    //_CalVal = 0;
    _mVperAmpere = iCal;
    //_suppresNoise = true;
    //_mVperStep = _AdcVref / _AdcRes;
    //_mAPerStep = 1000.0 * _mVperStep / _mVperAmpere;
    //_sum = 0;
    //_cyclesum = 0;
}
// ----------------------------------------------------------------------------------------------------
void CurrentSensor::setupAC() {

    // Call emon object based on object ID
    if (adcObj == 2) {
        emonAC2.current(adcPin, iCal); // adcPin is the analog pin, iCal is the calibration constant
    }
    else if (adcObj == 3) {
        emonAC3.current(adcPin, iCal); // adcPin is the analog pin, iCal is the calibration constant
    }
    else if (adcObj == 4) {
        emonAC4.current(adcPin, iCal); // adcPin is the analog pin, iCal is the calibration constant
    }
    else {
        emonAC1.current(adcPin, iCal); // adcPin is the analog pin, iCal is the calibration constant
    } 
}
// ----------------------------------------------------------------------------------------------------
void CurrentSensor::setupRemote() {

}
// ----------------------------------------------------------------------------------------------------
double CurrentSensor::calculateCurrent() {
    if (adcObj == 2) {
        current = emonAC2.calcIrms(NUM_SAMPLES);
    }
    else if (adcObj == 3) {
        current = emonAC3.calcIrms(NUM_SAMPLES);
    }
    else if (adcObj == 4) {
        current = emonAC4.calcIrms(NUM_SAMPLES);
    }
    else {
        current = emonAC1.calcIrms(NUM_SAMPLES);
    } 
    return current;
}
// ----------------------------------------------------------------------------------------------------
double CurrentSensor::Current_mA_DC()  {
    //voltage = 0.0;
  
    //for(int i=0; i<_cycles; i++){
        //adc.startSingleMeasurement();
        //while(adc.isBusy()){}
        //voltage += adc.getResult_mV();
    //}
  
    // voltage /= _cycles;
    // voltage -= zeroCurrentVoltage_mV;
    //current = voltage/0.185;    // _mVperAmpere;     
    //########################################################################          
    //current /= 1000;              may be needed to as the value is possibly in mA not Amps

    // Original DC current measurement logic     
    /*
    analogRead(adcPin);
    for (int i = 0; i < _cycles; i++) {
        int value = analogRead(adcPin);
        if (_suppresNoise) {
            value = (value + analogRead(adcPin))/2;
        }
        _cyclesum += (value);
    }
    if (_cycles > 1) _cyclesum /= _cycles;
    _sum = (_cyclesum / _AdcRes) * _AdcVref; // mV
    current = (_sum - _midPoint + _CalVal) / _mVperAmpere;
*/
    return current;
}
// ----------------------------------------------------------------------------------------------------
int floatToInt(float val)
{
    return val;
}
// ----------------------------------------------------------------------------------------------------
int CurrentSensor::GPIOtrigger()    {
    int trigger = digitalRead(adcPin);
    if (trigger == LOW) {
        trigger = 1;
    }
    else   {
        trigger = 0;
    }
    return trigger;
}
// ----------------------------------------------------------------------------------------------------
int CurrentSensor::RemoteTrigger()  {
    if (adcPin == 2) {
        current = remoteSensorGPIO;
    }
    else {
        //current = remoteSensorCT;
        current = RemoteSensorCurrent;
        //Tool[0].lastCurrent = RemoteSensorCTcurrent;
    } 
    return current;
}
// ----------------------------------------------------------------------------------------------------
double CurrentSensor::GetCurrent()  {
    switch (_Type) {
        case 0: return calculateCurrent(); 
        case 1: return Current_mA_DC();
        case 2: return GPIOtrigger();           //digitalRead(adcPin);
        case 3: return RemoteTrigger();
        default: return 0;
    }
}


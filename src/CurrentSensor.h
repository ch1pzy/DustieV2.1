#ifndef CURRENT_SENSOR_H
#define CURRENT_SENSOR_H
#include "Arduino.h"
#include <stdarg.h>
#include <Adafruit_PCF8575.h>
#include "configdustie.h"

class CurrentSensor {
private:
    // Constants
    static const int NUM_SAMPLES = 1480;
    const double zeroCurrentVoltage_mV = 0.0;

    // Configuration
    const int _Type;
    const int adcObj;
    const int adcPin;
    const float iCal;
    
    double current;
    double voltage;

    //ACS712 Variables
    int       _mVperAmpere;
    double     _mVperStep;
    double     _mAPerStep;
    int        _AdcVref;
    int        _AdcRes;
    int       _midPoint;
    bool      _suppresNoise;
    int       _CalVal;
    int       _cycles;
    double    _sum;
    double    _cyclesum;
    
    // Private methods
    void setupAC();
    void setupDC();
    void setupRemote();

    double calculateCurrent();
    double Current_mA_DC();
    int floatToInt(float val);
    int GPIOtrigger();
    int RemoteTrigger();

    
public:
    CurrentSensor(int type, int adcName, int pin, float calibration);
    void begin();
    double GetCurrent();
};

#endif
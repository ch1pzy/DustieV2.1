#include <Arduino.h>
#include <Wire.h>
#include <stdint.h>
#include <stdio.h>
#include <LCD_I2C.h>
//#include <Servo.h>
#include "EmonLiteESP.h"
#include <VSync.h>
//#include "thingProperties.h"
#include <Adafruit_PWMServoDriver.h>

// Create different debug levels
#define DEBUG_LEVEL_NONE 0
#define DEBUG_LEVEL_ERROR 1
#define DEBUG_LEVEL_INFO 2
#define DEBUG_LEVEL_VERBOSE 3

#define CURRENT_DEBUG_LEVEL DEBUG_LEVEL_NONE
//#define CURRENT_DEBUG_LEVEL DEBUG_LEVEL_ERROR
//#define CURRENT_DEBUG_LEVEL DEBUG_LEVEL_INFO
//#define CURRENT_DEBUG_LEVEL DEBUG_LEVEL_VERBOSE

#define DEBUG_PRINT(level, msg) \
    if (level <= CURRENT_DEBUG_LEVEL) { \
        Serial.print(F("[DEBUG] ")); \
        Serial.print(F(__FILE__)); \
        Serial.print(F(":")); \
        Serial.print(__LINE__); \
        Serial.print(F(": ")); \
        Serial.println(msg); \
    }
#define DEBUG_ERROR(msg)   DEBUG_PRINT(DEBUG_LEVEL_ERROR, msg)
#define DEBUG_INFO(msg)    DEBUG_PRINT(DEBUG_LEVEL_INFO, msg)
#define DEBUG_VERBOSE(msg) DEBUG_PRINT(DEBUG_LEVEL_VERBOSE, msg)

#define PWM_I2C_ADDRESS             0x40
#define LCD_I2C_ADDRESS             0x27
#define SERVO_FREQ                  50
#define LCD_ROWS                    2
#define LCD_COLS                    16
#define DEBUGVARS                   0                                   // 1 = Show debug variables on LCD

ValueSender<4> RemoteSender;
ValueReceiver<2> RemoteReceiver;
LCD_I2C lcd(LCD_I2C_ADDRESS, LCD_COLS, LCD_ROWS);
EmonLiteESP power;
Adafruit_PWMServoDriver pwm(PWM_I2C_ADDRESS); 

static const int ServoOutputEnable  = 13;
static const int eMonGPIO           = A3;
static const int SensorGPIO         = 3;
static const int EndstopGPIO        = 4;
static const int GateRedLed         = 9;
static const int GateGreenLed       = 10;
static const int SensorCtLed        = 5;
static const int SensorCtRunLed     = 6;
static const int SensorGPIOLed      = 7;
static const int SensorGPIORunLed   = 8;

bool remoteSensorCT;
bool LastremoteSensorGPIO;
bool remoteSensorGPIO;
bool remoteGateEndstop;
bool remoteGateRunning;
//bool remoteGateSleepOn;                                                     // disable tbd
int SensorCT                        = 0;
int RemoteSensorCurrent             = 0;
int SensorCNC                       = 0;
int GateEndstop                     = 0;
int remoteGateServo                 = 0;
int LastremoteGateServo             = 0;    
int GateRunning;
//int GateSleepOn;

char* dispStatus[17] {
            "Tool - Standby  ",     // 0    0                   // "Tool CGEROSM    ", 
            "CNC Running     ",     // 3    1                   // "Crun CGEROSM    ",
            "TableSaw Running",     // 5    2                   // "Trun CGEROSM    ", 
            "Gate Opened",          // 1    3
            "Gate Closed",          // 2    4
            "CNC Powered Off",      // 4    5
            "Tool Powered Off",     // 6    6
            "Servo Move Rcvd",      // 7    7
            "Servo Sleep",          // 8    8
            "Servo Wake"            // 9    9
        };
int dispStatusMsg                   = 0;

char dispToolOn[7]                  = ">> ON ";
char dispToolOff[7]                 = ">> OFF";

unsigned long StatusDisplayedMillis = 0;
unsigned long StatusDispTimer       = 6000;                                 // 6 seconds

bool GateState                      = 0;
double Current                      = 0;
double ToolThreshold                = 1.5; //debug                          //1.5;
unsigned long SensReadPrevMillis    = 0;
unsigned long DispPrevMillis        = 0;

uint8_t TriggerCounts               = 0;
char strbuf2[200];
unsigned int adcBits                = 10;                                   // ADC bit resoltion (normally 10)
double referenceVoltage             = 1.1;                                  // 1.0V for a bare ESP8266 chip
double currentRatio                 = 19;         // 21.875    (6.25 x 7)/2                        // 30A 1V for a YHDC SCT-013-030
                                                       // (1500watt x "currentRatio") / sensor output amps = new ratio... maybe????
double mainsVoltage                 = 230.0;                                // EU standard
unsigned int samples                = 1000;                                 // 1000 samples each time we measure current
//Servo myservo;

//----------------------------------------------------------------------
unsigned int currentCallback() {
   return analogRead(eMonGPIO);
}
//----------------------------------------------------------------------
void setup() {
    Serial.begin(19200);
    //delay(1500); 

    // Initialize the LCD and turn on the backlight
    lcd.begin();
    lcd.backlight();

    analogReference(INTERNAL);
    power.initCurrent(currentCallback, adcBits, referenceVoltage, currentRatio);

    DEBUG_VERBOSE(F("Initializing PWM driver..."));
    if (!pwm.begin()) {
        DEBUG_ERROR(F("Couldn't find PWMServoDriver"));
        while (1);
    }
    pwm.setOscillatorFrequency(27000000);
    pwm.setPWMFreq(SERVO_FREQ);   
    DEBUG_VERBOSE(F("PWM Settiings initialized"));
    // pwm.setPWM(0, 0, 420);                                  // Initialize to closed position ###################################

    pinMode(EndstopGPIO, INPUT_PULLUP);                     // configure Endstop input pin
    pinMode(SensorGPIO, INPUT_PULLUP);                      // GPIO Sensor
    pinMode(GateRedLed, OUTPUT);  
    pinMode(GateGreenLed, OUTPUT);
    pinMode(SensorCtLed, OUTPUT);
    pinMode(SensorCtRunLed, OUTPUT);
    pinMode(SensorGPIOLed, OUTPUT);
    pinMode(SensorGPIORunLed, OUTPUT);
    pinMode(ServoOutputEnable, OUTPUT);
    digitalWrite(ServoOutputEnable, LOW);

    if (CURRENT_DEBUG_LEVEL == DEBUG_LEVEL_NONE)  { 
        RemoteSender.observe(SensorCT);
        RemoteSender.observe(GateEndstop);
        RemoteSender.observe(SensorCNC);
        RemoteSender.observe(RemoteSensorCurrent);
        RemoteReceiver.observe(GateRunning);
        RemoteReceiver.observe(remoteGateServo);
        //RemoteReceiver.observe(GateSleepOn);
    }
    EndstopHandler(1);
}
//----------------------------------------------------------------------
void loop() {
    DispHandler();
    if (CURRENT_DEBUG_LEVEL == DEBUG_LEVEL_NONE)  { 
        vSyncHandler(); 
    }
    ProcessRunLights();
    ProcessCTsensor();
    ProcessGPIOsensor();
    ProcessEndstop();
    //ProcessGateSleep();
    ProcessServo();
    //if (CURRENT_DEBUG_LEVEL == DEBUG_LEVEL_NONE)  { 
    //    RemoteSender.sync();
    //}
    //IntTObool();
}
//----------------------------------------------------------------------
void vSyncHandler() {
    boolTOint(); 
    RemoteReceiver.sync();
    RemoteSender.sync();
    IntTObool();
}
//----------------------------------------------------------------------
void boolTOint() {
    if (remoteSensorCT) {
        SensorCT = 1;
    }
    else {
        SensorCT = 0;
    }
    if (remoteSensorGPIO) {
        SensorCNC = 1;
    }
    else {
        SensorCNC = 0;
    }
    if (remoteGateEndstop) {
        GateEndstop = 1;
    }
    else {
        GateEndstop = 0;
    }
}
void IntTObool() {
    // Int to Bool
    if (GateRunning == 1) {
        remoteGateRunning = 1;
    }
    else {
        remoteGateRunning = 0;
    }
    /*if (GateSleepOn == 1) {
        remoteGateSleepOn = 1;
    }
    else {
        remoteGateSleepOn = 0;
    }*/
}
int DoubleTOint(double val)
{
    return val;
}
//----------------------------------------------------------------------
void debugVariables() {
    Serial.print("      ");
    Serial.print("CT");
    Serial.print(" | ");
    Serial.print("GPIO");
    Serial.print(" | ");
    Serial.print("STOP");
    Serial.print(" | ");
    Serial.print("RUN");
    Serial.print(" | ");
    Serial.println("SERVO");  
    //              CT | GPIO | STOP | RUN | SERVO
    Serial.println("___________________________________");
    Serial.print("REM | ");
    Serial.print(remoteSensorCT);
    Serial.print("  |   ");
    Serial.print(remoteSensorGPIO);
    Serial.print("  |   ");
    Serial.print(remoteGateEndstop);
    Serial.print("  |  ");
    Serial.print(remoteGateRunning);
    Serial.print("  |  ");
    Serial.println(remoteGateServo);
    Serial.print("INT | ");
    Serial.print(SensorCT);
    Serial.print("  |   ");
    Serial.print(SensorCNC);
    Serial.print("  |   ");
    Serial.print(GateEndstop);
    Serial.print("  |  ");
    Serial.println(GateRunning);
}
void lcdDebugVars() {
    lcd.setCursor(5, 0);
    lcd.print(remoteSensorCT);              // C
    lcd.print(remoteSensorGPIO);            // G
    lcd.print(remoteGateEndstop);           // E
    lcd.print(remoteGateRunning);           // R
    //lcd.print(remoteGateSleepOn);           // O
    lcd.print(remoteGateServo);             // S
    lcd.print(RemoteSensorCurrent);      // M
    lcd.setCursor(5, 1);
    lcd.print(SensorCT);
    lcd.print(SensorCNC);
    lcd.print(GateEndstop);
    lcd.print(GateRunning);
    //lcd.print(GateSleepOn);
}
//----------------------------------------------------------------------
void ProcessEndstop() {
    if (GateState != digitalRead(EndstopGPIO))  {                // Has endstop changed since last read
        DEBUG_INFO(F("Endstop Handler Called"));
        //endstopStateChanged = true;
        EndstopHandler(0);
    }                
}
void EndstopHandler(bool init) {  
    remoteGateEndstop = digitalRead(EndstopGPIO);
    if ((remoteGateEndstop != GateState) || (init == 1)) {                          // was | (bitwise OR); just changed to || (logical OR) to see if it works
        // means gate has moved
        if (remoteGateEndstop == 1) {
            DEBUG_INFO(F("Endstop is now Open"));
            dispStatusMsg = 3;                                                      // Reversed the status LED for the endstop, due to endstop being reversed, but on the main DUstie instance.
            //digitalWrite(GateRedLed, LOW);                         // led off
            //digitalWrite(GateGreenLed, HIGH);                        // led on
            digitalWrite(GateGreenLed, LOW);                         // led off
            digitalWrite(GateRedLed, HIGH);                            // led on
            GateState = 1;
        }
        else {
            DEBUG_INFO(F("Endstop is now Closed"));  
            dispStatusMsg = 4;
            //digitalWrite(GateGreenLed, LOW);                         // led off
            //digitalWrite(GateRedLed, HIGH);                            // led on
            digitalWrite(GateRedLed, LOW);                         // led off
            digitalWrite(GateGreenLed, HIGH);                        // led on
            GateState = 0;
        }   
    }
}
//----------------------------------------------------------------------
/*void ProcessGateSleep() {
    if (remoteGateSleepOn) {
        digitalWrite(ServoOutputEnable, HIGH);
    }
    else {
        digitalWrite(ServoOutputEnable, LOW);
        delay(10);
    }
}*/
void SleepHandler(bool Action) {
    if (Action == 1) {                                       // Sleep
    //if (remoteGateSleepOn) {
        delay(2000);
        digitalWrite(ServoOutputEnable, HIGH);               // HIGH Disables all Servo Outputs
        dispStatusMsg = 8;
    }
    else {                                                   // Wake                                                        
        digitalWrite(ServoOutputEnable, LOW);                // LOW Enables all Servo Outputs
        delay(250);
        dispStatusMsg = 9;
    }
}
//----------------------------------------------------------------------
void ProcessServo() {
    if (remoteGateServo != LastremoteGateServo)  {                // Has endstop changed since last read
        
        sprintf(strbuf2, "Remote Servo Change Called, requested Servo target - %d", remoteGateServo );
        DEBUG_VERBOSE(strbuf2);
        dispStatusMsg = 7;
        onRemoteServoChange();
        LastremoteGateServo = remoteGateServo;
    }                
}
void onRemoteServoChange()  { 
    SleepHandler(0);
    pwm.setPWM(0, 0, remoteGateServo);
    SleepHandler(1);
}
//----------------------------------------------------------------------
void ProcessCTsensor()  {
   if (millis() > SensReadPrevMillis + 500)  {
        Current = power.getCurrent(samples);
        if (RemoteSensorCurrent != Current) {
            sprintf(strbuf2, "Remote Sensor current was %f amps @ last reading", Current);
            DEBUG_VERBOSE(strbuf2);     
            RemoteSensorCurrent = Current;
        }
        //if ((remoteGateRunning) | (GateRunning == 1)) {
        //    RemoteSensorCTcurrent = DoubleTOint(Current);
        //}
        /*
        if (remoteSensorCT)   {                                     // True if extraction is running and was triggered via a sensor
            if (CURRENT_DEBUG_LEVEL == DEBUG_LEVEL_VERBOSE)  {
                Serial.print("Triggered Sensor current was ");
                Serial.print(Current);
                Serial.println("amps @ last reading");
            }
            if (Current <= ToolThreshold)  {                        //if tool current has dropped below threshold, run stop procedure
                remoteSensorCT = false;
                digitalWrite(SensorCtLed, LOW);
                digitalWrite(SensorCtRunLed, LOW);
                dispStatusMsg = 6;
                RemoteSensorCurrent = 0;
                DEBUG_VERBOSE(F("Sensor Threshold No Longer Exceeded"));
            }
        }
        else {
            if (CURRENT_DEBUG_LEVEL == DEBUG_LEVEL_VERBOSE)  {
                Serial.print("Sensor current was ");
                Serial.print(Current);
                Serial.println("amps @ last reading");
            }
            if (Current >= ToolThreshold)  { 
                TriggerCounts++;
                if (TriggerCounts >= 3)  {
                    remoteSensorCT = true;
                    digitalWrite(SensorCtLed, HIGH);
                    dispStatusMsg = 2;
                    sprintf(strbuf2, "Threshold Triggered - exceeded %d times", TriggerCounts);
                    DEBUG_VERBOSE(strbuf2);  
                }
            }
            else   {
              TriggerCounts = 0;    
            }
        }*/
      SensReadPrevMillis = millis();
    }
}
void ProcessGPIOsensor() {
    remoteSensorGPIO = !digitalRead(SensorGPIO);
    if (remoteSensorGPIO != LastremoteSensorGPIO)  {                // Has sensor changed since last read
        sprintf(strbuf2, "Remote GPIO Sensor has Changed - value is now: %d", remoteSensorGPIO );
        DEBUG_VERBOSE(strbuf2);
        if (remoteSensorGPIO == 1) {
            dispStatusMsg = 1;
            digitalWrite(SensorGPIOLed, LOW);
            digitalWrite(SensorGPIORunLed, HIGH);
        }
        else {
            dispStatusMsg = 5;
            digitalWrite(SensorGPIOLed, LOW);
            digitalWrite(SensorGPIORunLed, LOW);
        }
        LastremoteSensorGPIO = remoteSensorGPIO;
    }                
}
//----------------------------------------------------------------------
void ProcessRunLights() {
    if (remoteGateRunning) {
        if (remoteSensorGPIO == 1) {
            digitalWrite(SensorCtRunLed, LOW);                  // green        TableSaw
            digitalWrite(SensorCtLed, HIGH);                    // red          TableSaw
            digitalWrite(SensorGPIOLed, LOW);                   // red          CNC
            digitalWrite(SensorGPIORunLed, HIGH);               // green        CNC
        }
        else if (Current >= ToolThreshold) {
            digitalWrite(SensorGPIORunLed, LOW);                // green        CNC
            digitalWrite(SensorGPIOLed, HIGH);                  // red          CNC
            digitalWrite(SensorCtLed, LOW);                     // red          TableSaw
            digitalWrite(SensorCtRunLed, HIGH);                 // green        TableSaw
        }
        else {
            digitalWrite(SensorGPIORunLed, LOW);                // green        CNC
            digitalWrite(SensorGPIOLed, HIGH);                  // red          CNC
            digitalWrite(SensorCtRunLed, LOW);                  // green        TableSaw
            digitalWrite(SensorCtLed, HIGH);                    // red          TableSaw
        }
    }
}
//----------------------------------------------------------------------
void PrintCurrent(double current)  {                                // change to current display
    lcd.setCursor(0, 1);
    if (!remoteSensorGPIO) {
        lcd.print(current);
        lcd.print("amps");
    }
    else {
        lcd.print(" CNC      ");
    }
}
//----------------------------------------------------------------------
void PrintTrigger(bool trigger)   {                             //      // Print Trigger State
    lcd.setCursor(10, 1);
    if (trigger) {
        lcd.print(dispToolOn);
    }
    else {
        lcd.print(dispToolOff);
    }
}
//----------------------------------------------------------------------
void DispHandler() {
    if (millis() > DispPrevMillis + 500) {
        DispState();
        DispPrevMillis = millis();
        if (CURRENT_DEBUG_LEVEL == DEBUG_LEVEL_VERBOSE)  { 
            debugVariables();
        }
    }  
}
void DispState() {
    //lcd.clear();                                          // only need to call this when a state change occurs and still haven't coded for display states either
    lcd.setCursor(0, 0);
    lcd.print(dispStatus[dispStatusMsg]);                   // print first line as status msg
    if (dispStatusMsg >= 2) {                               // if the mgs to be display is not the default 
        if (StatusDisplayedMillis == 0) {                       // if the var for when the status message begun to be displayed is 0. 
            StatusDisplayedMillis = millis();                   // i.e. this is the first loop of the status msg changing, set the start time to now
        }
        if (millis() > StatusDisplayedMillis + StatusDispTimer) {   // has the timer expired
            dispStatusMsg = 0;                                      // change the message back to default
            StatusDisplayedMillis = 0;                              // reset to 0, due to var's use as a flag in the startup process for alternate status msg's
        }
    }
    /*if (!remoteGateRunning) {
        PrintCurrent(RemoteSensorCurrent);   
    }
    else {*/
        PrintCurrent(Current);   
    //}
    if (DEBUGVARS != 1) {
        if (remoteSensorCT == 1) {          // if either sensor is flagged as ON show ON message     //  || (remoteSensorGPIO = 1))
            PrintTrigger(1);
        }
        else {
            PrintTrigger(0);                                            // show OFF message
        }
    }
    else {
        lcdDebugVars();
    }                                       
}
//#include <Keypad.h>
#include "configdustie.h"
#include "CurrentSensor.h"
#include <SPI.h>
#include <Arduino.h>
#include <Wire.h>
#include <stdint.h>
#include <stdio.h>
#include <LCD_I2C.h>
#include <Arduino_LED_Matrix.h>
#include <Adafruit_PWMServoDriver.h>
#include <Adafruit_PCF8575.h>
#include <VSync.h>
#include <EmonLib.h>
#include <Adafruit_NeoPixel.h> 
#include <Keypad_MC17.h>
#include <Wire.h>
#include <Keypad.h>
#include <ADS1115-SOLDERED.h>


 

volatile bool       endstopStateChanged                 = false;
volatile uint32_t   lastendstopInterruptTime            = 0;
const uint32_t      ENDSTOP_INTERRUPT_DEBOUNCE_MS       = 5;

static uint32_t     lastEstopButtonTime                 = 0;
static bool         lastEstopButtonState                = HIGH;                     // Assuming pull-up configuration
const uint32_t      ESTOP_BUTTON_DEBOUNCE_MS            = 50;                       // Longer debounce time for manual button

void endstopISR() {
    uint32_t endstopinterruptTime = millis();
    // Simple software debounce in ISR
    if (endstopinterruptTime - lastendstopInterruptTime > ENDSTOP_INTERRUPT_DEBOUNCE_MS) {
        endstopStateChanged = true;
        lastendstopInterruptTime = endstopinterruptTime;
    }
}
const byte          ROWS                                = 4;                        //four rows
const byte          COLS                                = 3;                        //three columns
char keys[ROWS][COLS] = {
  {'1','2','3'},
  {'4','5','6'},
  {'7','8','9'},
  {'*','0','#'}
};
byte                rowPins[ROWS]                       = {0, 1, 2, 3};             //connect to the row pinouts of the keypad
byte                colPins[COLS]                       = {4, 5, 6};                //connect to the column pinouts of the keypad
Keypad_MC17         keypad( makeKeymap(keys), rowPins, colPins, ROWS, COLS, KEYPAD_I2C_ADDR );

ValueReceiver<4>    receiver;
ValueSender<2>      sender;
Adafruit_PCF8575    endstops; 
Adafruit_PWMServoDriver pwm(PWM_I2C_ADDR);
ArduinoLEDMatrix    matrix;
EnergyMonitor       emonAC1;
EnergyMonitor       emonAC2;
EnergyMonitor       emonAC3;
EnergyMonitor       emonAC4;
ADS1115             ADS(ADS_I2C_ADDRESS);
LCD_I2C             lcd(LCD_I2C_ADDR, LCD_COLS, LCD_ROWS);    
Adafruit_NeoPixel   pixels(NUM_PIXELS, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);

// Arduino LED Matrix Animation for Uno R4 Wifi
const uint32_t fan[][4] = {
  {
		0xeb0e035,
		0xb3b835b0,
		0xe00eb000,
		66
	},
	{
		0x1c51d80b,
		0x93583a53,
		0x70075000,
		66
	},
	{
		0x1353b83b,
		0x50401b93,
		0xb8195000,
		66
	},
	{
		0x763703a,
		0x63580ba1,
		0xd81c6000,
		66
	}
};

enum                AppModeValues   {
                                                        APP_NORMAL_MODE,
                                                        APP_TOOL_RUNNING,
                                                        APP_TOOL_ENDING
};
enum                endingModeValues  {
                                                        SHUTDOWN_DELAY,          // Tool Finished - Extractor shutdown Delay.
                                                        SHUTDOWN_SPINDOWN,       // Extractor Powered off - Waiting for motor to stop spinning.
                                                        SHUTDOWN_GATE_RESET,     // Close all gates - effectively reseting the ready state.
                                                        SHUTDOWN_GATE_DELAY      // Previous Tool Use was Consecutive - Gates remain ready to same to tool, Delay Closing all gates.
};
enum                DisplayPages {
                                                        STANDBY,
                                                        RUNNING,
                                                        SENSORS,
                                                        DIAGS
};
char*               dispStatus[17] {
                                                        //"  CGERS  ",          // 0                      // for use with DEBUG_VARS=1
                                                        "StandBy  ",            // 0             
                                                        "GateERR-",             // 1
                                                        "Running",              // 2
                                                        "Stopping",             // 3
                                                        "Spindown",             // 4
                                                        "Sleep ON",             // 5
                                                        "GateClose",            // 6
                                                        "Trigger ON",           // 7
                                                        "TriggerOFF",           // 8
                                                        "GateMoved",            // 9
                                                        "Sleep Off"             // 10
};
char*               sensorName[8] {
                                                        "ZMC-CT",
                                                        "ACS-712",
                                                        "GPIO",
                                                        "REMOTE"
};
//----------- NeoPixel Predefined Colours --------------
uint32_t            red                                 = pixels.Color(255, 0, 0);
uint32_t            green                               = pixels.Color(0, 255, 0);
uint32_t            blue                                = pixels.Color(0, 0, 255);
uint32_t            black                               = pixels.Color(0, 0, 0);
uint32_t            white                               = pixels.Color(255, 255, 255);
uint32_t            cyan                                = pixels.Color(0, 255, 255);
uint32_t            purple                              = pixels.Color(255, 0, 255);
uint32_t            yellow                              = pixels.Color(255, 255, 0);
//----------------- vSync Variables --------------------
bool                remoteSensorCT;
bool                remoteSensorGPIO;
bool                remoteGateEndstop;
bool                remoteGateRunning;
//bool                remoteGateSleepOn;                              // disbale tbd
int                 remoteGateServo;
int                 SensorCT;
int                 RemoteSensorCurrent;
int                 SensorCNC;
int                 GateEndstop;
int                 GateRunning;
//int                 GateSleepOn;                                    // disbale tbd
//------------------- Time States ----------------------
unsigned long       ttlTrackerStart                     = 0;
unsigned long       ttlTrackerRunning                   = 0;
unsigned long       StopTimerStart                      = 0;
unsigned long       SpindownTimerStart                  = 0;
unsigned long       CloseTimeDelayTimerStart            = 0;
unsigned long       lastDisplayUpdate                   = 0;
unsigned long       lastActiveToolStopTime              = 0;
unsigned long       Time                                = 0;    

unsigned long       SonarDispPrevMillis                 = 0;
unsigned long       SonarPrevMillis                     = 0;
unsigned long       ErrorLedPrevMillis                  = 0;
unsigned long       SensReadPrevMillis                  = 0;
unsigned long       DispPrevMillis                      = 0;
unsigned long       TimerDispPrevMillis                 = 0;
unsigned long       StatusDisplayedMillis               = 0;
unsigned long       StatsDisplayMillis                  = 0;
unsigned long       ShutdownRemainingTime               = 0;
unsigned long       ShutdownSpindownRemainingTime       = 0;
unsigned long       ShutdownGateDelayRemainingTime      = 0;
//-------------- Static Time Intervals -----------------
const unsigned long ShutdownCloseTimeDelay              = 300000;              //5 minutes in milliseconds
const unsigned long lastActiveToolStopDelay             = 300000;
const unsigned long SonarSensorCheckDelay               = 300000;
const unsigned long StatsDisplayDelay                   = 300000;
static const int    ErrorLedDelay                       = 1000;                 // 1 Second
const unsigned long MOTORSPINDOWNTIME                   = 4000;
static const int    GATERETRYS                          = 3;
static const int    START_ERROR_RETRYS                  = 3;
static const int    GATERETRYDELAY                      = 550;
const unsigned long StatusDispTimer                     = 6000;                 // 6 seconds 
static const int    DISPLAY_REFRESH_INTERVAL            = 500;                  // 0.5 second
//----------------- Dynamic Variables ------------------
byte                appMode                             = APP_NORMAL_MODE; 
byte                endingMode                          = SHUTDOWN_DELAY;                                             
byte                dispPageInuse                       = SENSORS;                    // Default to sensor page on first boot
bool                gateStates[NUMBER_OF_GATES]         = {false};
uint8_t             triggerCounts[NUMBER_OF_TOOLS]      = {0};
bool                TriggersEnabled                     = 1;
char                strbuf2[200];
bool                SonarBinDisp                        = 0;
bool                ErrorLedDisp                        = 0;
byte                btn;
int                 activeTool                          = 99;
int                 lastActiveTool                      = 99;
int                 GateDelay                       = 550;
bool                extractorRunning                    = false;
bool                SubsequentToolUse                   = 0;
bool                sensorTriggered                     = 0;
int                 TriggerPollingCount;
byte                complete                            = false; 
double              placeHolder                         = 0;
static const int    dispStatusMsgRollover               = 5;
int                 dispStatusMsg                       = 0;
char                dispToolOn[7]                       = ">> ON ";
char                dispToolOff[7]                      = ">> OFF";      

// ======================= Tool Configuration =======================
#if ACTIVE_EXTRACTOR == EXTRACTOR_100MM
const uint8_t Tool_Gate_Cfg[NUMBER_OF_TOOLS + 1][NUMBER_OF_GATES] = {
    // Gates: 0: X-Room, 1: TableSaw, 2: Split, 3: Router
    {1, 1, 0, 0},   // 0. Table-Saw
    {1, 0, 0, 0},   // 1. CNC
    {1, 0, 0, 1},   // 2. Bench Router
    {0, 0, 0, 0}    // 3. Closed
};
#elif ACTIVE_EXTRACTOR == EXTRACTOR_40MM
const uint8_t Tool_Gate_Cfg[NUMBER_OF_TOOLS + 1][NUMBER_OF_GATES] = {
    // Gates: 0: BanSawVac, 1: 35mmDfnc, 2: MitreSaw, 3: Drill, 4: DiscSand
    {1, 0, 0, 0, 0},   // 0. Bandsaw
    {1, 1, 0, 0, 0},   // 1. Floor Sweep
    {0, 1, 1, 0, 0},   // 2. Mitre Saw
    {0, 1, 0, 1, 0},   // 3. Drill
    {0, 1, 0, 0, 1},   // 4. Disc Sander
    {0, 0, 0, 0, 0}    // 5. Closed
};
#else
const uint8_t Tool_Gate_Cfg[NUMBER_OF_TOOLS + 1][NUMBER_OF_GATES] = {
   //0, 1, 2, 3, 4, 5, 6, 7, 8,                //Overlay this on next line to make transposing gate changes easier//      4, 2, 3,   
    {1, 1, 0, 0, 0, 0, 0, 0, 0},   // 0. Table-Saw                  // ESP - SCT           
    {1, 0, 0, 0, 0, 0, 0, 0, 0},   // 1. CNC                        // ESP - GPIO
    {0, 0, 1, 0, 0, 0, 0, 0, 0},   // 2. Bandsaw                    // RELAY-CT-ZMC
    {0, 0, 1, 1, 0, 0, 0, 0, 0},   // 3. Floor Sweep                // GPIO
    {0, 0, 0, 0, 1, 1, 1, 0, 0},   // 4. Bench Router               // CT-ZMC
    {0, 0, 0, 0, 0, 1, 1, 0, 0},   // 5. Mitre Saw                  // CT-ZMC (SCT)
    {0, 0, 0, 0, 0, 1, 0, 1, 0},   // 6. Drill                      // CT-ZMC
    {0, 0, 0, 0, 0, 1, 0, 0, 1},   // 7. Disc Sander                // CT-ZMC
    {0, 0, 0, 0, 0, 0, 0, 0, 0}    // 8. Closed                     // Resting closed state for validation tests
};
#endif
struct ToolConfig {
    char        name[11];                   // ToolName (removed const)
    double      threshold;                  // Trigger Threshold
    const unsigned long   ShutdownTimer;    // Seconds, Value to be used for Extractor shutdown delay after tool stops running
    const int   Type;                       // Current Sensor Type
    const int   adcPin;                     // Current Sensor adc Pin
    const int   Obj;                        // Current Sensor emonlib Object Number
    const float iCal;                       // Current Sensor Calibration Value
    const bool  hasCurrent;                 // Tool has current measurement
    bool        isEnabled;                  // Enable / DIsable Tool activation via menu or sensor trigger
    double      lastCurrent;
    double      MaxCurrent;
    bool        isRunning;                  // Runtime Only, No EEPROM storage
    int         TriggerCounts;              // Runtime Only, No EEPROM storage
    int         ErrorCounts;
    //bool        isTempTriggerDisabled;
    double      lastStartTTL;
    CurrentSensor sensor;           // CurrentSensor object
    
    // Constructor to initialize all members including CurrentSensor
    ToolConfig(const char* n, double th, unsigned long st, int t, int pin, int obj, float cal, bool amp, bool enabled, double nowamp) :            // , bool running, bool triggered
        threshold(th),
        ShutdownTimer(st),
        Type(t),
        adcPin(pin),
        Obj(obj),
        iCal(cal),
        hasCurrent(amp),
        isEnabled(enabled),
        lastCurrent(nowamp),
        MaxCurrent(0),
        isRunning(false),
        TriggerCounts(0),
        ErrorCounts(0),
        //isTempTriggerDisabled(false),
        sensor(t, obj, pin, cal)    // Initialize CurrentSensor object
    {
        strncpy(name, n, 10);       // Copy name into non-const array
        name[10] = '\0';            // Ensure null termination
    }
};
//  #   NAME    TRIGGER  TIME  SENS ADC OBJ CAL   hasDATA ENABLED             isRUNNING isTRIGGERED
//              CURRENT  OUT   TYPE PIN NO.
#if ACTIVE_EXTRACTOR == EXTRACTOR_100MM
ToolConfig Tool[NUMBER_OF_TOOLS] = {
    {"TableSaw",  1.0,  10000, 3,  0,  0,  19,     true,  true, 0},
    {"CNC",       0.5,  10000, 3,  2,  0,  0,      false, true, 0},
    {"Router",    0.8,  10000, 0,  0,  1,  15.556, true,  true, 0}
};
#elif ACTIVE_EXTRACTOR == EXTRACTOR_40MM
ToolConfig Tool[NUMBER_OF_TOOLS] = {
    {"Bandsaw",   0.5,  10000, 2,  5,  0,  0,      false, true, 0},
    {"FloorSweep",0.5,  10000, 2,  6,  0,  0,      false, true, 0},
    {"MitreSaw",  1.0,  10000, 0,  3,  4,  10,     true,  true, 0},
    {"Drill",     0.3,  10000, 0,  2,  3,  5.6   , true,  true, 0},
    {"Sander",    0.08, 10000, 0,  1,  2,  15.556, true,  true, 0}
};
#else
ToolConfig Tool[NUMBER_OF_TOOLS] = {
/*0*/{"TableSaw",  1.0,  10000, 3,  0,  0,  19,     true,  true, 0},           //, false, false},     Remote Boolean Sensor                  >> SCT-ESP          RemoteSensorCT
/*1*/{"CNC",       0.5,  10000, 3,  2,  0,  0,      false, true, 0},           //, false, false},     Remote Boolean Sensor                  >> GPIO-ESP         RemoteSensorGPIO
/*2*/{"Bandsaw",   0.5,  10000, 2,  5,  0,  0,      false, true, 0},           //, false, false},                                        >> ZMC                        // Measured Amps- 0.5
/*3*/{"FloorSweep",0.5,  10000, 2,  6,  0,  0,      false, true, 0},           //, false, false},   // Floor Sander                          >> GPIO
/*4*/{"Router",    0.8,  10000, 0,  0,  1,  15.556, true,  true, 0},           //, false, false},   // Need Current Measurement          >> GPIO/Relay CT   
/*5*/{"MitreSaw",  1.0,  10000, 0,  3,  4,  10,     true,  true, 0},           //, false, false},                               2000W    >> Zalman CT                  // Old ACS Values - CAL- 0.100, SENS type 2
/*6*/{"Drill",     0.3,  10000, 0,  2,  3,  5.6   , true,  true, 0},           //, false, false},                                        >> ZMC                        // Measured Amps- 0.4
/*7*/{"Sander",    0.08, 10000, 0,  1,  2,  15.556, true,  true, 0}            //, false, false},   // Need Current Measurement          >> ZMC
};
#endif
// zmc calibration = old 3.46... (0.58 x 3.46) / 0.129 = 15.556
// ======================= Gate Configuration =======================
struct GateConfig {
    char            name[11];                   // Gate NickName
    const int       Size;                       // Gate Size (mm)
    const bool      activeLow;                  // Endstop polarity
    const int       EndstopPin; 
    const int       ServoPin;
    uint16_t        ServoCLosed;
    uint16_t        ServoOpen;
    const uint8_t   ledIndex;                   // Single index for Neopixel instead of separate pins
    const uint8_t   ledIndex2;                  // Second LED index for Y-gates
    const bool      isDuct;
    const bool      isYgate;
    const bool      isRemote;                   // isRemote Gate Arduino Cloud based
    const bool      isEnabled;                  // Enable / Disable Gate
    const bool      disabledPosition;           // Lock gate in Open / Close position if disabled
    bool            inError;                    // Runtime Only, Error Flag
};
//id   NAME     SIZE NO/NC ePin sPin SHUT OPEN led led2 isDuct yGate Remote ENABLED LOCKpos ERROR 
#if ACTIVE_EXTRACTOR == EXTRACTOR_100MM
GateConfig Gate[NUMBER_OF_GATES] = {
    {"X-Room",   100, false, 0, 0,  430, 175,  16, 8,  true,  true,  false, true,  false,  false},
    {"TableSaw", 35,  false, 1, 1,  420, 240,  9,  1,  false, false, true , true,  true,   false},
    {"Split",    100, false, 2, 2,  425, 165,  18, 10, true,  true,  false, true,  false,  false},
    {"Router",   62,  true,  4, 4,  410, 165,  20, 12, true,  false, false, true,  false,  false}
};
#elif ACTIVE_EXTRACTOR == EXTRACTOR_40MM
GateConfig Gate[NUMBER_OF_GATES] = {
    {"BanSawVac",100, false, 3, 3,  440, 200,  11, 3,  false, true,  false, true,  false,  false},
    {"35mmDfnc", 100, true,  6, 6,  205, 375,  21, 21, true,  false, false, true,  false,  false},
    {"MitreSaw", 35,  false, 7, 7,  355, 140,  6,  7,  false, false, false, true,  false,  false},
    {"Drill",    35,  false, 8, 8,  395, 185,  14, 15, false, false, false, true,  false,  false},
    {"DiscSand", 35,  false, 9, 11, 155, 375,  22, 23, false, false, false, true,  false,  false}
};
#else
GateConfig Gate[NUMBER_OF_GATES] = {
/*0*/{"X-Room",   100, false, 0, 0,  430, 175,  16, 8,  true,  true,  false, true,  false,  false},  // (0) Y Switch - Cross-Room (100mm) 
/*1*/{"TableSaw", 35,  false, 1, 1,  420, 240,  9,  1,  false, false, true , true,  true,   false},  // (1) TableSaw/CNC (62mm-switched+35mm-AlwaysOn)
/*2*/{"Split",    100, false, 2, 2,  425, 165,  18, 10, true,  true,  false, true,  false,  false},  // (2) 100mm Y Switch
/*3*/{"BanSawVac",100, false, 3, 3,  440, 200,  11, 3,  false, true,  false, true,  false,  false},  // (3) Y Switch FloorVac(100mm) / Bandsaw(62mm)
/*4*/{"Router",   62,  true,  4, 4,  410, 165,  20, 12, true,  false, false, true,  false,  false},  // (4) 62mm Router (black Gate)
/*5*/{"35mmDfnc", 100, true,  6, 6,  205, 375,  21, 21, true,  false, false, true,  false,  false},  // (6) 100mm Ball Gate
/*6*/{"MitreSaw", 35,  false, 7, 7,  355, 140,  6,  7,  false, false, false, true,  false,  false},  // (7) 35mm Y MitreSaw     
/*7*/{"Drill",    35,  false, 8, 8,  395, 185,  14, 15, false, false, false, true,  false,  false},  // (8) 35mm Y Drill            
/*8*/{"DiscSand", 35,  false, 9, 11, 155, 375,  22, 23, false, false, false, true,  false,  false}   // (9) 35mm Y Disc Sander      
};
#endif
// No 7,8,9... if not enough pressure on endstop change 190 to 185 for more or 190 to 195 for less pressure
struct BinConfig {
    const bool      isEnabled;                  // Enable / Disable Bin Checks
    char            name[5];                   // DustBin Name
    const int       TrigPin;
    const int       EchoPin;
    const float     EmptyDistance;
    float           Distance; 
    int             PercentFull;
};
// ENABLED  NAME  TRIG PIN      ECHO PIN  BIN-DEPTH Distance   Percent Full
BinConfig Sonar[2] = {
    {false, "CYC", CYC_TRIG_PIN, CYC_ECHO_PIN, 300, 0, 0},
    {false, "VAC", VAC_TRIG_PIN, VAC_ECHO_PIN, 600, 0, 0}
};

void setup() {
    Serial.begin(19200);                   // Initialize serial and wait for port to open:
    Serial1.begin(19200);                  // vSync UART for remote sync
    //delay(1500);                         // This delay gives the chance to wait for a Serial Monitor without blocking if none is found
    StartRainbow();
    // ======================== Endstops ISR Trigger ===============================
    pinMode(ARDUINO_ENDSTOP_IRQ, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(ARDUINO_ENDSTOP_IRQ), endstopISR, FALLING);
    endstops.begin(ENDSTOPS_I2C_ADDR, &Wire);
    DEBUG_ERROR(F("Initializing PWM driver..."));
    /*if (!pwmDriver.begin()) {
        DEBUG_ERROR(F("Couldn't find PWMServoDriver"));
        while (1);
    }*/       
    pwm.begin();
    pwm.setOscillatorFrequency(27000000);
    pwm.setPWMFreq(SERVO_FREQ);                                            // Analog servos run at ~50 Hz updates
 
    pinMode(ALARM_PIN, OUTPUT);                                            // Initialize the alarm pin as an output
    digitalWrite(ALARM_PIN, LOW); 
    pinMode(RELAY_PIN, OUTPUT);                                            // Initialize the relay pin as an output
    pinMode(SERVOOUTPUTENABLE, OUTPUT);
    digitalWrite(SERVOOUTPUTENABLE, LOW);
    pinMode(Sonar[0].TrigPin, OUTPUT);
    pinMode(Sonar[0].EchoPin, INPUT);
    pinMode(Sonar[1].TrigPin, OUTPUT);
    pinMode(Sonar[1].EchoPin, INPUT);

    // Initialize the LCD at I2C address 0x24 and turn on the backlight
    lcd.begin();
    lcd.backlight();  
    initGates();                                                            // Initialize all gates, endstops, LEDs, and PWM servos
    initSensors();                                                          // Initialize all tool trigger ADC current sensors
    initVsync();
        
    //adc.init();                                                            // ## ADC Change
    //adc.setVoltageRange_mV(ADS1115_RANGE_0256);                            // ## ADC Change 
    //adc.setCompareChannels(ADS1115_COMP_0_1);                              // ## ADC Change
 // Initialize the ADS1115
    ADS.begin();

    // Set up the comparator mode
    ADS.setComparatorMode(0); // 0 = Traditional, 1 = Window
    ADS.setComparatorPolarity(0); // 0 = Low (default), 1 = High
    ADS.setComparatorLatch(0); // 0 = Non-latch, 1 = Latch
    ADS.setComparatorQueConvert(0); // 0 = trigger after 1 conversion

    // Set comparator thresholds
    float f = ADS.toVoltage(1);                // Voltage factor
    ADS.setComparatorThresholdLow(1.234 / f);  // Convert volts to number
    ADS.setComparatorThresholdHigh(3.142 / f); // Convert volts to number

    Serial.println(ADS.getComparatorThresholdLow());
    Serial.println(ADS.getComparatorThresholdHigh());

    #if defined(ARDUINO_UNOR4_WIFI)
        DEBUG_ERROR(F("Uno r4 Wifi detected"));
        matrix.begin(); 
    #endif    
    Wire.begin( );                   // now needed
    keypad.begin( );
    keypad.addEventListener(keypadEvent); //add an event listener for this keypad
    // ***********************************************************************************************************************************************************
    // Now that the below occurs after the keypad i2c expander is initialized, i wonder if I can now use the variables here rather than the direct pin numbers
    keypad.pin_mode(EXTRACTOR_POWER_LED, OUTPUT);                      // EXTRACTOR_POWER_LED
    keypad.pin_write(EXTRACTOR_POWER_LED, LOW);
    keypad.pin_mode(EXTRACTOR_ESTOP_PIN, INPUT);                       // EXTRACTOR_POWER   BUTTON
    DEBUG_VERBOSE(F("Setup done "));
}
void StartRainbow() {
    pixels.begin();                                                     // Initialize Neopixel strip
    pixels.setBrightness(NEOPIXEL_BRIGHTNESS);
    pixels.show();                                                      // Initialize all pixels to 'off'
    //pixels.rainbow(0,2);
    rainbow(5);                                                         // Flowing rainbow cycle along the whole strip
    for (int i = 0; i < NUM_PIXELS; i++) { 
        pixels.setPixelColor(i, black);                                 // Set all pixels to black
    }
    pixels.clear();
    pixels.show();
}
void loop() {
    char key = keypad.getKey();
    ExtractorEstopHandler();
    vSyncHandler();
    RemoteEndstopHandler();
    DispHandler();
    SonarHandler();
    EndstopHandler(); 
    GateErrorLights();
    SensorHandler();
    // Handle different application modes
    switch (appMode)  {
        case AppModeValues::APP_NORMAL_MODE :  {
            // dispPageInuse = SENSORS; // Default to standby page
            break;
        }
        case AppModeValues::APP_TOOL_RUNNING :  {
            //EnvVarUpdate(activeTool);
            break;
        }
        case AppModeValues::APP_TOOL_ENDING:  {
            unsigned long currentTime = millis(); // Current time in milliseconds
            unsigned long elapsedTime;

            switch (endingMode) {
                // ==================================================================================
                //                EXTRACTOR DELAYED POWER-OFF AFTER TOOL USE COMPLETION
                // ==================================================================================
                case endingModeValues::SHUTDOWN_DELAY:
                    elapsedTime = currentTime - StopTimerStart;
                    Time = millis();  // Current time in seconds
                    ShutdownRemainingTime = Tool[activeTool].ShutdownTimer - (Time - StopTimerStart);
                    dispStatusMsg = 3; 
                    if (elapsedTime >= (unsigned long)Tool[activeTool].ShutdownTimer) { 
                        DEBUG_INFO(F("Shutdown Delay Timer Complete"));
                        StopExtractionMotor();                                       // Turn off Extractor Relay
                        //endingMode = SHUTDOWN_SPINDOWN;
                        EnvVarStopped(activeTool); 
                        // SpindownTimerStart = currentTime;                       // Start Spindown Timer
                        // dispStatusMsg = 4;                                      // "Trig.Off" - Update Display Status
                        //PrintTimerTarget(MOTORSPINDOWNTIME);                  // THis should now be called directly via the Display FUnctions
                    }
                    else  {
                        // PrintTimer(remainingTime);     // @@@@@@@@@@@@@@@@@@@@@ DOES THIS NEED TO BE HERE GIVEN IT SHOULD BE HANDLED IN THE RELEVANT DISPLAY PAGE HANDLER AS THAT IS ALSO FIRED EVERY LOOP ITERATION                                                                                         // Display handler migration
                    }
                    break;
                // ==================================================================================
                //                              EXTRACTOR SPINDOWN DELAY
                // ==================================================================================
                case endingModeValues::SHUTDOWN_SPINDOWN:
                    elapsedTime = currentTime - SpindownTimerStart;
                    Time = millis();  // Current time in seconds
                    ShutdownSpindownRemainingTime = MOTORSPINDOWNTIME - (Time - SpindownTimerStart);
                    if (elapsedTime >= (unsigned long)MOTORSPINDOWNTIME) {      // Compare milliseconds to milliseconds
                        DEBUG_INFO(F("Spindown Timer Complete"));
                        /*if (SubsequentToolUse) {
                            endingMode = SHUTDOWN_GATE_DELAY;
                            CloseTimeDelayTimerStart = currentTime;             // Start Gate Delay Timer
                            //PrintTimerTarget(ShutdownCloseTimeDelay);           // THis should now be called directly via the Display FUnctions
                            dispStatusMsg = 5;                                  // "StandBy" - Update Display Status
                            DEBUG_INFO(F("Gate Closing Delayed - Consecutive Tool Use"));
                        } else {*/
                            dispStatusMsg = 6;
                            StopExtraction_GatesClose();                        // Close all gates immediately
                            appMode = APP_NORMAL_MODE;                          // Back to Normal Mode
                            EnvVarReset();
                            DEBUG_INFO(F("Gates Closed - Normal Mode"));
                        //}
                    }
                    else  {
                        // PrintTimer(remainingTime);     // @@@@@@@@@@@@@@@@@@@@@ DOES THIS NEED TO BE HERE GIVEN IT SHOULD BE HANDLED IN THE RELEVANT DISPLAY PAGE HANDLER AS THAT IS ALSO FIRED EVERY LOOP ITERATION                                                                                              // Display handler migration
                    }
                    break;
                // ==================================================================================
                //                    DELAYED GATE CLOSE AFTER EXTRACTOR SHUTDOWN
                // ==================================================================================
                case endingModeValues::SHUTDOWN_GATE_DELAY:
                    elapsedTime = currentTime - CloseTimeDelayTimerStart;
                    ShutdownGateDelayRemainingTime = ShutdownCloseTimeDelay - elapsedTime;
                    dispStatusMsg = 5;
                    if (elapsedTime >= ShutdownCloseTimeDelay) {                // Compare milliseconds to milliseconds
                        DEBUG_INFO(F("Delayed Gate Close Timer Complete"));
                        dispStatusMsg = 6;
                        StopExtraction_GatesClose();                            // Close all gates
                        appMode = APP_NORMAL_MODE;                              // Back to Normal Mode
                        EnvVarReset();
                        DEBUG_INFO(F("Gates Closed after Delay - Normal Mode"));
                    }
                    else  {
                        // PrintTimer(remainingTime);     // @@@@@@@@@@@@@@@@@@@@@ DOES THIS NEED TO BE HERE GIVEN IT SHOULD BE HANDLED IN THE RELEVANT DISPLAY PAGE HANDLER AS THAT IS ALSO FIRED EVERY LOOP ITERATION                                                                                              // Display handler migration
                    }
                    break;
            }
            break; // Exit APP_TOOL_ENDING case
        }
    }
}
// ===================== Launchers / processes Fired every loop iteration ===========================
void vSyncHandler() {
    boolTOint(); 
    receiver.sync();
    sender.sync();
    intTObool();
}
void DispHandler() {
    if (dispStatusMsg >= dispStatusMsgRollover) {                                       // if the msg to be display is not the default // != 0
        if (StatusDisplayedMillis == 0) {                           // if the var for when the status message begun to be displayed is 0. 
            StatusDisplayedMillis = millis();                       // i.e. this is the first loop of the status msg changing, set the start time to now
        }
        if (millis() > StatusDisplayedMillis + StatusDispTimer) {   // has the timer expired
            dispStatusMsg = 0;                                      // change the message back to default
            StatusDisplayedMillis = 0;                              // reset to 0, due to var's use as a flag in the startup process for alternate status msg's
        }
    }
    if (millis() > DispPrevMillis + 500) {
        switch (dispPageInuse) {
            case DisplayPages::STANDBY : {
                DispPageStandby(); 
                break;
            } 
            case DisplayPages::RUNNING : {
                DispPageRunning(); 
                break; 
            }
            case DisplayPages::SENSORS : {
                DispPageSensors(); 
                break;
            }
            case DisplayPages::DIAGS : {
                DispPageDiags(); 
                break;
            }
        }
        //DispState();
        DispPrevMillis = millis();
    }  
}
void SonarHandler() {
    if ((millis() > SonarPrevMillis + SonarSensorCheckDelay) || (SonarPrevMillis == 0)){
        if (appMode != APP_TOOL_RUNNING) {
            if (Sonar[0].isEnabled) {
                ProcessBinSonar(0);
            }
            if (Sonar[1].isEnabled) {
                ProcessBinSonar(1);
            }
            SonarPrevMillis = millis();
        }
    }  
}
void SensorHandler() {
    if (millis() > SensReadPrevMillis + 500)  {
        ProcessSensors();
        SensReadPrevMillis = millis();
    }
}
void RemoteEndstopHandler() {
    if (!remoteGateEndstop != gateStates[1]) {
        endstopStateChanged = true;
        DEBUG_INFO(F("We have Remote Gate Movement afoot..."));
        //gateStates[1] = remoteGateEndstop;
        //EndstopHandler(0);
    }
}
void EndstopHandler() {
    if (!endstopStateChanged) return;
    DEBUG_VERBOSE(F("We have estop interruptions..."));
    ProcessEndstops(0);
    endstopStateChanged = false;
}
void ExtractorEstopHandler() {
    bool currentButtonState = keypad.pin_read(EXTRACTOR_ESTOP_PIN);
    uint32_t currentTime = millis();
    // Check if state changed and debounce time has passed
    if (currentButtonState != lastEstopButtonState && 
        (currentTime - lastEstopButtonTime) > ESTOP_BUTTON_DEBOUNCE_MS) {
        // Update the last button press time
        lastEstopButtonTime = currentTime;
        // Only trigger on button press (LOW if using pull-up)
        if (currentButtonState == LOW) {
            if (!extractorRunning) {
                StartExtractionMotor();
            } else {
                StopExtractionMotor();
            }
        }
        // Update the last button state
        lastEstopButtonState = currentButtonState;
    }
}
void GateErrorLights() {
    // need to create an overall Error flag, me thinks so this doesnt run all the time
    // also needed as something has to be able to reset the flag
    // *********************************************************
    //Really need to map out the process flow (i.e. pseudo code) to map the in / out's of the process flow to map where errors can be called 
    if (millis() > ErrorLedPrevMillis + ErrorLedDelay) {
        ErrorLedDisp = !ErrorLedDisp;
        ErrorLedPrevMillis = millis();
        for(int i = 0; i < NUMBER_OF_GATES; i++) {
            if (Gate[i].isEnabled) {
                if (Gate[i].inError) {
                    bool ErrorLedColour = ErrorLedDisp == 1;
                    pixels.setPixelColor(Gate[i].ledIndex, ErrorLedColour ? white : black);
                    pixels.setPixelColor(Gate[i].ledIndex2, ErrorLedColour ? white : black);
                }
            }
        }
        pixels.show();
    }    
}
void intTObool() {                                                      // variables from VSYNC from remote Arduino convert back to Bool.
    if (SensorCT == 1) {
        remoteSensorCT = 1;
    }
    else {
        remoteSensorCT = 0;
    }
    if (SensorCNC == 1) {
        remoteSensorGPIO = 1;
    }
    else {
        remoteSensorGPIO = 0;
    }
    if (GateEndstop == 1) {
        remoteGateEndstop = 1;
    }
    else {
        remoteGateEndstop = 0;
    }
}
void boolTOint() {                                                      // variables going to VSYNC to send to remote Arduino convert to int.
    if (remoteGateRunning == 1) {
        GateRunning = 1;
    }
    else {
        GateRunning = 0;
    }
    /*if (remoteGateSleepOn == 1) {
        GateSleepOn = 1;
    }
    else {
        GateSleepOn = 0;
    }*/
}
void keypadEvent(KeypadEvent key){                                      // Event Listener configured in setup()
    switch (keypad.getState()){
        case PRESSED: {
            switch (key) {
                case '#': {
                    for (int i = 0; i < NUMBER_OF_TOOLS; i++)  {
                        TriggerDisable(i);
                    }
                    DEBUG_INFO(F("All Triggers Disabled"));
                    dispStatusMsg = 8;
                    break;
                }
                case '*': {
                    for (int i = 0; i < NUMBER_OF_TOOLS; i++)  {
                        TriggerEnable(i);
                    }
                    dispStatusMsg = 7;
                    DEBUG_INFO(F("All Triggers Enabled"));
                    // if any gates had the error flag from previous start attempt, clear the flag for this start
                    for(int i = 0; i < NUMBER_OF_GATES; i++) {              
                                if (Gate[i].inError == true) {                                  // if any gates had the error flag from previous start attempt, clear the flag for this start
                                    SetGateLedErrorResolved(i);
                                    sprintf(strbuf2, "Gate %d - Error LED has been reset", i);
                                    DEBUG_VERBOSE(strbuf2);
                                }
                            }
                    break;
                }
                case '0': {
                    GateMove(0);
                    break;
                }
                case '1': {
                    GateMove(1);
                    break;
                }
                case '2': {
                    GateMove(2);
                    break;
                }
                case '3': {
                    GateMove(3);
                    break;
                }
                case '4': {
                    GateMove(4);
                    break;
                }
                case '5': {
                    GateMove(5);
                    break;
                }
                case '6': {
                    GateMove(6);
                    break;
                }
                case '7': {
                    GateMove(7);
                    break;
                }
                case '8': {
                    GateMove(8);
                    break;
                }
                case '9': {
                    //GateMove(9);                                         // Need to or Can implement new function here ######################################
                    if (dispPageInuse == STANDBY) {
                        dispPageInuse = SENSORS;
                        break;
                    }
                    else if (dispPageInuse == SENSORS) {
                        dispPageInuse = DIAGS;
                        break;
                    }
                    else if (dispPageInuse == DIAGS) {
                        dispPageInuse = STANDBY;
                        break;
                    }
                    else {
                        dispPageInuse = STANDBY;
                        break;
                    }
                    break;
                }
                default: {
                    break;
                }
            }
        }
    }
}
// ============================================ Startup =============================================
void initGates()  {
    for (int i = 0; i < NUMBER_OF_GATES; i++)  {
        if (Gate[i].isEnabled)  {
            if (!Gate[i].isRemote) {   
                pwm.setPWM(Gate[i].ServoPin, 0, Gate[i].ServoCLosed);      // Initialize to closed position
            }
            else {
                remoteGateServo = Gate[i].ServoCLosed;
            }
        }
        else    {                                                           // Set Disabled Gate to Position defined in Gate Config Array
            if (Gate[i].disabledPosition)   {
                sprintf(strbuf2, "Gate %d : %s is Disabled- Locking gate to Open Position", i, Gate[i].name );
                DEBUG_INFO(strbuf2);
                if (!Gate[i].isRemote) {  
                    pwm.setPWM(Gate[i].ServoPin, 0, Gate[i].ServoOpen);     // Initialize to Open position
                }
                else {
                    remoteGateServo = Gate[i].ServoOpen;
                }
            }
            else    {
                sprintf(strbuf2, "Gate %d :%s is Disabled- Locking gate to Closed Position", i, Gate[i].name );
                DEBUG_INFO(strbuf2);
                if (!Gate[i].isRemote) {
                    pwm.setPWM(Gate[i].ServoPin, 0, Gate[i].ServoCLosed);   // Initialize to closed position
                }
                else {
                    remoteGateServo = Gate[i].ServoCLosed;
                }
            }
        }
        if (!Gate[i].isRemote) {
            endstops.pinMode(Gate[i].EndstopPin, INPUT_PULLUP);             // configure Endstop input pin
        }
    }
    if (CURRENT_DEBUG_LEVEL >= DEBUG_LEVEL_INFO)  {
        DebugGateState();                                               //temp sanity check to validate the gate positions
        DebugConfigValGateState(9);
    }
    ProcessEndstops(1);                                                     // Call Handler to find the actual initial States and correctly set Leds
    delay(1000);                                                            // Wait for the endstops to settle
    //if(!validateGatesConfiguration(8)) {
    //    AlarmStateGateError(1);
    //}
    //else {
    // ###############################  maybe attempt a longer delay pre-sleep on startup to see if this resolves certian gate inconsistencies 
    GateSleep(1);
    //}                                                                     // Put Gate Servos to sleep until needed to avoid "buzzing" 
}
void initSensors()  {                                                       // Create Sensor Objects for Tool Triggers
    for (int i = 0; i < NUMBER_OF_TOOLS; i++ )  {
        if (Tool[i].isEnabled)  {
            //Sensors[ i ]->begin();
            Tool[ i ].sensor.begin();
            sprintf(strbuf2, "Trigger Service Init. for - %s", Tool[i].name);
            DEBUG_ERROR(strbuf2);
        }
    }
    TriggerPollingCount = 0;
}
void initVsync() {
    receiver.observe(SensorCT);
    receiver.observe(GateEndstop);
    receiver.observe(SensorCNC);
    receiver.observe(RemoteSensorCurrent);
    sender.observe(GateRunning);
    sender.observe(remoteGateServo);
    //sender.observe(GateSleepOn);
}
// ============================================ Display =============================================
void DispPageStandby() {
    lcd.clear();
    lcd.setCursor(5, 0);
    lcd.print(dispStatus[dispStatusMsg]);                                         // print first line as tool ID
    lcd.setCursor(1, 1);
    lcd.print("Success @ ");                                        // need to change this to a boolean result of the last tool start up attempt 
    lcd.print(Tool[lastActiveTool].MaxCurrent);
    lcd.print("A MAX");
    PrintStart(lastActiveTool);
    PrintAllSonarHorizontal();
}
void DispPageRunning() {
    lcd.clear();
    lcd.setCursor(4, 0);
    lcd.print("#");
    lcd.print(activeTool);                                          // print first line as tool ID
    lcd.print(" ");
    lcd.print(Tool[activeTool].name);                               // print first line as tool name
    lcd.setCursor(3, 1);
    lcd.print(dispStatus[dispStatusMsg]);                           // print first line as status msg
    lcd.print(" @ ");
    if (dispStatusMsg == 2) {                                       // this remains static even when status msg changes and related figure changes
    PrintCurrent(activeTool);                                       // i.e. RUnning = CUrrent | Stopping = Timer | Sleeping = Timer
    }
    else if (dispStatusMsg == 3) {
        PrintTimer(ShutdownRemainingTime);
        //PrintTimer(Tool[activeTool].ShutdownTimer);                 // PrintTimerTarget
    }
    else if (dispStatusMsg == 4) {
        PrintTimer(ShutdownSpindownRemainingTime);
        //PrintTimer(MOTORSPINDOWNTIME);
    }
    else if (dispStatusMsg == 5) {
        PrintTimer(ShutdownGateDelayRemainingTime);
        //PrintTimer(ShutdownCloseTimeDelay);
    }
    lcd.setCursor(1, 2);
    lcd.print("# Start Errors - ");
    lcd.print(Tool[activeTool].ErrorCounts);
    PrintAllSonarHorizontal();
} 
void DispPageDiags() {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Achtung! CGEROS  M");
    lcd.setCursor(0, 1);
    lcd.print("vSync");
    lcd.setCursor(8, 1);
    if (DEBUGVARS == 1) {
        lcdDebugVars();
    }  
    lcd.setCursor(0, 2);
    lcd.print("Gate Cfg  ");
    lcdDebugToolConfig(activeTool);
    lcd.setCursor(0, 3);
    lcd.print("Gate State ");
    lcdDebugGateState();
}
void DispPageSensors()  {
    lcd.clear();
    PrintCurrentx4(); 
    lcd.setCursor(11, 1);
    lcd.print(dispStatus[dispStatusMsg]);                           // print first line as status msg
    //    if ((appMode == APP_TOOL_RUNNING) && (Tool[activeTool].hasCurrent)) {                    // this possibly related to if statementin preintcurrent routine  // ***** Just changed this as it was accidentally a bitwise & not a logical &&
            //lcd.setCursor(12, 2);
    //    }
    PrintAllSonarVertical();
    if (DEBUGVARS == 1) {
        lcd.setCursor(9, 1);
        lcdDebugVars();
    } 
}
void lcdDebugVars() {
    lcd.print(remoteSensorCT);              // C
    lcd.print(remoteSensorGPIO);            // G
    lcd.print(remoteGateEndstop);           // E
    //lcd.print(GateEndstop);           // E
    lcd.print(remoteGateRunning);           // R
    //lcd.print(remoteGateSleepOn);           // O
    lcd.print(remoteGateServo);             // S
    lcd.print(RemoteSensorCurrent);      // M
    //lcd.setCursor(8, 1);
    //lcd.print(SensorCT);
    //lcd.print(SensorCNC);
    //lcd.print(GateEndstop);
    //lcd.print(GateRunning);
    //lcd.print(GateSleepOn);
}
void lcdDebugToolConfig(int tool)  {
    for (int i = 0; i < NUMBER_OF_GATES; i++)  {
        if (Tool_Gate_Cfg[tool][i] == 1) {
            lcd.print("O");                     // i.e. O = OPEN >> or "1"
        }
        else  {
            lcd.print("X");                     // i.e. X = CLOSED >> or "0"
        }
    }
}
void lcdDebugGateState()  {
    for (int i = 0; i < NUMBER_OF_GATES; i++)  {
        bool currentState = readEndstop(i);
        if (currentState == 1) {
            lcd.print("O");                     // i.e. O = OPEN >> or "1"
        }
        else  {
            lcd.print("X");                     // i.e. X = CLOSED >> or "0"
        }
    }
}
void PrintCurrent(int toolIndex)  {                                
    //lcd.setCursor(10, 1);
    //if (!remoteSensorGPIO) {                                                // what about other non-current sensing sensors

        lcd.print(Tool[toolIndex].lastCurrent);
        lcd.print("A");
    //}
}
void PrintStart(int toolIndex)  {                                
    lcd.setCursor(3, 2);
    lcd.print("Start @ ");
    lcd.print(Tool[toolIndex].lastStartTTL);
    lcd.print("sec");
}
void PrintAllSonarVertical() {
    lcd.setCursor(11, 2);
    PrintSonar(0);
    lcd.setCursor(11, 3);
    PrintSonar(1);
}
void PrintAllSonarHorizontal() {
    lcd.setCursor(1, 3);
    PrintSonar(0);
    lcd.print("  ");
    PrintSonar(1);
    lcd.print(" FULL");
}
void PrintSonar(int Bin)  {                                
    //lcd.setCursor(9, 3);
    lcd.print(Sonar[Bin].name);
    lcd.print("-");
    //if (Sonar[Bin].PercentFull < 10) {
    //    lcd.print(" ");
    //}
    lcd.print(Sonar[Bin].PercentFull);
    lcd.print("%");
}
void PrintCurrentx4()  {                                                
    int DispRow = 0;
    int DispCol = 0;
    placeHolder = 0;
    for (int i = 0; i < NUMBER_OF_TOOLS; i++ )  {
        if (Tool[i].isEnabled)  {
            if /*((Tool[i].Type == 0) &&*/ (Tool[i].hasCurrent) {//}) {              // ***** Just changed this as it was accidentally a bitwise & not a logical &&
                if (DispRow >= 4) {
                    DispRow = 0; 
                    DispCol = 11;
                }
                else if ((DispRow >= 4) && (DispCol == 11)) {
                    DispRow = 0; 
                    DispCol = 0;
                }
                
              
                lcd.setCursor(DispCol, DispRow);
                //if ((appMode == APP_TOOL_RUNNING) && (DispRow == 0)) {
                //    lcd.print(Tool[activeTool].name);
                //}
                //else {             
                    lcd.print("#");
                    lcd.print(i);
                    lcd.print("-");
                    //if (Tool[i].lastCurrent <= 9)  {
                    //    lcd.print(" ");
                    //}
                    lcd.print(Tool[i].lastCurrent);
                    /*if (placeHolder != 0) {                             // Function to find the single highest Current Reading of the group of tools
                        placeHolder = max(placeHolder, Tool[i].lastCurrent);
                    }
                    else {
                        placeHolder = Tool[i].lastCurrent;
                    }*/
                    lcd.print("a ");
                    if (DispCol == 0) lcd.print("|");
                    DispRow++;
                //}
            }
        }
    }
}
void PrintTimerTarget(int timer) {
    lcd.setCursor(10, 1);
    lcd.print(timer/1000);
}
void PrintTimer(unsigned long timer) {
    timer = timer / 1000;                                          // convert to seconds
    //if (millis() > TimerDispPrevMillis + 500) {
        uint32_t seconds = timer, minutes, hours;
        minutes = seconds / 60;
        seconds %= 60;
        hours = minutes / 60;
        minutes %= 60;
        if (hours > 0) {
            lcd.print(hours);
            lcd.print(":");
         }
        if (minutes < 10)
            lcd.print("0");
        lcd.print(minutes);
        lcd.print(":");
        if (seconds < 10)
            lcd.print("0");
        lcd.print(seconds);
        TimerDispPrevMillis = millis();
    //}
}
// ========================================== Env Variables =========================================
void EnvVarStartProcess() {
    ttlTrackerStart = millis();                                         // start startup process stopwatch
    
    // Moved this to EnvVarStarted
    /*
    for(int i = 0; i < NUMBER_OF_GATES; i++) {              
        if (Gate[i].inError == true) {                                  // if any gates had the error flag from previous start attempt, clear the flag for this start
            SetGateLedErrorResolved(i);
        }
    }
    */
}
void EnvVarStarted(int toolIndex) {                                     // Tool Started
    ttlTrackerRunning = millis();
    Tool[toolIndex].TriggerCounts = 0;  
    unsigned long ttlResult = ttlTrackerRunning - ttlTrackerStart;
    Tool[toolIndex].lastStartTTL = ttlResult / 1000;
    // CAN DELETE THE BELOW SERIAL.PRINT DEBUGGING ONCE THE OUTPUT HAS BEEN VALIDATED AS CORRECT I.E. final number is in the format... 2.34s
    if (CURRENT_DEBUG_LEVEL == DEBUG_LEVEL_VERBOSE)  { 
        Serial.print("Tool Start Millis: ");
        Serial.print(ttlTrackerStart);
        Serial.print(" - Tool STarted Millis: ");
        Serial.print(ttlTrackerRunning);
        Serial.print(" = millis -");
        Serial.print(ttlResult);
        Serial.print(" - seconds - ");
        Serial.print(Tool[toolIndex].lastStartTTL);
    }
    Tool[toolIndex].isRunning = true;
    if ((Tool[toolIndex].isRunning) && (Tool[toolIndex].Type == 3)) {
        remoteGateRunning = 1;
    }
    dispPageInuse = RUNNING;
    SpindownTimerStart = 0;
    activeTool = toolIndex;
    sensorTriggered = true;
    // Cannot use activeTool = 0 as 0 is a valid tool #    change to 99
    if ((lastActiveTool != 99) & (lastActiveToolStopTime != 0)) {                   // if last tool used was the same tool and that tool was stopped less than 5 minutes ago, then it is assumed that the tool is being used again and SubsequentToolUse is set to 1
        if ((lastActiveTool == activeTool) && (millis() < lastActiveToolStopTime + lastActiveToolStopDelay)) {              // ***** Just changed this as it was accidentally a bitwise & not a logical &&
            SubsequentToolUse = 1;
        }
    }
    for(int i = 0; i < NUMBER_OF_GATES; i++) {              
        if (Gate[i].inError == true) {                                  // if any gates had the error flag from previous start attempt, clear the flag for this start
            SetGateLedErrorResolved(i);
        }
    }
}
void EnvVarUpdate() {                                                   // Tool Running Env Variables
    
}
void EnvVarStopProcess() {                                                // Tool Stopping
    StopTimerStart = millis();                                         // Start Shutdown Timer
    sensorTriggered = false;
    SpindownTimerStart = 0;
    //PrintTimerTarget(Tool[toolIndex].ShutdownTimer);
    appMode = APP_TOOL_ENDING;
}
void EnvVarStopped(int toolIndex) {                                        // Tool Stopping
    endingMode = SHUTDOWN_SPINDOWN;
    SpindownTimerStart = millis();                                      // Start Spindown Timer
    dispStatusMsg = 4;                                                  // Update Display Status
    // PrintTimerTarget(MOTORSPINDOWNTIME);                             // THis should now be called directly via the Display FUnctions
    sensorTriggered = false;
    remoteGateRunning = 0;
    Tool[toolIndex].isRunning = false;
    Tool[toolIndex].lastCurrent = 0;
    Tool[toolIndex].ErrorCounts = 0;                                     // assumes this tool execution was successfull due to needing to be stopped, ensures clear state for next start
    lastActiveTool = toolIndex;
    lastActiveToolStopTime = StopTimerStart;
    // Cannot use activeTool = 0 as 0 is a valid tool #    change to 99
    activeTool = 99;
}
void EnvVarReset() {                                                    // Reset Variables in readiness for next activation
    dispPageInuse = STANDBY;
    dispStatusMsg = 0;                                      // "StandBy" - Update Display Status
    endingMode = SHUTDOWN_DELAY;                            // Reset Ending Mode for next shutdown sequence
    ttlTrackerStart = 0;
    ttlTrackerRunning = 0;
}
// ========================================= Tool Operations ========================================
void ProcessSensors()  {
    if (sensorTriggered)   {                                              // True if extraction is runnning and was triggered via a sensor
        ProcessSensorsToolRunning();                
    }
    else if (appMode != APP_TOOL_RUNNING)  {                              // If Dustie is not running loop over the sensors to check for triggers
        ProcessSensorsToolsIdle();
    }
}
void ProcessSensorsToolRunning()  {                                                // Triggers to Start/stop Tools with Current Sensors based on Threshold values
        if (Tool[activeTool].Type != 3) {
            Tool[activeTool].lastCurrent = Tool[activeTool].sensor.GetCurrent();
        }
        else {
            Tool[activeTool].lastCurrent = RemoteSensorCurrent;
        }

        if (Tool[activeTool].lastCurrent > Tool[activeTool].MaxCurrent) {
            Tool[activeTool].MaxCurrent = Tool[activeTool].lastCurrent;
        }
        sprintf(strbuf2, "Triggered Sensor current was %famps @ last reading", Tool[activeTool].lastCurrent );
        DEBUG_INFO(strbuf2);
        if (Tool[activeTool].lastCurrent <= Tool[activeTool].threshold)  {  //if tool current has dropped below threshold, run stop procedure
            Tool[activeTool].TriggerCounts++;
            if (Tool[activeTool].TriggerCounts >= 4)  {
                sprintf(strbuf2, "Stopping Extraction for - %s - Sensor Threshold No Longer Exceeded @ %f amps", 
                    Tool[activeTool].name, 
                    Tool[activeTool].lastCurrent);
                DEBUG_INFO(strbuf2);
                StopExtraction_RequestShutdown(activeTool);
            }
        }
        else {
            Tool[activeTool].TriggerCounts = 0;                                                               // Reset count if below threshold
        }
}
void ProcessSensorsToolsIdle() {
    //}
    //else if (appMode != APP_TOOL_RUNNING)  {                              // If Dustie is not running loop over the sensors to check for triggers
        for (int i = 0; i < NUMBER_OF_TOOLS; i++)  {
            Tool[i].lastCurrent = Tool[i].sensor.GetCurrent();
            if (Tool[i].isEnabled) { //&& (!Tool[i].isTempTriggerDisabled)) {          // was || or between 2 conditions, should have been && and 
                if (CURRENT_DEBUG_LEVEL == DEBUG_LEVEL_VERBOSE)  { 
                    Serial.print(Tool[i].name);
                    Serial.print(":");
                    Serial.print(Tool[i].lastCurrent);
                    Serial.print(",");
                }
                if (Tool[i].sensor.GetCurrent() >= (Tool[i].threshold))  { // Check if Trigger should be fired-tool current threshold being exceeded
                    Tool[i].TriggerCounts++;
                    if (Tool[i].TriggerCounts >= 3)  {
                        sprintf(strbuf2, "%s - Threshold Triggered @ %f amps - exceeded %d times - Starting Dust Extraction", 
                            Tool[i].name, 
                            Tool[i].lastCurrent, 
                            Tool[i].TriggerCounts);
                        DEBUG_INFO(strbuf2);
                        StartExtractionRequestStart(i);
                        break;                                             // Exit the loop once a sensor is triggered
                    }
                }
                else   {
                    Tool[i].TriggerCounts = 0;                                                               // Reset count if below threshold
                }
            }
            else {
                if (CURRENT_DEBUG_LEVEL == DEBUG_LEVEL_VERBOSE)  { 
                    Serial.print(Tool[i].name);
                    Serial.print(":Disabled,");
                }
            }
        }
        if (CURRENT_DEBUG_LEVEL == DEBUG_LEVEL_VERBOSE)  { 
            Serial.println("Variable_2:10");
        }
    //}
}
void TriggerDisable(int toolIndex) {
    Tool[toolIndex].isEnabled = false;
    sprintf(strbuf2, "Autorun Trigger has been disabled for %s, Press * to re-enable", Tool[toolIndex].name);
    DEBUG_ERROR(strbuf2);
}
void TriggerEnable(int toolIndex) {
    if (!Tool[toolIndex].isEnabled) {
        Tool[toolIndex].isEnabled = true;
        sprintf(strbuf2, "Paused Trigger for %s has been re-enabled", Tool[toolIndex].name);
        DEBUG_INFO(strbuf2);
        // SHould this be included in resetting a previous Failed Trigger, it would assume you have resolved whatever wsa causing the process to fail and you want to attempt a clean start
    }
}
void StartExtractionMotor() {
    DEBUG_INFO(F("Powering on Extractor Motor"));
    digitalWrite(RELAY_PIN, HIGH);                                          // Turn on the relay
    keypad.pin_write(EXTRACTOR_POWER_LED, HIGH);                                         // keypad.pin_write(EXTRACTOR_POWER_LED, HIGH);
    extractorRunning = true;
    AlarmOk (1);
    #if defined(ARDUINO_UNOR4_WIFI)                                         // Uno R4 matrix led spinning Fan
        matrix.loadSequence(fan); 
        matrix.play(true);                                                  // Play the animation in a loop
    #endif
}
bool StartExtractionValidate(int toolIndex)  {
    if ((toolIndex < 0 ) || (toolIndex >= NUMBER_OF_TOOLS)) {               //this was updated to || rather than a single
        DEBUG_ERROR(F("Invalid tool index"));
        return false;
    }
    DEBUG_VERBOSE(F("Tool index validated, Checking gate configurations..."));
    // should  the result from ActivateGatesForTool be sufficient instead of validating again....
    if(validateGatesConfiguration(toolIndex)){
        StartExtractionMotor();
        appMode = APP_TOOL_RUNNING;
        EnvVarStarted(toolIndex);
        return true;
    }
    else {
        DEBUG_INFO(F("Gate Config doesnt match Endstop States"));
        return false;
    }
}
void StartExtractionRequestStart(int toolIndex) {
    EnvVarStartProcess();
    GateSleep(0);
    ActivateGatesForTool(toolIndex);
    if (!StartExtractionValidate(toolIndex)) {
        AlarmStateGateError(2);
        // ###########################################################################################
        // Need to be self reflective when debugging/Diagnosing a Failed Tool Start, take note of what
        // *************PARTICULAR DATAPOINTS are the ones that PROVIDE THE VITAL CLUE *************** 
        // or provide a critical element in making up the overall picture of "what the F happened...."
        //
        //         Then use those datapoints to identify what should be displayed on the lcd
        // ###########################################################################################
        if (Tool[toolIndex].ErrorCounts >= START_ERROR_RETRYS) {
            DEBUG_ERROR(F("Exceeded Number of unsuccessfull Tool startup Attempts"));
            TriggerDisable(toolIndex);
        }
        ++Tool[toolIndex].ErrorCounts;
        ttlTrackerStart = 0;  
        appMode = APP_NORMAL_MODE;
    }
}
void StopExtractionMotor()  {
    DEBUG_INFO(F("Powering off Extractor Motor"));
    digitalWrite(RELAY_PIN, LOW);                       // Turn off the relay
    keypad.pin_write(EXTRACTOR_POWER_LED, LOW);                                          // keypad.pin_write(EXTRACTOR_POWER_LED, LOW);
    extractorRunning = false;
    AlarmOk (2);
    #if defined(ARDUINO_UNOR4_WIFI)
        matrix.play(false);                             // Stop the animation in a loop
    #endif
}
void StopExtraction_GatesClose() {
    dispStatusMsg = 6;
    ActivateGatesForTool(8);
    /*if(!validateGatesConfiguration(9)) {                                // does this ever return correctly or is it designed to fail
        AlarmStateGateError(1);
    }
    else {
        DEBUG_INFO("Gate Validation Successful");
    }*/
    delay(GateDelay);
    GateSleep(1);
}
void StopExtraction_RequestShutdown(int toolIndex) {
    sprintf(strbuf2, "Extractor will shutdown after %l Seconds", Tool[toolIndex].ShutdownTimer);
    DEBUG_INFO(strbuf2);
    EnvVarStopProcess();
}
void ActivateGatesForTool(int toolIndex) {
    if (CURRENT_DEBUG_LEVEL == DEBUG_LEVEL_INFO) {
        Serial.println("------------------- ActivateGatesForTool Function --------------------");
        DebugGateState();
        DebugConfigValGateState(toolIndex);
    }
    
    bool configMatch = false;
    int RetryAttempt = 0;
    sprintf(strbuf2, "Activating Gate Configuration %d", toolIndex);
    DEBUG_INFO(strbuf2);
    do {
        configMatch = true;  // Assume success until proven otherwise
        sprintf(strbuf2, "Gate Configuration has been attempted %d times", RetryAttempt);
        DEBUG_INFO(strbuf2);
        // First pass: Move all gates that need moving
        for (int i = 0; i < NUMBER_OF_GATES; i++) {
            if (!Gate[i].isEnabled) continue;
            bool shouldBeOpen = Tool_Gate_Cfg[toolIndex][i] == 1;
            bool isOpen = readEndstop(i) == 1;
            sprintf(strbuf2, "Gate #%d %s - Current State %s, Required Servo Pos. >> %d",
                i, 
                Gate[i].name,  
                isOpen ? "OPEN" : "CLOSED",
                shouldBeOpen ? Gate[i].ServoOpen : Gate[i].ServoCLosed
                );
            DEBUG_INFO(strbuf2);
            if (shouldBeOpen != isOpen) {
                if (!Gate[i].isRemote) {
                    pwm.setPWM(Gate[i].ServoPin, 0, shouldBeOpen ? Gate[i].ServoOpen : Gate[i].ServoCLosed);
                } else {
                    remoteGateServo = shouldBeOpen ? Gate[i].ServoOpen : Gate[i].ServoCLosed;
                    delay(GateDelay * 2); // Give the remote gate extra time to recieve and validate the command
                }
                configMatch = false;
            }
        }
        //
        // Need to analyze the logic here.... reviewing actuall failures, through the retry's are the gates really retryed effectively, is this just false bullshit as generally if it errors early on it doesnt recover
        // i.e. through each configurationattempt, I should see the debug lines from above for each of the problematic gates.
        //
        delay(GateDelay);
        if (!validateGatesConfiguration(toolIndex)) {
            configMatch = false;
        }
        else { 
            DEBUG_INFO("Gate Validation Successful");
        }
        ++RetryAttempt;
        // Give gates time to move
        //GateDelay = GateDelay * 2; // Double the delay for each retry
        if (RetryAttempt >= GATERETRYS) {
            DEBUG_ERROR(F("Exceeded Number of Gate Configuration Attempts - CONFIG FAILED"));
            TriggerDisable(toolIndex);
            //f = GATERETRYDELAY; // Reset the delay for the next attempt
            dispPageInuse = DIAGS;
            break;
        }
        delay(GateDelay * 2);
    } while (!configMatch);
}

bool validateGatesConfiguration(int toolIndex) {                        //Compares the Physical Gate's Position's to a config list
    
        // ###########################################################################################
        // Need to be self reflective when debugging/Diagnosing a Failed Tool Start, take note of what
        // *************PARTICULAR DATAPOINTS are the ones that PROVIDE THE VITAL CLUE *************** 
        // or provide a critical element in making up the overall picture of "what the F happened...."
        //
        //         Then use those datapoints to identify what should be displayed on the lcd
        //  ALso need to identify if (ever) after retrying "X" no of times, if the states do infact manage to 
        //  change after the first attempt, i.e. are the retries in vain, or are more needed or less
        // ###########################################################################################

    bool configValid = true;
    lcd.setCursor(9, 1);
    lcd.print("     ");      // GateErr-
    for(int i = 0; i < NUMBER_OF_GATES; i++) {
        if (Gate[i].isEnabled) {
            bool expected = Tool_Gate_Cfg[toolIndex][i] == 1;
            bool actual = readEndstop(i) == 1;
            if(actual != expected) {        
                configValid = false;
                sprintf(strbuf2, "-------------- validateGatesConfiguration Failed GATE #%d --------------", i);
                DEBUG_ERROR(strbuf2);                                   // Gate Config doesnt match Endstop States
                lcd.print(i);
                lcd.print(",");
                SetGateLedtoError(i);
            }
            else {
            } 
            gateStates[i] = actual;                                     // Update state cache
        }
    }
    return configValid;
}
// ========================================== Gate Operations =======================================
void GateSleep (bool sleep){
    //if (SERVO_OUTPUT_SLEEP == 1) {
        if (sleep) {
            delay(2000);
            digitalWrite(SERVOOUTPUTENABLE, HIGH);                            // HIGH Disables all Servo Outputs
            //remoteGateSleepOn = 1;
            dispStatusMsg = 5;  
        }
        else {
            digitalWrite(SERVOOUTPUTENABLE, LOW);                             // LOW Enables all Servo Outputs - 
            //if (Tool[toolIndex].Type == 3) {
            //remoteGateSleepOn = 0;
            //}
            dispStatusMsg = 10;
            delay(250);
        }
    //}
}
void ProcessEndstops(bool init) {
    DEBUG_INFO("Endstop handler called");
    for (int i = 0; i < NUMBER_OF_GATES; i++) {
        if (Gate[i].isEnabled)  {
            bool currentState = readEndstop(i);                          // ### Endstop NC/NO Fix   
            if ((currentState != gateStates[i]) || (init == 1)) {                                                      // ################ just changed the init = 1 to == 22/3/25 ***** Just changed this as it was accidentally a bitwise | not a logical ||
                SetGateLed(i, currentState);
                if (currentState == 1) {            
                    sprintf(strbuf2, "Gate %d : %s - is now                      **** OPEN GATE ****", i, Gate[i].name );
                    DEBUG_INFO(strbuf2);
                    gateStates[i] = true;
                } else {
                    sprintf(strbuf2, "Gate %d : %s - is now                      **** CLOSED GATE ****", i, Gate[i].name );
                    DEBUG_INFO(strbuf2);
                    gateStates[i] = false;
                }
            }
        }
        else  {
            pixels.setPixelColor(Gate[i].ledIndex, cyan);                   // cyan
            pixels.setPixelColor(Gate[i].ledIndex2, cyan);                  // cyan
        }
    }
    pixels.show();
}
bool readEndstop(int gate) { 
    bool rawState;
    if (Gate[gate].isRemote) {
        rawState = !remoteGateEndstop;
    }
    else {
        rawState = endstops.digitalRead(Gate[gate].EndstopPin);
        if (Gate[gate].activeLow) { 
            rawState = !rawState;
        }
    }
    return rawState; 
}
void SetGateLed (int gate, bool position) {
    if (position == 1) {                                                  // Gate is Open
        //if (Gate[gate].isYgate) { 
        //    pixels.setPixelColor(Gate[gate].ledIndex, red);               // green
        //    pixels.setPixelColor(Gate[gate].ledIndex2, green);            // red
        //} else {
            pixels.setPixelColor(Gate[gate].ledIndex, green);             // green
            pixels.setPixelColor(Gate[gate].ledIndex2, green);            // green
        //}
    }
    else {                                                                // Gate is Closed   
        //if (Gate[gate].isYgate ) {                                         
        //    pixels.setPixelColor(Gate[gate].ledIndex, green);              // red
        //    pixels.setPixelColor(Gate[gate].ledIndex2, red);               // Green
        //} else {
            pixels.setPixelColor(Gate[gate].ledIndex, red);                // red
            pixels.setPixelColor(Gate[gate].ledIndex2, red);               // red
        //}
    }
}
void SetGateLedtoError(int gate) {
    Gate[gate].inError = true;
    //Gate[gate].PreErrLed1 = pixels.getPixelColor(Gate[gate].ledIndex);
    //Gate[gate].PreErrLed2 = pixels.getPixelColor(Gate[gate].ledIndex2);
}
void SetGateLedErrorResolved(int gate) {
    Gate[gate].inError = false;
    //pixels.setPixelColor(Gate[gate].ledIndex, Gate[gate].PreErrLed1);
    //pixels.setPixelColor(Gate[gate].ledIndex2, Gate[gate].PreErrLed2);
    SetGateLed(gate,readEndstop(gate));
    pixels.show();
}
void DebugGateState()  {
    Serial.println("Gate State");
    Serial.print("Gate #  ");
    for (int i = 0; i < NUMBER_OF_GATES; i++)  {
        Serial.print("   ");
        Serial.print(i);
        Serial.print(", ");
    }
    Serial.println(" ");  
    Serial.print("DigRead ");
    for (int i = 0; i < NUMBER_OF_GATES; i++)  {
        int gateRead = endstops.digitalRead(Gate[i].EndstopPin);
        if (gateRead == HIGH) {
            Serial.print("HIGH");
        }
        else  {
            Serial.print(" LOW");
        }
        Serial.print(", ");
    }
    Serial.println(" ");  
    Serial.print("EndRead ");
    for (int i = 0; i < NUMBER_OF_GATES; i++)  {
        int gateRead = readEndstop(i);
        if (gateRead == HIGH) {
            Serial.print("HIGH");
        }
        else  {
            Serial.print(" LOW");
        }
        Serial.print(", ");
    }
    Serial.println(" ");  
    Serial.println(" ");  
}
void DebugConfigValGateState(int toolIndex) {
    Serial.print("EndRead ");
    for (int i = 0; i < NUMBER_OF_GATES; i++)  {
        int gateRead = readEndstop(i);
        if (gateRead == HIGH) {
            Serial.print("   1");
        }
        else  {
            Serial.print("   0");
        }
        Serial.print(", ");
    }
    Serial.println(" ");  
    Serial.println("Expected Config");
    Serial.print("Gate #  ");
    for (int i = 0; i < NUMBER_OF_GATES; i++)  {
        int gateRead = Tool_Gate_Cfg[toolIndex][i];;
        if (gateRead == 1) {
            Serial.print("   1");
        }
        else  {
            Serial.print("   0");
        }
        Serial.print(", ");
    }
    Serial.println(" ");

    
}
void GateMove(int gate) {
    if (gate >= NUMBER_OF_GATES) return;
    if (!Gate[gate].isEnabled) return;
    dispStatusMsg = 9;
    sprintf(strbuf2, "Gate %d: %s requested to manually move", gate, Gate[gate].name);
    DEBUG_INFO(strbuf2);
    lcd.setCursor(18, 0);
    lcd.print(" ");
    lcd.print(gate);
    bool isOpen = readEndstop(gate) == 1;
    sprintf(strbuf2, "Gate's position is currently : %s", isOpen ? "OPEN" : "CLOSED");
    DEBUG_INFO(strbuf2);
    GateSleep(0);
    if (isOpen) {
        if (!Gate[gate].isRemote) {
            pwm.setPWM(Gate[gate].ServoPin, 0, Gate[gate].ServoCLosed);
            sprintf(strbuf2, "Close Gate executed >> Servo Position: %d", Gate[gate].ServoCLosed);
            DEBUG_INFO(strbuf2);
        } 
        else {
            remoteGateServo = Gate[gate].ServoCLosed;
            sprintf(strbuf2, "Close Remote Gate executed >> Servo Position: %d", Gate[gate].ServoCLosed);
            DEBUG_INFO(strbuf2);
        }
    }
    else {
        if (!Gate[gate].isRemote) {
            pwm.setPWM(Gate[gate].ServoPin, 0, Gate[gate].ServoOpen);
            sprintf(strbuf2, "Open Gate executed >> Servo Position: %d", Gate[gate].ServoOpen);
            DEBUG_INFO(strbuf2);
        } 
        else {
            remoteGateServo = Gate[gate].ServoOpen;
            sprintf(strbuf2, "Open Remote Gate executed >> Servo Position: %d", Gate[gate].ServoOpen);
            DEBUG_INFO(strbuf2);
        }
    }
    GateSleep(1);
}
void ProcessBinSonar(int BinNum) {
    float duration; 
    digitalWrite(Sonar[BinNum].TrigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(Sonar[BinNum].TrigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(Sonar[BinNum].TrigPin, LOW);

    duration = pulseIn(Sonar[BinNum].EchoPin, HIGH);
    Sonar[BinNum].Distance = duration * 0.034 / 2;  // cm
    sprintf(strbuf2, "The %s bin Distance: %f cm", Sonar[BinNum].name, Sonar[BinNum].Distance);
    DEBUG_INFO(strbuf2);
    Sonar[BinNum].PercentFull = (Sonar[BinNum].Distance / Sonar[BinNum].EmptyDistance) * 100;
    // Need to measure empty depth of Bin, and then set that figure as a constant to compare this result with. a % can then be calculated
    sprintf(strbuf2, "The %s bin is currently - %d percent full", Sonar[BinNum].name, Sonar[BinNum].PercentFull);
    DEBUG_INFO(strbuf2);
}
void AlarmStateGateError(int repeat) {
    dispStatusMsg = 1;
    DEBUG_INFO("Alarm State - Gate Error");
    for (int i = 0; i < repeat; i++) {
        digitalWrite(ALARM_PIN, HIGH);
        delay(1000);   
        digitalWrite(ALARM_PIN, LOW);
        tone(ALARM_PIN, 440, 1000); // A4
        tone(ALARM_PIN, 494, 1000); // B4
        tone(ALARM_PIN, 523, 1000); // C4
        tone(ALARM_PIN, 587, 1000); // D4
        tone(ALARM_PIN, 659, 1000); // E4
        tone(ALARM_PIN, 698, 1000); // F4
        tone(ALARM_PIN, 784, 1000); // G4
        noTone(ALARM_PIN); 
        // Alarm buzzer or something here
    }
}
void AlarmOk (int repeat) {
    for (int i = 0; i < repeat; i++) {
        if (i >= 1) {
            delay(250);
        }
        tone(ALARM_PIN, 440, 1000);
        noTone(ALARM_PIN); 
        digitalWrite(ALARM_PIN, HIGH);
        delay(250); 
        digitalWrite(ALARM_PIN, LOW);
    } 
} 
void rainbow(int wait) {
    for(long firstPixelHue = 0; firstPixelHue < 5*65536; firstPixelHue += 256) {
        pixels.rainbow(firstPixelHue);
        pixels.show(); // Update pixels with new contents
        delay(wait);  // Pause for a moment
    }
}
what the fuck
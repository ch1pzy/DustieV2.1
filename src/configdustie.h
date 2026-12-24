#ifndef CONFIGDUSTIE_H_
#define CONFIGDUSTIE_H_

#include <Arduino.h>
#include "CurrentSensor.h"  // Move this include BEFORE any structs that use CurrentSensor

// Create different debug levels
#define DEBUG_LEVEL_NONE 0
#define DEBUG_LEVEL_ERROR 1
#define DEBUG_LEVEL_INFO 2
#define DEBUG_LEVEL_VERBOSE 3

//#define CURRENT_DEBUG_LEVEL DEBUG_LEVEL_NONE
//#define CURRENT_DEBUG_LEVEL DEBUG_LEVEL_ERROR
#define CURRENT_DEBUG_LEVEL DEBUG_LEVEL_INFO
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

#define KEYPAD_I2C_ADDR             0x21
#define BUTTONS_I2C_ADDR            0x20
#define ENDSTOPS_I2C_ADDR           0x22
#define LCD_I2C_ADDR                0x24
#define PWM_I2C_ADDR                0x40
#define ADS_I2C_ADDRESS             0x48

#define DEBUGVARS                   0
#define SERVO_OUTPUT_SLEEP          1
#define LCD_ROWS                    4
#define LCD_COLS                    20
#define SERVO_FREQ                  50                // Analog servos run at ~50 Hz updates
#define EXTRACTOR_100MM 1
#define EXTRACTOR_40MM  2

// ---> SELECT THE ACTIVE EXTRACTOR HERE <---
#define ACTIVE_EXTRACTOR EXTRACTOR_100MM

#if ACTIVE_EXTRACTOR == EXTRACTOR_100MM
    #define NUMBER_OF_TOOLS             3
    #define NUMBER_OF_GATES             4  // X-Room, TableSaw, Split, Router (adjust as needed)
#elif ACTIVE_EXTRACTOR == EXTRACTOR_40MM
    #define NUMBER_OF_TOOLS             5
    #define NUMBER_OF_GATES             5  // BanSawVac, 35mmDfnc, MitreSaw, Drill, DiscSand
#else
    #define NUMBER_OF_TOOLS             8
    #define NUMBER_OF_GATES             9
#endif

#define NUM_PIXELS                  24                // Total number of Neopixel LEDs needed
#define NEOPIXEL_BRIGHTNESS         50                // Adjust brightness (0-255)        // 50

#define NEOPIXEL_PIN                4                 // digital pin
#define ARDUINO_IRQ                 3
#define ARDUINO_ENDSTOP_IRQ         2
#define ALARM_PIN                   8
#define RELAY_PIN                   7                   // was 8
#define CYC_TRIG_PIN                10
#define CYC_ECHO_PIN                9
#define VAC_TRIG_PIN                11
#define VAC_ECHO_PIN                12
#define SERVOOUTPUTENABLE           13   
   
#define EXTRACTOR_POWER_LED         15
#define EXTRACTOR_ESTOP_PIN         14


// 0,1,2,-,4,5,6,-,8,-,10,-,-,-
// -,-,-,-,-,-,-,7,8,9,10,11,12,13   //remove alarm.... pin 10 freed

// DIGITAL / ANALOG PINS IN USE BUT ASSIGNED ELSEWHERE

// Trigger      CNC                 Remote Arduino Nano
// Trigger      HandSand            6
// Trigger      Bandsaw             5    --- relaySensor
// Trigger      TableSaw            Remote Arduino Nano
// Sonar        Cyclone Echo        9
// Sonar        Cyclone Trig        10
// Sonar        Vac Trig            11
// Sonar        Vac Echo            12
// Trigger      MitreSaw            A3
// Trigger      Sander              A2
// Trigger      Drill               A1
// Trigger      Router              A0

#endif

/*

  [display_glyph fan1]
data:
  ................
  ................
  ....***.........
  ...****....**...
  ...****...****..
  ....***..*****..
  .....*....****..
  .......**.......
  .......**.......
  ..****....*.....
  ..*****..***....
  ..****...****...
  ...**....****...
  .........***....
  ................
  ................

[display_glyph fan2]
data:
  ................
  ................
  .......****.....
  .......****.....
  .......***......
  ..**...**.......
  ..***...........
  ..****.**.****..
  ..****.**.****..
  ...........***..
  .......**...**..
  ......***.......
  .....****.......
  .....****.......
  ................
  ................

*/
# Dustie Workshop Automation - AI Coding Guidelines

## Architecture Overview
This is an Arduino-based dust extraction automation system for woodworking shops. The main controller (`Dustie-Basic.ino`) manages servo-controlled gates that open/close based on current sensors detecting tool usage. Remote sensor units (`Sawie/Sawie.ino`) extend sensing capabilities via VSync communication.

**Key Components:**
- **Main Controller**: Keypad input, LCD display, PWM servo control, current monitoring, gate endstops
- **Remote Sensors**: Additional GPIO/current sensors communicating via VSync
- **Configuration**: EEPROM-stored settings for tools, gates, thresholds (`configdustie.h`)

**Data Flow**: Sensors → Interrupt/State changes → Servo actuation → LCD feedback

## Development Workflow
- **Build/Upload**: Use Arduino IDE with Uno R4 WiFi board. Compile with debug level set in `configdustie.h`
- **Debugging**: Serial output at 19200 baud. Use debug macros (`DEBUG_INFO`, `DEBUG_VERBOSE`) instead of `Serial.print`
- **Configuration**: Settings stored in EEPROM; modify via LCD menu or direct code changes
- **Testing**: Manual testing only - power cycle, trigger sensors, verify gate movement

## Code Patterns & Conventions
- **Debug Logging**: Use `DEBUG_PRINT` macros with levels (NONE/ERROR/INFO/VERBOSE). Set `CURRENT_DEBUG_LEVEL` in `configdustie.h`
- **Pin Assignments**: Defined in `configdustie.h` - never hardcode pins
- **I2C Addresses**: Centralized in `configdustie.h` (LCD: 0x24, PWM: 0x40, etc.)
- **Interrupt Handling**: Debounce with timestamps (e.g., `ENDSTOP_INTERRUPT_DEBOUNCE_MS = 5ms`)
- **State Machines**: Use enums for app modes (`APP_NORMAL_MODE`, `APP_TOOL_RUNNING`)
- **Sensor Calibration**: Use `CurrentSensor` class with type-specific calibration values
- **VSync Communication**: `ValueSender<ValueReceiver>` for inter-Arduino data sync

**Examples:**
- Add new tool sensor: Define in tool array, assign ADC pin in `configdustie.h`, implement threshold logic in `ProcessCTsensor()`
- Modify LCD display: Update `DispState()` function, use 4x20 layout with status messages
- Add gate: Increment `NUMBER_OF_GATES`, add endstop pin, implement servo positioning

## Dependencies & Integration
- **Libraries**: Adafruit_PWMServoDriver, LCD_I2C, EmonLib, VSync, Keypad_MC17
- **Hardware**: I2C bus for peripherals, analog pins for current sensors, interrupts for endstops
- **Cross-Component**: Main ↔ Remote via VSync; use `boolTOint()`/`IntTObool()` for type conversion
 
Follow `.cursorrules` for C++ style. Reference `ToDO-Brainstorm.txt` for planned features.</content>
<parameter name="filePath">c:\Users\ch1pz\OneDrive\Documents\Arduino\Dustie-Basic\.github\copilot-instructions.md
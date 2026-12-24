
MAIN PROGRAM FLOW:
1. INITIALIZATION
   - Setup hardware (I2C, Serial, PWM, GPIO)
   - Initialize LED strips
   - Initialize gates to default positions
   - Initialize current sensors
   - Setup communication with remote Arduino (VSync)
   - Configure interrupts for endstops

2. MAIN LOOP
   - Check keypad input
   - Handle E-stop button
   - Sync remote Arduino communication
   - Update display
   - Check dust bin levels (Sonar)
   - Process endstop changes
   - Monitor tool sensors (if enabled)
   - Handle state machine for dust extraction

3. STATE MACHINE MODES
   APP_NORMAL_MODE: System idle, monitoring for tool activation
   APP_TOOL_RUNNING: Tool active, extraction running
   APP_TOOL_ENDING: Tool stopped, handling shutdown sequence
   └── Sub-states (EndingMode):
       - SHUTDOWN_DELAY: Delay before turning off extractor
       - SHUTDOWN_SPINDOWN: Motor spindown period
       - SHUTDOWN_GATE_RESET: Closing gates
       - SHUTDOWN_GATE_DELAY: Delayed gate closing for consecutive use
KEY DATA FLOWS:
SENSOR INPUTS:
1. Current Sensors (Per Tool)
   IN: Raw current reading from sensor
   PROCESSING: 
   - Compare against tool threshold
   - Debounce/validation (3 readings above threshold)
   OUT: Tool activation trigger

2. Endstop Sensors (Per Gate)
   IN: Digital signal from endstop
   PROCESSING:
   - Debounce (5ms)
   - Invert if activeLow
   OUT: Gate position state

3. Sonar Sensors (Dust Bins)
   IN: Echo time measurement
   PROCESSING:
   - Convert to distance
   - Calculate fill percentage
   OUT: Bin fill level percentage

4. Remote Arduino Communication
   IN: 
   - remoteSensorCT (bool)
   - remoteSensorGPIO (bool)
   - remoteGateEndstop (bool)
   - RemoteSensorMaxcurrent (int)
   OUT:
   - remoteGateRunning (bool)
   - remoteGateServo (int)
   - remoteGateSleepOn (bool)

CONTROL OUTPUTS:
1. Gate Control
   IN: Tool configuration array
   PROCESSING:
   - Validate configuration
   - Move servos
   - Verify positions
   OUT: 
   - PWM signals to servos
   - LED status indicators

2. Extraction Control
   IN: 
   - Tool activation trigger
   - E-stop button state
   OUT:
   - Relay control
   - Status LED
   - Alarm signals

3. Display Output
   IN: 
   - Current system state
   - Active tool data
   - Timer values
   - Error conditions
   OUT:
   - LCD display updates
   - LED matrix animations
   - NeoPixel status indicators
KEY DATA STRUCTURES:
CONFIGURATION STRUCTURES:
1. Tool Configuration (ToolConfig)
   - Sensor parameters
   - Thresholds
   - Timing values
   - Current measurements
   - Operating state

2. Gate Configuration (GateConfig)
   - Physical parameters
   - Servo positions
   - LED indicators
   - Endstop configuration
   - Error states

3. Bin Configuration (BinConfig)
   - Sonar parameters
   - Fill levels
   - Status

STATE TRACKING:
1. Runtime States
   - appMode: Overall system state
   - EndingMode: Shutdown sequence state
   - gateStates[]: Current gate positions
   - Tool[].isRunning: Active tool status
   - ExtractorRunning: Motor state

2. Timing Variables
   - Various millisecond timestamps for:
     * Debounce timing
     * Delays
     * Timeouts
     * Display updates
ERROR DETECTION AND HANDLING:
1. Gate Errors
   IN: 
   - Expected vs actual gate positions
   - Endstop readings
   PROCESSING:
   - Multiple retry attempts
   - Error indication
   OUT:
   - Visual indicators (LEDs)
   - Alarm signals
   - Display messages

2. Tool Errors
   IN:
   - Current readings
   - Configuration validation
   PROCESSING:
   - Threshold comparison
   - State validation
   OUT:
   - System state changes
   - User notifications

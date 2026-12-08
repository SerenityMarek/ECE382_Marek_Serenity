#include <stdint.h>
#include <stdbool.h>
#include "msp.h"
#include "../inc/Clock.h"
#include "../inc/CortexM.h"

// lab 16 below vvv

#include "../inc/LaunchPad.h"
#include "../inc/Motor.h"
#include "../inc/Nokia5110.h"
#include "../inc/Tachometer.h"
#include "../inc/TimerA2.h"
#include "../inc/TA3InputCapture.h"
#include "../inc/Bump.h"
#include "../inc/UART0.h"


// Macro to constrain a value within a given range [MIN, MAX]
// If X < MIN, X is set to MIN.
// If X > MAX, X is set to MAX.
// Example:
// x = MINMAX(0, 100, x);  // x will be between 0 and 100.
#define MINMAX(Min, Max, X) ((X) < (Min) ? (Min) : ( (X) > (Max)? (Max) : (X) ) )

// variables to average tachometer readings
#define TACHBUFF_SIZE 10
uint16_t LeftTachoPeriod[TACHBUFF_SIZE];
uint16_t RightTachoPeriod[TACHBUFF_SIZE];

bool IsCollectionDone = false;

#define FOWARD_PWMCYCLE     450
#define BACKWARD_PWMCYCLE   250
#define TURN_PWMCYCLE       150

#define HOMETOL_MM 100

//directions -> ++ to turn L & -- to turn R
typedef enum compass{
    north = 0,
    east,
    south,
    west,
} compass_t;

compass_t direction = north;

char compassChar[] = {'N', 'E', 'S', 'W'};

//position in mm
static int32_t coordinates[] = {360,0};
static int32_t homeCoordinates[] = {0,0};

static int16_t LdistPrev = 0;
static int16_t RdistPrev = 0;



// =============== Program 16.1 =====================================
// 1. Test functions in TA3InputCapture.c and Tachometer.c.
// 2. Measure and display timer periods, motor speeds, and duty cycles.

uint16_t LeftPeriod;        // Timer period for the left motor
uint16_t RightPeriod;       // Timer period for the right motor
int16_t  LeftDistance_mm;   // Distance traveled by the left motor (in mm)
int16_t  RightDistance_mm;  // Distance traveled by the right motor (in mm)
uint16_t LeftSpeed_rpm;     // Speed of the left motor (in RPM)
uint16_t RightSpeed_rpm;    // Speed of the right motor (in RPM)

#define BUFFER_SIZE 1000    // Size of data buffers for storing measurements

uint16_t SpeedBufferL[BUFFER_SIZE];     // Buffer to store left motor speed data
uint16_t SpeedBufferR[BUFFER_SIZE];     // Buffer to store right motor speed data
uint16_t DistanceBufferL[BUFFER_SIZE];  // Buffer to store left motor distance data
uint16_t DistanceBufferR[BUFFER_SIZE];  // Buffer to store right motor distance data
uint16_t DutyBuffer[BUFFER_SIZE];       // Buffer to store duty cycle values
int16_t LocationXbuffer[BUFFER_SIZE];
int16_t LocationYbuffer[BUFFER_SIZE];

// Transmit data stored in buffers to the PC via UART.
// This function asks the user whether to transmit data and responds accordingly.
// The decision is made based on the state of the left switch (SWL) to toggle Yes/No and
// the bump sensor to confirm the action. If transmission is selected, buffer data is
// sent to the PC via UART. The function exits if No is selected or after data transmission is complete.
static void TxBuffer(void) {

    // Wait until both the LaunchPad switch and bump sensors are released
    // Ensures that data transmission does not start until both input controls are inactive.
    while(LaunchPad_SW() || Bump_Read()) {
        // Flash the red LED to indicate that the program is waiting for input
        Clock_Delay1ms(200);
        LaunchPad_RGB(RGB_OFF); // LED off
        Clock_Delay1ms(200);
        LaunchPad_RGB(RED); // LED on (red)
    }

    // Variable to track whether transmission is enabled
    bool isTxEnabled = false;

    while(1) {

        // Clear the LCD and display transmission query message
        Nokia5110_Clear();
        Nokia5110_OutString("Tx Buffer?");
        Nokia5110_SetCursor2(2,1);
        Nokia5110_OutString("SWL: Y/N"); // Prompt user to press left switch for Yes/No
        Nokia5110_SetCursor2(4,1);
        Nokia5110_OutString("Bump 2 Enter"); // Instruct user to press bump sensor to confirm action

        // Loop until the bump sensor is pressed to confirm the action
        while(!Bump_Read()) {
            // Display "Y" (Yes) or "N" (No) on the LCD depending on the current state of isTxEnabled
            if (isTxEnabled) {
                Nokia5110_SetCursor2(1,12);
                Nokia5110_OutString("Y");
            } else {
                Nokia5110_SetCursor2(1,12);
                Nokia5110_OutString("N");
            }

            // If the left switch is pressed, toggle the state of isTxEnabled
            // Each press changes the selection between Yes (Y) and No (N)
            if (LaunchPad_SW() == SWL_ON) {
                isTxEnabled ^= 1;  // Toggle Yes/No selection
            }

            // Flash the blue LED to indicate that the system is ready and awaiting user input
            BLUELED ^= 1;
            Clock_Delay1ms(200); // Small delay to create a flashing effect
        }

        // If the bump sensor is pressed and transmission is enabled (Y)
        if(isTxEnabled) {
            // Send buffer data to the PC via UART
            UART0_OutString("\n\r***Receiving buffer data***\n\r");

            // Transmit data stored in Speed, Distance, and Duty buffers
            for (int i = 0; i < BUFFER_SIZE; i++) {
                UART0_OutUDec(i); UART0_OutChar(','); // Send index
                UART0_OutSDec(SpeedBufferL[i]); UART0_OutChar(','); // Send left wheel speed
                UART0_OutSDec(SpeedBufferR[i]); UART0_OutChar(','); // Send right wheel speed
                UART0_OutSDec(DistanceBufferL[i]); UART0_OutChar(','); // Send left wheel distance
                UART0_OutSDec(DistanceBufferR[i]); UART0_OutChar(','); // Send right wheel distance
                UART0_OutSDec(DutyBuffer[i]); UART0_OutString("\n\r"); // Send motor duty cycle
            }

            // Notify the user that transmission is complete
            Nokia5110_SetCursor2(4,1);
            Nokia5110_OutString("TX is Done   ");
            Nokia5110_SetCursor2(5,1);
            Nokia5110_OutString("Bump 2 Cont");

            // Wait for the bump sensor to be pressed again to confirm and exit transmission mode
            while(!Bump_Read());
            Clock_Delay1ms(500);

        } else {
            // If transmission is not enabled (No), exit the function
            break;
        }
    }

    // After transmission or exit, flash the yellow LED 5 times to indicate the function is complete
    for(int k = 0; k < 5; k++){
        LaunchPad_RGB(YELLOW);  // Flash yellow LED
        Clock_Delay1ms(100);    // Delay to create flashing effect
        LaunchPad_RGB(RGB_OFF); // Turn off LED
        Clock_Delay1ms(100);
    }
}

static void locationBuffer(void) {

    // Wait until both the LaunchPad switch and bump sensors are released
    // Ensures that data transmission does not start until both input controls are inactive.
    while(LaunchPad_SW() || Bump_Read()) {
        // Flash the red LED to indicate that the program is waiting for input
        Clock_Delay1ms(200);
        LaunchPad_RGB(RGB_OFF); // LED off
        Clock_Delay1ms(200);
        LaunchPad_RGB(RED); // LED on (red)
    }

    // Variable to track whether transmission is enabled
    bool isBufEnabled = false;

    while(1) {

        // Clear the LCD and display transmission query message
        Nokia5110_Clear();
        Nokia5110_OutString("LOC Buffer?");
        Nokia5110_SetCursor2(2,1);
        Nokia5110_OutString("SWL: Y/N"); // Prompt user to press left switch for Yes/No
        Nokia5110_SetCursor2(4,1);
        Nokia5110_OutString("Bump 2 Enter"); // Instruct user to press bump sensor to confirm action

        // Loop until the bump sensor is pressed to confirm the action
        while(!Bump_Read()) {
            // Display "Y" (Yes) or "N" (No) on the LCD depending on the current state of isBufEnabled
            if (isBufEnabled) {
                Nokia5110_SetCursor2(1,12);
                Nokia5110_OutString("Y");
            } else {
                Nokia5110_SetCursor2(1,12);
                Nokia5110_OutString("N");
            }

            // If the left switch is pressed, toggle the state of isBufEnabled
            // Each press changes the selection between Yes (Y) and No (N)
            if (LaunchPad_SW() == SWL_ON) {
                isBufEnabled ^= 1;  // Toggle Yes/No selection
            }

            // Flash the blue LED to indicate that the system is ready and awaiting user input
            BLUELED ^= 1;
            Clock_Delay1ms(200); // Small delay to create a flashing effect
        }

        // If the bump sensor is pressed and transmission is enabled (Y)
        if(isBufEnabled) {
            // Send buffer data to the PC via UART
            UART0_OutString("\n\r***Receiving buffer data***\n\r");

            // Transmit data stored in Speed, Distance, and Duty buffers
            for (int i = 0; i < BUFFER_SIZE; i++) {
                UART0_OutUDec(i); UART0_OutChar(','); // Send index
                UART0_OutSDec(LocationXbuffer[i]); UART0_OutChar(','); // Send X loc
                UART0_OutSDec(LocationYbuffer[i]); UART0_OutString("\n\r"); // Send Y loc

            }

            // Notify the user that transmission is complete
            Nokia5110_SetCursor2(4,1);
            Nokia5110_OutString("TX is Done   ");
            Nokia5110_SetCursor2(5,1);
            Nokia5110_OutString("Bump 2 Cont");

            // Wait for the bump sensor to be pressed again to confirm and exit transmission mode
            while(!Bump_Read());
            Clock_Delay1ms(500);

        } else {
            // If transmission is not enabled (No), exit the function
            break;
        }
    }

    // After transmission or exit, flash the yellow LED 5 times to indicate the function is complete
    for(int k = 0; k < 5; k++){
        LaunchPad_RGB(YELLOW);  // Flash yellow LED
        Clock_Delay1ms(100);    // Delay to create flashing effect
        LaunchPad_RGB(RGB_OFF); // Turn off LED
        Clock_Delay1ms(100);
    }
}

// ------------average------------
// Calculate the average value from an array of 16-bit unsigned integers
// Input: data is an array of 16-bit unsigned numbers
//        data_length is the number of elements in data
// Output: the average value of the data
// Note: overflow is not considered
uint16_t average(uint16_t *data, int data_length) {

    uint32_t sum = 0;
    for (int i = 0; i < data_length; i++) {
        sum += data[i];
    }
    return sum/data_length;
}


// Collect tachometer data every 10 ms (called by TimerA1 ISR)
// This function collects speed and distance data from the robot's wheels,
// adjusts the motor duty cycle at predefined intervals,
// stores the data in buffers for later analysis, and updates the LCD display.
void Collect1(void) {

    // These static variables retain their values between function calls.
    static uint16_t time_10ms = 0;      // Keeps track of elapsed time in 10 ms increments.
    static uint16_t duty_permil = 0;    // Duty cycle in permille (0 to 1000), starts at 0.
    static uint8_t idxTachoData = 0;    // Index for the tachometer data buffers (to cycle through readings).

    // ========== Step 1: Collect Tachometer Data ==========
    // Get the speed data for both left and right wheels.
    Tachometer_GetSpeeds(&LeftTachoPeriod[idxTachoData], &RightTachoPeriod[idxTachoData]);

    // Increment the index, wrapping it around when it reaches the buffer size limit (TACHBUFF_SIZE).
    idxTachoData = (idxTachoData + 1) % TACHBUFF_SIZE;

    // Get the distance data for both left and right wheels.
    Tachometer_GetDistances(&LeftDistance_mm, &RightDistance_mm);

    // ========== Step 2: Calculate Average Speed ==========
    // Average the last TACHBUFF_SIZE period values to smooth out the speed measurements.
    LeftPeriod = average(LeftTachoPeriod, TACHBUFF_SIZE);
    RightPeriod = average(RightTachoPeriod, TACHBUFF_SIZE);

    // Convert tachometer period into speed in RPM (rotations per minute).
    // PULSE2RPM is a constant defined elsewhere that converts the period into RPM.
    LeftSpeed_rpm = PULSE2RPM / LeftPeriod;
    RightSpeed_rpm = PULSE2RPM / RightPeriod;

    // ========== Step 3: Adjust Motor Duty Cycle ==========
    // Update motor duty cycle and move motors forward at different power levels based on elapsed time.
    if(time_10ms == 0) {                // At the start (0 ms), set duty cycle to 20%.
        duty_permil = 200;              // 20% duty cycle (200/1000)
        Motor_Forward(duty_permil, duty_permil);
    } else if(time_10ms == 200) {       // At 2 seconds (200 * 10 ms), set duty cycle to 40%.
        duty_permil = 400;              // 40% duty cycle
        Motor_Forward(duty_permil, duty_permil);
    } else if(time_10ms == 400) {       // At 4 seconds (400 * 10 ms), set duty cycle to 60%.
        duty_permil = 600;              // 60% duty cycle
        Motor_Forward(duty_permil, duty_permil);
    } else if(time_10ms == 600) {       // At 6 seconds (600 * 10 ms), set duty cycle to 80%.
        duty_permil = 800;              // 80% duty cycle
        Motor_Forward(duty_permil, duty_permil);
    } else if(time_10ms == 800) {       // At 8 seconds (800 * 10 ms), reset duty cycle to 20%.
        duty_permil = 200;              // 20% duty cycle
        Motor_Forward(duty_permil, duty_permil);
    }

    // ========== Step 4: Record Data ==========
    // If we are still within the 10-second data collection window, store the data in buffers.
    if(time_10ms < 1000){  // 1000 * 10 ms = 10 seconds

        // Store the current speed, distance, and duty cycle in the respective buffers.
        SpeedBufferL[time_10ms] = LeftSpeed_rpm;
        SpeedBufferR[time_10ms] = RightSpeed_rpm;
        DistanceBufferL[time_10ms] = LeftDistance_mm;
        DistanceBufferR[time_10ms] = RightDistance_mm;
        DutyBuffer[time_10ms] = duty_permil;

        // Increment the time counter (10 ms per increment).
        time_10ms++;

        // Update the LCD display with the current speed and distance data.
        //LCDSpeed1();
    }

    // ========== Step 5: Heartbeat Indicator ==========
    // Every 20th iteration (every 200 ms), toggle the blue LED to indicate the system is running.
    if (time_10ms % 20 == 0) {
        BLUELED ^= 1; // Toggle the blue LED on/off.
    }

    // ========== Step 6: Stop Condition ==========
    // If we have collected data for 10 seconds or if a bump sensor is triggered, stop the motors and the timer.
    if((time_10ms == 1000) || Bump_Read()){  // Either the time hits 10 seconds or a bump is detected.
        duty_permil = 0;                     // Set duty cycle to 0 to stop the motors.
        Motor_Coast();                       // Coast the motors (stop them gently).
        IsCollectionDone = true;             // Set the collection flag to indicate data collection is complete.
        TimerA2_Stop();                      // Stop TimerA1 to stop the data collection process.
    }
}

void collectLocation(void){
    static uint32_t idxLocData = 0;    // Index for the Location data buffers (to cycle through readings).
    static uint8_t count = 0;

    count++;

    if(count >= 5){
        count = 0;

        if (idxLocData < BUFFER_SIZE){
            LocationXbuffer[idxLocData] = coordinates[0];
            LocationYbuffer[idxLocData] = coordinates[1];

            idxLocData++;

        }
        else{ IsCollectionDone = true;}
    }
}

// =============== Program 16.2 =====================================
// Develop a simple speed controller using the tachometer.
// This program uses feedback from the tachometer to control motor speed
// and adjust the PWM duty cycle dynamically, keeping the motor speed close to a desired RPM.

// Constants for desired speeds and PWM duty cycle bounds
#define DESIREDMAX 120  // Maximum desired RPM
#define DESIREDMIN 30   // Minimum desired RPM
#define MAXDUTY 999     // Maximum duty cycle (99.9%)
#define MINDUTY 10      // Minimum duty cycle (1.0%)

//Rotations Per Min
// Variables to control motor speed
static uint16_t DesiredL_rpm = 80;  // Desired left motor RPM, initially set to 80
static uint16_t DesiredR_rpm = 80;  // Desired right motor RPM, initially set to 80
static uint16_t ActualL_rpm = 0;    // Measured left motor RPM
static uint16_t ActualR_rpm = 0;    // Measured right motor RPM
static uint16_t LeftDuty_permil = 0;  // Left motor duty cycle in permille (1/1000)
static uint16_t RightDuty_permil = 0; // Right motor duty cycle in permille (1/1000)

// Semaphore to control whether the speed controller is enabled
bool IsControllerEnabled = false;

// ========== Update the Desired Speeds ==========
static void UpdateParameters(void) {

    // Wait until any button press is released
    while(LaunchPad_SW()) {
        Clock_Delay1ms(200); LaunchPad_RGB(RGB_OFF);  // Flash off
        Clock_Delay1ms(200); LaunchPad_RGB(RED);      // Flash red LED
    }

    // Stop the motors temporarily while updating parameters
    Motor_Coast();
    Clock_Delay1ms(300);  // Delay for a smooth stop

    // Prompt the user to adjust the desired speeds using switches
    // The loop continues until a bump sensor is pressed
    while(!Bump_Read()) {

        // Display current desired speeds on the LCD
         LCDDesired2();

         // Right switch pressed: Increase desired right speed by 10 RPM, with wrap-around
         if((LaunchPad_SW() & SWR_ON)) {
            // write your code here

        }

         // Left switch pressed: Increase desired left speed by 10 RPM, with wrap-around
         if((LaunchPad_SW() & SWL_ON)){
             // write your code here

        }

         // Flash the blue LED while updating speeds to provide feedback
         BLUELED ^= 1;
         Clock_Delay1ms(200);
     }

     // After updating the desired speeds, flash the yellow LED for 2 seconds to indicate confirmation
     for(int k = 0; k < 10; k++){
         LaunchPad_RGB(YELLOW);
         Clock_Delay1ms(100);
         LaunchPad_RGB(RGB_OFF);
         Clock_Delay1ms(100);
     }
}



// =============== Program 16.3 =====================================
// Develop a finite state machine (FSM) to control the robot's movement.
// The robot moves forward, backward, and makes left or right turns based on bump sensor feedback.

typedef enum {
    Stop = 0,      // Stop state
    Forward,       // Move forward
    Backward,      // Move backward
    LeftTurn,      // Turn left
    RightTurn      // Turn right
} state_t;

static state_t CurrentState = Forward;  // Initial state: Forward
static state_t NextState = Forward;     // Next state variable


// Structure to define robot movement commands
typedef struct command {
    uint16_t left_permil;     // PWM duty cycle for the left wheel
    uint16_t right_permil;    // PWM duty cycle for the right wheel
    void (*MotorFunction)(uint16_t, uint16_t);  // Motor function to call (e.g., Motor_Forward)
    int32_t dist_mm;          // Wheel displacement in mm
} command_t;

// Control parameters for various states (distances and duty cycles)
#define FRWD_DIST       700   // Replace this line for forward distance
#define BKWD_DIST       90   // Replace this line for backward distance
#define TR90_DIST       87   // Replace this line for 90 degree turn
#define TR60_DIST       67   // Replace this line for 60 degree turn
#define TR30_DIST       37   // Replace this line for 30 degree turn

#define NUM_STATES      5     // Number of robot states
#define LEN_STR_STATE   5     // String length for state names
static char strState[NUM_STATES][LEN_STR_STATE] = {"STOP", "FRWD", "BKWD", "LFTR", "RGTR"};  // State names

// Control commands for each state
command_t ControlCommands[NUM_STATES] = {
    {0,   0,   &Motor_Stop,        0},          // Stop indefinitely
    {FOWARD_PWMCYCLE, FOWARD_PWMCYCLE, &Motor_Forward,     FRWD_DIST},  // Move forward until bump sensor triggered
    {BACKWARD_PWMCYCLE, BACKWARD_PWMCYCLE, &Motor_Backward,    BKWD_DIST},  // Move backward for 90mm
    {TURN_PWMCYCLE, TURN_PWMCYCLE, &Motor_TurnLeft,    0},          // Turn left
    {TURN_PWMCYCLE, TURN_PWMCYCLE, &Motor_TurnRight,   0}           // Turn right
};

// Counter for how many times the controller function has been called
static uint8_t NumControllerExecuted = 0;  // Updated every 20ms




// lab 16 above ^^^

// Clear the LCD and display initial state
static void LCDClearBump(void) {
    Nokia5110_Clear();                  // Clear the entire display
    //Nokia5110_OutString("FinalProj L 1"); // Display the lab title
    Nokia5110_SetCursor2(1,1); Nokia5110_OutString("ST:");  // Show current state
    Nokia5110_SetCursor2(2, 1); Nokia5110_OutString("LOC:");   // Show distance traveled
    Nokia5110_SetCursor2(3, 1); Nokia5110_OutString("DIR:");   // Show direction
}

// Update the LCD with the current state and motor data
static void LCDOutBump(void) {
    // Write your code here
    Nokia5110_SetCursor2(1, 5); Nokia5110_OutString(strState[CurrentState]);
    Nokia5110_SetCursor2(2, 3); Nokia5110_OutSDec(coordinates[0], 5);
    Nokia5110_SetCursor2(2, 8); Nokia5110_OutSDec(coordinates[1], 5);
    Nokia5110_SetCursor2(3, 6); Nokia5110_OutChar(compassChar[direction]);

}

static void orient(void){
    if (CurrentState == LeftTurn){
        direction = (direction+3)%4;
    }
    else if (CurrentState == RightTurn){
        direction = (direction+1)%4;
    }


}

static void updateLocation(void){

    int32_t Ldist = LeftDistance_mm - LdistPrev;
    int32_t Rdist = RightDistance_mm - RdistPrev;

    int16_t avgDist = (Ldist + Rdist)/2;

//    if (CurrentState == Forward){
//        switch(direction){
//
//            case north:
//                coordinates[1]+=avgDist;
//                break;
//            case south:
//                coordinates[1]-=avgDist;
//                break;
//            case east:
//                coordinates[0]+=avgDist;
//                break;
//            case west:
//                coordinates[0]-=avgDist;
//                break;
//            default:
//                break;
//        }
//    }
//    else if(CurrentState == Backward){
//        switch(direction){
//
//            case north:
//                coordinates[1]-=avgDist;
//                break;
//            case south:
//                coordinates[1]+=avgDist;
//                break;
//            case east:
//                coordinates[0]-=avgDist;
//                break;
//            case west:
//                coordinates[0]+=avgDist;
//                break;
//            default:
//                break;
//        }
//    }

        if (CurrentState == Forward || CurrentState == Backward){
            switch(direction){

                case north:
                    coordinates[1]+=avgDist;
                    break;
                case south:
                    coordinates[1]-=avgDist;
                    break;
                case east:
                    coordinates[0]+=avgDist;
                    break;
                case west:
                    coordinates[0]-=avgDist;
                    break;
                default:
                    break;
            }
        }

    LdistPrev = LeftDistance_mm;
    RdistPrev = RightDistance_mm;
}

#define MOTOR_KP  10 //45
//#define CORECTMAX 100

void adjustMotorSpeeds(void){
    int32_t leftPWM = ControlCommands[Forward].left_permil;
    int32_t rightPWM = ControlCommands[Forward].right_permil;

    int32_t error = RightDistance_mm - LeftDistance_mm;

    int32_t correct = MOTOR_KP*error;

//    if(correct > CORECTMAX){correct = CORECTMAX;}
//    else if (correct < -CORECTMAX){correct = -CORECTMAX;}

    leftPWM += correct;
    rightPWM -= correct;

    if(leftPWM > MAXDUTY){leftPWM = MAXDUTY;}
    if(rightPWM > MAXDUTY){rightPWM = MAXDUTY;}

    if(leftPWM < MINDUTY){leftPWM = MINDUTY;}
    if(rightPWM < MINDUTY){rightPWM = MINDUTY;}

    Motor_Forward((uint16_t)leftPWM, (uint16_t)rightPWM);

}

void Flash1(void) {

    static uint16_t Time_1ms = 0;

    // Use Time_1ms to keep the LED light RED for 5 ms and BLUE for 5 ms.

    if(Time_1ms == 0){
        LaunchPad_RGB(RED);         // Red LED on
    }
    else if(Time_1ms == 25){
        LaunchPad_RGB(BLUE);        // Blue LED on
    }

    //Time_1ms = Time_1ms + 5;
    Time_1ms++;

    if(Time_1ms == 50){         // roll-over
        Time_1ms = 0;
    }




    // increment Time_1ms every time this function is executed.
    // if it increments to 10, roll over to 0.

}

// Main control logic for the robot, executed by the TimerA2 ISR every 20ms
static void BumpController(void) {

    static uint16_t timer_20ms = 0;   // Timer to track elapsed time
    static uint8_t bumpRead = 0x00;   // Stores the bump sensor reading

    NumControllerExecuted++;  // Increment counter every time the controller runs

    // Get the PWM duty cycles for the current state
    uint16_t left_permil = ControlCommands[CurrentState].left_permil;
    uint16_t right_permil = ControlCommands[CurrentState].right_permil;

    // FSM Output: Execute the motor command for the current state
    // Write your code here
   if(CurrentState != Forward){ControlCommands[CurrentState].MotorFunction(left_permil, right_permil);}

    // State transition logic based on bump sensors and distance
    bumpRead = Bump_Read();  // Read bump sensor status
    Tachometer_GetDistances(&LeftDistance_mm, &RightDistance_mm);  // Get current wheel distances
    updateLocation();
    collectLocation();

    switch (CurrentState) {

        case Stop:  // Remain in Stop state indefinitely
            break;
        case Forward:  // Moving forward
            adjustMotorSpeeds();
            // Write your code here
            switch(bumpRead){
                case 0x04: //bump3
                    NextState = Backward;
                    break;
                case 0x08: //bump4
                    NextState = Backward;
                    break;
                case 0x01: //bump1
                    ControlCommands[LeftTurn].dist_mm = TR30_DIST;
                    NextState = LeftTurn;
                    break;
                case 0x02: //bump 2
                    ControlCommands[LeftTurn].dist_mm = TR60_DIST;
                    NextState = LeftTurn;
                    break;
                case 0x10: //bump 5
                    ControlCommands[RightTurn].dist_mm = TR60_DIST;
                    NextState = RightTurn;
                    break;
                case 0x20: //bump 6
                    ControlCommands[RightTurn].dist_mm = TR30_DIST;
                    NextState = RightTurn;
                    break;
                default:
                    break;

            }
            //if (LeftDistance_mm >= FRWD_DIST){ NextState = Stop;}

            break;

        case Backward:  // Moving backward

            // Write your code here
            if(LeftDistance_mm <= - ControlCommands[CurrentState].dist_mm){ //finished moving backward
                ControlCommands[LeftTurn].dist_mm = TR90_DIST;
                NextState = LeftTurn; // do 90d left turn
            }
            break;

        case LeftTurn:  // Turning left

            // Write your code here
            if (RightDistance_mm >= ControlCommands[CurrentState].dist_mm) {  // Finished left turn
                 NextState = Forward;  // Move forward again
                 if(ControlCommands[CurrentState].dist_mm == TR90_DIST){orient();}
            }
            break;

        case RightTurn:
            if (LeftDistance_mm >= ControlCommands[CurrentState].dist_mm) {  // Finished right turn
                NextState = Forward;  // Move forward again
                if(ControlCommands[CurrentState].dist_mm == TR90_DIST){orient();}
            }
            break;

        default:
            break;
    }

    //check if home reached w/in 3cm
    if(coordinates[0] >= homeCoordinates[0] - HOMETOL_MM &&
            coordinates[0] <= homeCoordinates[0] + HOMETOL_MM &&
            coordinates[1] >= homeCoordinates[1] - HOMETOL_MM &&
            coordinates[1] <= homeCoordinates[1]+ HOMETOL_MM){
        NextState = Stop;
        IsCollectionDone = true;
    }

    // Update the timer or reset if transitioning to a new state
    if (CurrentState == NextState) {
        timer_20ms++;  // Stay in current state, increment timer
    } else {
        timer_20ms = 0;  // New state, reset timer and distance measurements
        Tachometer_ResetSteps();
        LdistPrev = 0;
        RdistPrev = 0;
    }

    // Set the current state to the next state for the next iteration
    CurrentState = NextState;
}

void Level1(void){
    // ========== Initialization Phase ==========
    Clock_Delay1ms(500);
    DisableInterrupts();    // Disable interrupts during initialization
    Clock_Init48MHz();      // Set the system clock to 48 MHz
    LaunchPad_Init();       // Initialize the LaunchPad hardware (buttons, LEDs)
    Bump_Init();            // Initialize bump sensors
    Motor_Init();           // Initialize motor driver
    Nokia5110_Init();       // Initialize Nokia 5110 LCD display
    Tachometer_Init();      // Initialize tachometers for wheel distance measurement
    const uint32_t baudrate = 115200;
    UART0_Init(baudrate);  // Initialize UART0 for communication with a PC.

    // Set LCD contrast
    uint8_t const contrast = 0xB9; // 0xA9 - Noah's Robot // 0xB9 - my Robot;
    Nokia5110_SetContrast(contrast);  // Adjust LCD contrast

    // Set TimerA2 to call the Controller3() function every 20 ms (50 Hz)
    const uint16_t period_4us = 5000;       // 20 ms period
    TimerA2_Init(&BumpController, period_4us); // Initialize TimerA2

    Tachometer_ResetSteps();  // Reset tachometer distance measurements

    // Set the update rate to 10 Hz (update every 5 controller cycles)
    const uint16_t LcdUpdateRate = 5;    // 50 Hz / 5 = 10 Hz
    LCDClearBump();  // Clear the LCD and display initial state

    EnableInterrupts();  // Enable interrupts

    // ========== Main Loop ==========
    while(1) {

        // Enter low-power mode while waiting for the next interrupt
        WaitForInterrupt();

        //see if done
        if(IsCollectionDone || (LaunchPad_SW() & SWR_ON)){
            TimerA2_Stop();
            Motor_Stop(0,0);
            IsCollectionDone = true;
            Flash1();
            locationBuffer();
            break;
        }

        // Update the LCD every 10 Hz
        if (NumControllerExecuted == LcdUpdateRate) {
            LCDOutBump();  // Output current state and motor data to the LCD
            NumControllerExecuted = 0;  // Reset the execution count
        }
   }
}

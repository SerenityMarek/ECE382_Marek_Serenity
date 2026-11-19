// Lab 16 Stuff vvv

// Macro to constrain a value within a given range [MIN, MAX]
// If X < MIN, X is set to MIN.
// If X > MAX, X is set to MAX.
// Example:
// x = MINMAX(0, 100, x);  // x will be between 0 and 100.
#define MINMAX(Min, Max, X) ((X) < (Min) ? (Min) : ( (X) > (Max)? (Max) : (X) ) )

// variables to average tachometer readings
#define TACHBUFF_SIZE 10

#define BUFFER_SIZE 1000    // Size of data buffers for storing measurements

void LCDClear1(void);
void LCDSpeed1(void);
static void TxBuffer(void);
//uint16_t average(uint16_t *data, int data_length);
void Collect1(void);
int Program16_1(void);

#define DESIREDMAX 120  // Maximum desired RPM
#define DESIREDMIN 30   // Minimum desired RPM
#define MAXDUTY 999     // Maximum duty cycle (99.9%)
#define MINDUTY 10      // Minimum duty cycle (1.0%)

void LCDClear2(void);
void LCDDesired2(void);
void LCDActual2(void);
static void UpdateParameters(void);
void Controller2(void);
void Program16_2(void);

//typedef enum {
//    Stop = 0,      // Stop state
//    Forward,       // Move forward
//    Backward,      // Move backward
//    LeftTurn,      // Turn left
//    RightTurn      // Turn right
//} state_t;

//typedef struct command {
//    uint16_t left_permil;     // PWM duty cycle for the left wheel
//    uint16_t right_permil;    // PWM duty cycle for the right wheel
//    void (*MotorFunction)(uint16_t, uint16_t);  // Motor function to call (e.g., Motor_Forward)
//    int32_t dist_mm;          // Wheel displacement in mm
//} command_t;

#define FRWD_DIST       700   // Replace this line for forward distance
#define BKWD_DIST       90   // Replace this line for backward distance
#define TR90_DIST       112   // Replace this line for 90 degree turn
#define TR60_DIST       75   // Replace this line for 60 degree turn
#define TR30_DIST       37   // Replace this line for 30 degree turn

#define NUM_STATES      5     // Number of robot states
#define LEN_STR_STATE   5     // String length for state names
static char strState[NUM_STATES][LEN_STR_STATE] = {"STOP", "FRWD", "BKWD", "LFTR", "RGTR"};  // State names

static void LCDClear3(void);
static void LCDOut3(void);
static void Controller3(void);
void Program16_3(void);


// lab 16 stuff ^^^

static void LCDClearBump(void);
static void LCDOutBump(void);

static void BumpController(void);

void Level1(void);

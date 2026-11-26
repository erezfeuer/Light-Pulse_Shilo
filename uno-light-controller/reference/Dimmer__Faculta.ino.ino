
//************************************************************************
//  Code for control of red & white lights fine&course dimming           *
//  using rotation encoder, the intensity of each color is displayed     * 
//  on LCD 2x16 display by 0 - 1%.                                       *
//  this product supplied to The Agriculture Faculta                     * 
//************************************************************************
 
 
 
 
 //LiquidCrystal library to send to the LCD
#include <LiquidCrystal.h> 
#include <avr/io.h>
#include <avr/interrupt.h>
//#include <PinChangeInt.h>
//#include <PinChangeIntConfig.h>


////////////////////////////////////////
// RotateEncoder Version 1.1
//
////////////////////////////////////////

//void setup() {


//
// select the pins used on the LCD panel 
LiquidCrystal lcd(8, 9, 4, 5, 6, 7); 
// define some values used by the panel and buttons 
int lcd_key     = 0; 
int adc_key_in  = 0; 
#define btnRIGHT  0 
#define btnUP     1 
#define btnDOWN   2 
#define btnLEFT   3 
#define btnSELECT 4 
#define btnNONE   5 

////////////// PWM Output ////////////////
// define the pins of PWM1 out
#define PWM1_OUT_1 3
#define PWM1_OUT_2 11
// define the pins of PWM2 out
#define PWM2_OUT_1 9
#define PWM2_OUT_2 10

//2900-6550
////////////// BUTTON1 ///////////////////
//define the pins of BUTTON1 
#define BUTTON1_DOWN_INPUT 1
#define BUTTON1_UP_INPUT 2
#define BUTTON1_MODE_INPUT 0
//define the bits in register PIND for Button1 pins
#define ENC1_PIN_UP PIND2
#define ENC1_PIN_DOWN PIND0
#define ENC1_PIN_MODE PIND1

#define BTN1_MAX 100
#define BTN1_MIN 0

#define BTN1_DELTA_MIN 0
#define BTN1_FINE_STEP 1

#define BTN1_COARSE_STEP 10

//// 190  - 20 per 
////////////// BUTTON2 ///////////////////
//define the pins of BUTTON1 
#define BUTTON2_DOWN_INPUT 15
#define BUTTON2_UP_INPUT 16
#define BUTTON2_MODE_INPUT 14
//define the bits in register PIND for Button1 pins
#define ENC2_PIN_UP PINC0
#define ENC2_PIN_DOWN PINC1
#define ENC2_PIN_MODE PINC2
// define max/min/low-step/higj-step values
//#define BTN2_MAX 99                                                            
#define BTN2_MAX 100
#define BTN2_MIN 0
#define BTN2_FINE_STEP 1
#define BTN2_COARSE_STEP 10

//define masks for button states option - Rotate right-CW, Rotate left-CCW, Push button on - BTN_DOWN, Push button off - BTN_UP
#define ENC_STT_IDLE 0x00
#define ENC_STT_CW 0x01
#define ENC_STT_CCW 0x02
#define ENC_STT_BTN_UP 0x00
#define ENC_STT_BTN_DOWN 0x04

////////////// GLOBAL VARIABLES ///////////////////
// Warm / Master Vol / Fine-Curse Mode
//volatile long warmPer = 95;
volatile long warmPer = 127;
//volatile long warmPerPWM = ((95*255)/BTN1_MAX);
volatile long warmPerPWM = ((127*255)/BTN1_MAX);
//volatile int coldPerPWM = 95;
volatile int coldPerPWM = 127;
//volatile long prvWarmPer = ((95*255)/BTN1_MAX);
volatile long prvWarmPer = ((127*255)/BTN1_MAX);
volatile long masterVal = 100;
volatile long prvMasterVal = 100;
volatile int button1Mode = 0;
volatile int prvButton1Mode = 0;
volatile int button2Mode = 0;
volatile int prvButton2Mode = 0;



// define 2 arrays , for Clock-wise rotate and for Counter-Clock-wise rotate.
// each array define the 4 states of the 2 BUTTON pins that determine the suitable rotate. 
byte cwRotorState[4] = {B01, B11, B00, B10};
byte ccwRotorState[4] =   {B10, B00, B11, B01};
volatile int pulsesPerStep = 4; // the number of states for one rotate

int read_LCD_buttons() 
{ 
adc_key_in = analogRead(0);      // read the value from the sensor  
// my buttons when read are centered at these valies: 0, 144, 329, 504, 741 
// we add approx 50 to those values and check to see if we are close 
if (adc_key_in > 1000) return btnNONE; // We make this the 1st option for speed reasons since it will be the most likely result 
if (adc_key_in < 50)   return btnRIGHT;   
if (adc_key_in < 195)  return btnUP;  
if (adc_key_in < 380)  return btnDOWN;  
if (adc_key_in < 555)  return btnLEFT;  
if (adc_key_in < 790)  return btnSELECT;    
return btnNONE;  // when all others fail, return this... 
} 



// insert PWM value to the suitable registers
void pwmChange() {
      


      OCR1A = warmPerPWM; //red PWM
      OCR1B = warmPerPWM; 

      OCR2A = coldPerPWM; //white PWM
      OCR2B = coldPerPWM;
}
     
 

//  read the current Pin Status and there was CW/CCW rotate - change the global valiables ( warmPer, 
void enc_test(void) {

// Test encoder outputs

    static int lastCount = 0;

    int encoder = readButtonPinsStates1();
    //delay(20);
    if (encoder & ENC_STT_BTN_DOWN)
      button1Mode=!button1Mode;
   
    if (encoder & ENC_STT_CW) {
        if (button1Mode == 0)
          warmPer -= BTN1_FINE_STEP;
        else
          warmPer -= BTN1_COARSE_STEP;
    }
    else if (encoder& ENC_STT_CCW)
    {
      if (button1Mode == 0)
          warmPer += BTN1_FINE_STEP;
        else
          warmPer += BTN1_COARSE_STEP;
    }
    if (warmPer > BTN1_MAX)
        warmPer = BTN1_MAX;
    if (warmPer < BTN1_MIN)
        warmPer = BTN1_MIN;

       
   encoder = readButtonPinsStates2();
    //delay(20);
    if (encoder & ENC_STT_BTN_DOWN)
       button2Mode=!button2Mode;
     if (encoder & ENC_STT_CW) {
        if (button2Mode == 0)
          masterVal -= BTN2_FINE_STEP;
        else
          masterVal -= BTN2_COARSE_STEP;
    }
    else if (encoder& ENC_STT_CCW)
    {
      if (button2Mode == 0)
          masterVal += BTN2_FINE_STEP;
        else
          masterVal += BTN2_COARSE_STEP;
    }
  
   
    if (masterVal > BTN2_MAX)
        masterVal = BTN2_MAX;
    if (masterVal < BTN2_MIN)
        masterVal = BTN2_MIN; 

     // calaculate the suitable Per from 255, and multiply masterVal
    warmPerPWM = ((warmPer*255)/BTN1_MAX);
     
}

///////////////////// readButtonPinsStates ////////////////////
// read the suitable bits from the suitable register
// BUTTON1 - PIND
// BUTTON2 - PINC
// Return: -1- Counter-Clock-wise rotate.
//          1 -Clock-wise rotate.
//          0 - no change 
///////////////////////////////////////////////////////////////
int readButtonPinsStates1() {

    int result = 0;

    static byte prevRotorState = 0;
    static byte prevButtonMode = 0;

    static int bufferedCounts = 0;

    byte startState = State(1); // Get current state
    delayMicroseconds(100); // Wait safety bounce time 
    byte stopState = State(1); // Get current state

    if (startState == stopState) { // check if the previous state was stable

        // Interpret button push mode state
        byte buttonMode = stopState & B00000100;
        if (buttonMode != prevButtonMode) { // Check if button mode has changed
            if (buttonMode)
                result |= ENC_STT_BTN_DOWN;   // If button mode has changed from 0 to 1 (button has pushed down)- Insert ENC_STT_BTN_DOWN to result state   
            prevButtonMode = buttonMode;
        }

        // Interpret button rotate state
        byte rotorState = stopState & B00000011; // That's the ENC1_PIN_DOWN and ENC1_PIN_UP pin states
        if (rotorState != prevRotorState) { // Check if rotate state has changed
            if (rotorState == cwRotorState[prevRotorState]) // if the current state is the next sate from the cw array - increase bufferedCounts
                bufferedCounts++;
            else if (rotorState == ccwRotorState[prevRotorState]) // if the current state is the next sate from the cw array - decrease bufferedCounts
                bufferedCounts--;
            else
                bufferedCounts = 0; // else reset bufferedCounts

            if (abs(bufferedCounts) == pulsesPerStep) { // All states for rotata UP (CW) or DOWN (CCW) were arrived.
                if (bufferedCounts > 0)
                    result |= ENC_STT_CW; 
                if (bufferedCounts < 0)
                    result |= ENC_STT_CCW; 
                bufferedCounts = 0;
            }
            prevRotorState = rotorState; // Record state for next pulse interpretation
        }
    }

    return(result);

}

int readButtonPinsStates2() {

    int result = 0;

    static byte prevRotorState2 = 0;
    static byte prevButtonMode2 = 0;

    static int bufferedCounts2 = 0;

    byte startState = State(2); // Get current state
    delayMicroseconds(100); // Wait safety bounce time 
    byte stopState = State(2); // Get current state

    if (startState == stopState) { // check if the previous state was stable

        // Interpret button push mode state
        byte buttonMode = stopState & B00000100;
        if (buttonMode != prevButtonMode2) { // Check if button mode has changed
            if (buttonMode)
                result |= ENC_STT_BTN_DOWN;   // If button mode has changed from 0 to 1 (button has pushed down)- Insert ENC_STT_BTN_DOWN to result state   
            prevButtonMode2 = buttonMode;
        }

        // Interpret button rotate state
        byte rotorState = stopState & B00000011; // That's the ENC1_PIN_DOWN and ENC1_PIN_UP pin states
        if (rotorState != prevRotorState2) { // Check if rotate state has changed
            if (rotorState == cwRotorState[prevRotorState2]) // if the current state is the next sate from the cw array - increase bufferedCounts
                bufferedCounts2++;
            else if (rotorState == ccwRotorState[prevRotorState2]) // if the current state is the next sate from the cw array - decrease bufferedCounts
                bufferedCounts2--;
            else
                bufferedCounts2 = 0; // else reset bufferedCounts

            if (abs(bufferedCounts2) == pulsesPerStep) { // All states for rotata UP (CW) or DOWN (CCW) were arrived.
                if (bufferedCounts2 > 0)
                    result |= ENC_STT_CW; 
                if (bufferedCounts2 < 0)
                    result |= ENC_STT_CCW; 
                bufferedCounts2 = 0;
            }
            prevRotorState2 = rotorState; // Record state for next pulse interpretation
        }
    }

    return(result);

}
// Get the suitable bits-
// for BUTTON1 - in PIND register for PINS 0,1,2 (PIND0,PIND1,PIND2)
// for BUTTON2 - in PINB register for pins 14,15,16 (PINB0,PINB1,PINB2)         
byte State (byte buttonNum) {
  if (buttonNum == 1)
    return (((PIND >> ENC1_PIN_UP) & 0x01) | (((PIND >> ENC1_PIN_DOWN) & 0x01) << 1) | (((~PIND >> ENC1_PIN_MODE) & 0x01) << 2));
  else
    return (((PINC >> ENC2_PIN_UP) & 0x01) | (((PINC >> ENC2_PIN_DOWN) & 0x01) << 1) | (((~PINC >> ENC2_PIN_MODE) & 0x01) << 2)); 
    //return (((~PINC >> ENC2_PIN_MODE) & 0x01) << 2);
}

int readButtonPinsStates3() {
  int result = 0;

    static byte prevRotorState = 0;
    static byte prevButtonMode = 0;

    static int bufferedCounts = 0;

    byte startState = State(2); // Get current state
    delayMicroseconds(100); // Wait safety bounce time 
    byte stopState = State(2); // Get current state

    if (startState == stopState) { // check if the previous state was stable

        // Interpret button push mode state
        byte buttonMode = stopState & B00000100;
        if (buttonMode==1)
          result = 8;
         else
         result = 7;
    }
    return result;
  
}
//
void setup() 
// prescaler clock frequency to reduce clock by 2 to get PWM 32K & 16Khz
{
     noInterrupts();//disable interrupts
    CLKPR = _BV(CLKPCE);  // enable change of the clock prescaler
    CLKPR = _BV(CLKPS0);  // divide frequency by 2
    interrupts();  //enable interrupts 
  //Serial.begin(9600);

  /////////////// buttons //////////////////////
  // define Interrupt pins for button 1
  
    
 //////////////// BUTTON1 ////////////////////////
 // Setup BUTTON1 pins as inputs - pins 0,1,2 (PD0,PD1,PD2)
 // PORT D Data Direction Register
 DDRD  &= ~(1 << ENC1_PIN_UP);
 DDRD  &= ~(1 << ENC1_PIN_DOWN);
 DDRD  &= ~(1 << ENC1_PIN_MODE);
 // PORT D Data Register
 PORTD |=  (1 << ENC1_PIN_UP);
 PORTD |=  (1 << ENC1_PIN_DOWN);
 PORTD |=  (1 << ENC1_PIN_MODE);

  //////////////// BUTTON2 ////////////////////////
 // Setup BUTTON2 pins as inputs - pins 14,15,16 (PB0,PB1,PB2)
 
 pinMode(14, INPUT);
 pinMode(15, INPUT);  
 pinMode(16, INPUT); 
 
  //////////////// PWM ////////////////////////
  // define PWM pins for Button1 - 3,11 , timer2
  pinMode(PWM1_OUT_1, OUTPUT);
  pinMode(PWM1_OUT_2, OUTPUT);
  // define PWM Mode to Fast PWM
  //TCCR2A = _BV(COM2A1) | _BV(COM2B1) | _BV(WGM21) | _BV(WGM20);
  TCCR2A = _BV(COM2A1) | _BV(COM2B1) | _BV(WGM21) | _BV(WGM20);
  // define Clock Select Bit of timer2 to 001  - devide the frequency in 1 (No prescaling)
 TCCR2B = _BV(CS20);
 //TCCR2B = _BV(CS01);
  // define PWN duty cycle to 20 = (20/256 * 100)%
  OCR2A = 255;
  OCR2B = 255;

  // define PWM pins for Button1 - 9,10 , timer1
  pinMode(PWM2_OUT_1, OUTPUT);
  pinMode(PWM2_OUT_2, OUTPUT);
  // define PWM Mode to Fast PWM
  TCCR1A = _BV(COM1A1) | _BV(COM1B1) | _BV(WGM10) | _BV(WGM12); //
  // define Clock Select Bit of timer1 to 001  - devide the frequency in 1 (No prescaling)
 //TCCR1B = _BV(CS10);
  TCCR1B = _BV(CS10);//decrease frequency
  // define PWN duty cycle to 20 = (20/256 * 100)%
  OCR1A = 255;
  OCR1B = 255;

 //////////////// LCD ////////////////////////
 lcd.begin(16, 2);              // start the library 
 lcd.setCursor(0,0); 
 lcd.print("RED:"); // Was "Color" print a simple message 
 lcd.setCursor(9,0); 
 lcd.print("WHITE:"); // Was "Master"

} 

// print to LCD warm, cold
void lcdPrintWhiteRed()
{
  String btn1ModeChr = "";
  String btn2ModeChr = "";
  
  if (button1Mode == 0)
     btn1ModeChr = "F";
  else
     btn1ModeChr = "C";

  if (button2Mode == 0)
     btn2ModeChr = "F";
  else
     btn2ModeChr = "C";

 
 
  if((warmPer != prvWarmPer) || (button1Mode != prvButton1Mode) || (button2Mode != prvButton2Mode) || (masterVal != prvMasterVal))
  {        
    lcd.setCursor(0,1);
    lcd.print(btn1ModeChr);
    lcd.print(" ");
    lcd.print(warmPer + BTN1_DELTA_MIN);//Display Red Volume
    lcd.print("%");// was "k" kelvin
    lcd.print("   ");
   
    lcd.setCursor(9,1);
    lcd.print(btn2ModeChr);
    lcd.print(" ");
    lcd.print(masterVal);//Display White volume
    lcd.print("%");
    lcd.print(" ");
    
    pwmChange();
    
    prvWarmPer = warmPer;
    prvButton1Mode = button1Mode;
    prvButton2Mode = button2Mode;
    prvMasterVal = masterVal;
  }
}


void loop() 
{ 

// print White/Red values to LCD
enc_test( );// call enc_test function which reads the knobs and controlles the intensity
//enc_test(2);
lcdPrintWhiteRed();// call lcdPrintWhiteRed
//delay(10);


//lcd.print(millis()/1000);      // display seconds elapsed since power-up 
//lcd.setCursor(0,1);            // move to the begining of the second line 

} 

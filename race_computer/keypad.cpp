#include "keypad.h"
#include "gps.h"
#include "timer.h"
#include <list>
#include "event.h"
#include "raceData.h"
#include "gps.h"
#include "state_machine.h"
#include "display.h"

void startStopBreath(void);
void startStopOff();
void keyDebounce();

Adafruit_NeoKey_1x4 keypad;
volatile bool keyPress=false;
volatile bool startPress=false;
volatile bool startStopKeyPress=false;
int startStopBreathColor=0;
int startStopBreathCount=0;
int startStopBreathDir=1;
bool startStopBreathActive=false;
bool keypadBreathActive=false;
int keypadBreathColor=0;
int keypadBreathCount=0;
int keypadBreathDir=1;
int startStopBlinkColor=0x00FF00;
bool startStopBlinkState=false;
bool startStopBlinkActive=false;
uint8_t buttonState=0;
volatile bool startStopState=true;
volatile bool startLockOut=false;
bool lastStartStopState=true;
volatile bool keysLocked=false;
bool startStopStartsRace=false;
int speedBandSource;
uint32_t buttonColors[4]={0,0,0,0};
//std::list<uint8_t> keyPresses;
class keypadQueue keyPresses;
event_t *breathEvent;
event_t *keypadBreathEvent;
event_t *blinkEvent;
event_t *keyDebounceEvent;
Adafruit_NeoPixel startStop = Adafruit_NeoPixel(1, KEYPAD_LED, NEO_GRB + NEO_KHZ800);

void startStopOff(void) {
  startStop.setPixelColor(0, 0);
  startStop.show(); 
}
void startStopBreath(void) {
  if(startStopBreathDir==1) {
    if(startStopBreathColor<250) {
      startStopBreathColor+=5;
      startStop.setPixelColor(0, 0, startStopBreathColor, 0);
      startStop.show();
    } else {
      if(startStopBreathCount<10) {
        startStopBreathCount++;
      } else {
        startStopBreathDir=0;
        startStopBreathCount=0;
      }
    }
  } else {
    if(startStopBreathColor>10) {
      startStopBreathColor-=5;
      startStop.setPixelColor(0, 0, startStopBreathColor, 0);
      startStop.show();
    } else {
      if(startStopBreathCount<10) {
        startStopBreathCount++;
      } else {
        startStopBreathDir=1;
        startStopBreathCount=0;
      }      
    }
  }
}

void keypadBreath(void) {
  if(keypadBreathDir==1) {
    if(keypadBreathColor<255) {
      keypadBreathColor++;
      setAllButtonColor(((keypadBreathColor<<16)+(keypadBreathColor<<8)+keypadBreathColor)&COLOR_YELLOW);
    } else {
        keypadBreathDir=0;
    }
  } else {
    if(keypadBreathColor>0) {
      keypadBreathColor--;
      setAllButtonColor(((keypadBreathColor<<16)+(keypadBreathColor<<8)+keypadBreathColor)&COLOR_YELLOW);
    } else {
        keypadBreathDir=1;      
    }
  }
}

void keypadStartBreath(void) {
  keypadBreathEvent->active=true;
}

void keypadStopBreath(void) {
  keypadBreathEvent->active=false;
  setAllButtonColor(COLOR_BLACK);
}

void startStopFastBlink(void) {
  startStopBlinkState=!startStopBlinkState;
  if(startStopBlinkState) {
    startStop.setPixelColor(0, startStopBlinkColor);    
  } else {
    startStop.setPixelColor(0, 0); 
  }
  startStop.show();
  return;
}

void startStopStartBreath(void) {
  breathEvent->active=true;
}

void startStopStopBreath(void) {
  breathEvent->active=false;
}

bool startStopIsBreathing(void) {
  return breathEvent->active;
}

void startStopStartBlink(void) {
  blinkEvent->active=true;
}

void startStopStopBlink(void) {
  blinkEvent->active=false;
}

bool startStopIsBlinking(void) {
  return blinkEvent->active;
}

void keypadSetup(void) {
  speedBandSource=SPEED_BAND_SOURCE_LEG;
  pinMode(KEYPAD_START, INPUT_PULLUP);
  pinMode(KEYPAD_INT, INPUT_PULLUP);
  Serial.println("NeoKey start");
  if (! keypad.begin(0x30)) {     // begin with I2C address, default is 0x30
    Serial.println("Could not start NeoKey, check wiring?");
    displayError("NeoKey start error");
    while(1) delay(10);
  }
  Serial.println("NeoKey reset");
  keypad.SWReset();
  //Second start is intentional.  Occasionally the keypad doesn't come out of reset properly
  //at power up.  The first call makes sure we can talk to it and then immediately resets it.  
  //Since we reset it we need to re-init the object too.
  Serial.println("NeoKey start");
  if (! keypad.begin(0x30)) {     // begin with I2C address, default is 0x30
    Serial.println("Could not start NeoKey, check wiring?");
    displayError("NeoKey start error");
    while(1) delay(10);
  }
  Serial.println("NeoKey started!");

  startStop.begin();
  startStop.setBrightness(25);
  startStop.show(); // Initialize all pixels to 'off'

  startStop.setPixelColor(0, 0x808080);
  startStop.show();
  delay(50);
  startStop.setPixelColor(0, 0);
  startStop.show();

  // Pulse all the LEDs on to show we're working
  for (uint16_t i=0; i<keypad.pixels.numPixels(); i++) {
    keypad.pixels.setPixelColor(i, 0x808080); // make each LED white
    keypad.pixels.show();
    delay(50);
  }
  for (uint16_t i=0; i<keypad.pixels.numPixels(); i++) {
    keypad.pixels.setPixelColor(i, 0x000000);
    keypad.pixels.show();
    delay(50);
  }

  attachInterrupt(digitalPinToInterrupt(KEYPAD_START),startPressInt, FALLING);
  attachInterrupt(digitalPinToInterrupt(KEYPAD_INT),keyPressInt, FALLING); 
  new event_t(readKeypad, eventRepeat, true, false, 0, 2, &Serial, "readKeypad");
  breathEvent=new event_t(startStopBreath, eventRepeat, false, false, 0, 1, &Serial, "breathEvent");
  keypadBreathEvent=new event_t(keypadBreath, eventRepeat, false, false, 0, 1, &Serial, "keypadBreathEvent");
  blinkEvent=new event_t(startStopFastBlink, eventRepeat, false, false, 0, 20, &Serial, "blinkEvent");
  keyDebounceEvent=new event_t(keyDebounce, eventSingle, false, false, 0, 100, &Serial, "keyDebounceEvent");
}

void keyPressInt() {
  keyPress=true;
}

void startPressInt() {
  disableInterrupt(KEYPAD_START);
  startPress=true;
  if(startStopStartsRace) {
      if(!race.legInProgress()) {
        TMRx->CH[2].CNTR = 0;
        TMRx->CH[2].CTRL = TMR_CTRL_CM(1) | TMR_CTRL_PCS(2) | TMR_CTRL_LENGTH;
        digitalWriteFast(GPS_INT, LOW);
        timerSeconds=0;
        timer_run=true;
        startLockOut=true;
      } else {
        TMRx->CH[2].CTRL = 0;
        digitalWriteFast(GPS_INT, HIGH);
        timer_run=false;
      }
  }
  keyDebounceEvent->active=true;
}

void readKeypad(void) {
  uint8_t buttons=0;
  if(keyPress) {
    keyPress=false;
    //Theoretically this read can block for up to 50ms, which will block the event timer.  However,
    //there is nothing but the keypad on the I2C bus -- at the moment.  It would take a failure in the
    //keypad to be a problem and/or for some I2C to be called from the main loop.
    buttons = keypad.read();
    if(!keysLocked) {
      if (buttons & KEYPAD_KEY_ENTER) {
        keypad.pixels.setPixelColor(0, 0xFFFFFF);
        buttonState|=KEYPAD_KEY_ENTER; 
      } else {
        keypad.pixels.setPixelColor(0, buttonColors[0]);
        buttonState&=~KEYPAD_KEY_ENTER;
      }
      if (buttons & KEYPAD_KEY_DOWN) {
        keypad.pixels.setPixelColor(1, 0xFFFFFF); 
        buttonState|=KEYPAD_KEY_DOWN; 
      } else {
        keypad.pixels.setPixelColor(1, buttonColors[1]);
        buttonState&=~KEYPAD_KEY_DOWN;
      }
      if (buttons & KEYPAD_KEY_UP) {
        keypad.pixels.setPixelColor(2, 0xFFFFFF);
        buttonState|=KEYPAD_KEY_UP; 
      } else {
        keypad.pixels.setPixelColor(2, buttonColors[2]);
        buttonState&=~KEYPAD_KEY_UP;
      }
      if (buttons & KEYPAD_KEY_ESC) {
        keypad.pixels.setPixelColor(3, 0xFFFFFF); 
        buttonState|=KEYPAD_KEY_ESC; 
      } else {
        keypad.pixels.setPixelColor(3, buttonColors[3]);
        buttonState&=~KEYPAD_KEY_ESC;
      }
      keypad.pixels.show();
    } else {
      buttons=0;
    }
  } 
  //If the interrupt was triggered by pressing the start stop button, then we treat
  //the button as pressed, regardeless of its actual state, until we have been through
  //the readKeypad function once.  This helps debounce the button press and also ensures
  //that the rest of the code registers the press.
  if(startPress) {
    stateMachine.status.flags.startPress=1;
    startPress=false;
    startStopState=0;
    buttons|=KEYPAD_KEY_START_STOP;
  } else {
    //Once the initial press is handled from the interrupt, then we read the actual
    //button state.  This is mainly for dealing with the button LED and whether it
    //should be on or off.  Any actual keypress is registered by the interrupt and
    //startPress flag.
    startStopState=digitalReadFast(KEYPAD_START);    
    if(startStopState!=0 ) {
      stateMachine.status.flags.startPress=0;
      if(!startLockOut) {
        enableInterrupt(KEYPAD_START);
      }
    }    
  }
  if(buttons) {
    keyPresses.push(buttons);   
  }
}

void keyDebounce(void) {
  startLockOut=false;
}

uint8_t getKeyPress(void) {
  uint8_t keys;
  //the keyPadQueue class returns 0 if you pop from an empty queue, but better to explicitly 
  //check for empty and return 0 ourselves.  We can change the class behavior for pop() without
  //breaking other things.  This works because the value returned is a bitmap representing the 
  //pressed buttons with a 1 bit, so 0 is nothing pressed.
  if(keyPresses.empty()) {
    return 0;
  }
  return keyPresses.pop();
}

void setAllButtonColor(uint32_t color) {
  if(!(buttonState & KEYPAD_KEY_ENTER)) {
    keypad.pixels.setPixelColor(0, color); 
  }
  if(!(buttonState & KEYPAD_KEY_DOWN)) {
    keypad.pixels.setPixelColor(1, color); 
  }
  if(!(buttonState & KEYPAD_KEY_UP)) {
    keypad.pixels.setPixelColor(2, color); 
  }
  if(!(buttonState & KEYPAD_KEY_ESC)) {
    keypad.pixels.setPixelColor(3, color); 
  }
  keypad.pixels.show();  
  buttonColors[0]=color;
  buttonColors[1]=color;
  buttonColors[2]=color;
  buttonColors[3]=color;

}

void setButtonColor(uint8_t button, uint32_t color) {
  if (button & KEYPAD_KEY_ENTER) {
    if(!(buttonState & KEYPAD_KEY_ENTER)) {
      keypad.pixels.setPixelColor(0, color); 
    }
    buttonColors[0]=color;
  }
  if (button & KEYPAD_KEY_DOWN) {
    if(!(buttonState & KEYPAD_KEY_DOWN)) {
      keypad.pixels.setPixelColor(1, color); 
    }
    buttonColors[1]=color;
  } 
  if (button & KEYPAD_KEY_UP) {
    if(!(buttonState & KEYPAD_KEY_UP)) {
      keypad.pixels.setPixelColor(2, color);
    }
    buttonColors[2]=color; 
  } 
  if (button & KEYPAD_KEY_ESC) {
    if(!(buttonState & KEYPAD_KEY_ESC)) {
      keypad.pixels.setPixelColor(3, color); 
    }
    buttonColors[3]=color;
  } 
  keypad.pixels.show();
}

void startStopOn(uint32_t color) {
  startStop.setPixelColor(0, color);
  startStop.show(); 
}

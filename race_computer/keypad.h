#ifndef __KEYPAD__
#define __KEYPAD__
#include "bsp.h"
#include "helpers.h"
#include "timer.h"
#include "Adafruit_NeoKey_1x4.h"
#include <Adafruit_NeoPixel.h>

#define KEYPAD_KEY_START_STOP (1 << 4)
#define KEYPAD_KEY_ENTER (1 << 0)
#define KEYPAD_KEY_DOWN (1 << 1)
#define KEYPAD_KEY_UP (1 << 2)
#define KEYPAD_KEY_ESC (1 << 3)

//Lock-free single-producer/single-consumer ring buffer for keypresses.
//Producer (readKeypad, ISR context) writes only head; consumer (getKeyPress,
//main loop) writes only tail.  Capacity is a power of two so indexing uses
//a mask instead of a division.  The producer never blocks and never drops
//due to contention -- only when the buffer is genuinely full.
#define KEYPAD_QUEUE_SIZE 16

class keypadQueue {
  public:
    keypadQueue() : buf{}, head(0), tail(0) {}

    //Called from ISR context (readKeypad).  Never blocks.  Drops only when
    //the buffer is full (KEYPAD_QUEUE_SIZE entries pending).
    void push(uint8_t value) {
      uint32_t h=head;
      uint32_t t=tail;              //consumer index
      if((uint32_t)(h-t)<KEYPAD_QUEUE_SIZE) {
        buf[h&(KEYPAD_QUEUE_SIZE-1)]=value;
        head=h+1;                   //producer-private index, single aligned 32-bit store
      }
    }

    //Called from main loop (stateMachine::run).  Returns 0 if empty.  0 is
    //not a valid key mask (all KEYPAD_KEY_* values are nonzero).
    uint8_t pop(void) {
      uint32_t t=tail;
      uint32_t h=head;              //producer index
      if(t==h) {
        return 0;                   //empty
      }
      uint8_t value=buf[t&(KEYPAD_QUEUE_SIZE-1)];
      tail=t+1;                     //consumer-private index, single aligned 32-bit store
      return value;
    }

    //head and tail are written by exactly one context and read as a single aligned 32-bit
    //load.  
    uint32_t size(void) const {
      return (uint32_t)(head-tail);
    }

    //True when no keypress is pending.
    bool empty(void) const {
      return head==tail;
    }

  private:
    static_assert((KEYPAD_QUEUE_SIZE & (KEYPAD_QUEUE_SIZE-1))==0,
                  "KEYPAD_QUEUE_SIZE must be a power of two: indexing masks "
                  "rather than divides");
    volatile uint8_t buf[KEYPAD_QUEUE_SIZE];
    volatile uint32_t head;          //written only by producer (ISR)
    volatile uint32_t tail;          //written only by consumer (main loop)
};

#define COLOR_RED 0xFF0000
#define COLOR_GREEN 0x00FF00
#define COLOR_BLUE 0x0000FF
#define COLOR_YELLOW 0xFFFF00
#define COLOR_CYAN 0x00FFFF
#define COLOR_PURPLE 0xFF00FF
#define COLOR_WHITE 0xFFFFFF
#define COLOR_BLACK 0x000000

#define SPEED_BAND_SOURCE_DISABLED 0
#define SPEED_BAND_SOURCE_LEG 1
#define SPEED_BAND_SOURCE_RACE 2

//keypad
extern Adafruit_NeoKey_1x4 keypad;
extern volatile bool keyPress;
//extern volatile bool startDebounce;
//extern int debounceCount;
extern volatile bool keysLocked;
extern bool startStopStartsRace;
extern int speedBandSource;

void keyPressInt(void);
void keypadSetup(void);
void startPressInt();
void readKeypad(void);
void keypadUpdate(void);
void startStopStopBreath(void);
void startStopStartBreath(void);
bool startStopIsBreathing(void);
void startStopStopBlink(void);
void startStopStartBlink(void);
bool startStopIsBlinking(void);
void startStopOn(uint32_t color);
void startStopOff(void);
void keypadBreath(void);
void keypadStopBreath(void);
void keypadStartBreath(void);
uint8_t getKeyPress(void);
void setAllButtonColor(uint32_t color);
void setButtonColor(uint8_t button, uint32_t color);
#endif
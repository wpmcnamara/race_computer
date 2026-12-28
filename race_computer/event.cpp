#include "event.h"
#include "timer.h"
#include <Print.h>
#include "state_machine.h"

std::list<event_t *> eventDeleteList;

event::event(void (*eventAction)(void), eventType_t eventType, bool eventActive, bool eventRemove, unsigned long eventCount, unsigned long eventDelay, class usb_serial_class * serialPortPtr=NULL, const char *namePtr=NULL) {
  action=eventAction;
  active=eventActive;
  serialPort=serialPortPtr;
  name=namePtr;
  remove=eventRemove;
  switch(eventType) {
    case eventSingle:
      repeat=false;
      delay=eventDelay;
      count=0;     
      break;
    case eventMultiple:
      repeat=false;
      delay=eventDelay;
      count=eventCount;
      break;
    case eventRepeat:
      repeat=true;
      delay=eventDelay;
      count=0;
      break;
  }
  delayReload=delay;
  countReload=count;
  if(serialPort != NULL && name != NULL) {
    serialPort->print("event creation: ");
    serialPort->println(name);
  }
  intervalTimerAddCallback(this);
}

event::~event() {
  intervalTimerDelCallback(this);
  return;
}

void event::exec(void) {
  if(!active) {
    return;
  }
  if(delay==0 || delay==1) {
    action();
  } else {
    delay--;
    return;
  }
  if(repeat) {
    delay=delayReload;
  } else {
    if(count) {
      delay=delayReload;
      count--;
    } else {
      if(remove) {
        //We are going to queue up removal of this event.  Until it is, we do not want it
        //triggering.
        active=false;
        eventDeleteList.push_back(this);
        stateMachine.status.flags.eventDelete=true;
      } else {
        active=false;
        delay=delayReload;
        count=countReload;
      }
      return;
    }
  }
}

void event::setDelay(unsigned long newDelay) {
  delay=newDelay;
  delayReload=newDelay;
}

//technically staggerAmount can cause delay to wrap, or even end up zero.  For this to happen, 
//delay+staggerAmount would have to be 2^32 event ticks (10ms ticks).  Thats a bit over 497 days,
//a value that is meaningless in the context of events that run on sub second cycles and delays.
void event::stagger(unsigned long staggerAmount) {
  delay+=staggerAmount;
}

//This should be avoided while we are doing timing sensitive activities as it will block all interrupts
//for a "long" period of time.  In reality, it's not that long, but invariably it will occur right when
//the start stop button is pushed and block that interrupt.  Unfortunately, the whole thing needs to be
//protected from the event timer firing since we are actively modifying the event list.  We could just
//diable interrupts for  intervalTimerDelCallback() and eventDeleteList.clear() but if any ISR ever
//added an event, we would still have problems.
void emptyEventDeleteList(void) {
  BLOCK_INTERRUPTS (
    for (std::list<event_t *>::iterator it=eventDeleteList.begin(); it != eventDeleteList.end(); ++it) {
        intervalTimerDelCallback(*it);
        delete(*it);
    }
    eventDeleteList.clear(); 
  );
}
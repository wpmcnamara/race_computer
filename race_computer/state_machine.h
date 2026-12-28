#ifndef __STATE_MACHINE__
#define __STATE_MACHINE__
#include "helpers.h"
#include "bsp.h"

extern class stateMachine stateMachine;

enum stateMachineStatesEnum {
  stateInit,
  stateLoadRaceCheckPoint,
  stateMainMenu,
  stateRaceStart,
  stateDelayedStart,
  stateLegActive,
  stateLegComplete,
  stateRaceComplete,
  stateSelectRace,
  stateSelectRaceLeg,
  stateSaveSelection,
  stateCancelSelection,
  stateNextLeg,
  stateDispSelect,
  stateCheckFirmwareUpdate,
  stateConfirmFirmwareUpdate,
  stateDoFirmwareUpdate,
  stateSetLedBrightness,
  stateSetOledBrightness,
  stateSetScreenBlankTime,
  stateSetLegTimeAdjust,
  stateScreenBlank,
  stateScreenWake,
  stateSaveSettings,
  stateLoadSettings,
  stateEditRaceLeg,
  stateAdjustLegTime,
  stateAdjustLegDistance,
  stateAdjustLegSpeed,
  stateAdjustLegMark,
  stateAdjustLegSave,
  stateAdjustLegRestore,
  stateAdjustLegCaptureValues,
  stateAdjustLegResetValues,
  stateShowSystemInfo,
  stateSetHwVer,
  stateResetAllSettings,
  stateReboot,
  stateSpeedBandSource,
  stateUnknown
};

enum startStopStateEnum {
  stateOff,
  stateOn,
  stateBlink,
  stateBreath
};

enum startStopColorEnum {
  colorBlack,
  colorRed,
  colorBlue,
  colorGreen,
  colorWhite
};

enum speedDeltaEnum {
  speedDeltaNone=0,
  speedDeltaSlow,
  speedDeltaEqual,
  speedDeltaFast
};

typedef enum stateMachineStatesEnum stateMachineStatesEnum_t;
typedef enum startStopStateEnum startStopStateEnum_t;
typedef enum startStopColorEnum startStopColorEnum_t;
typedef enum speedDeltaEnum speedDeltaEnum_t;

union statusUnion {
  uint32_t value;
  struct {
    speedDeltaEnum_t speedDelta:2;
    bool gpsReady:1;
    bool keyPress:1;
    bool delayedStart:1;
    bool legActive:1;
    bool startPress:1;
    bool eventDelete:1;
    uint32_t pack:24;
  } flags;
};

class stateMachine {
  public:
    stateMachine(void);
    void run(void);
    union statusUnion status;
    uint32_t startStopColor;
    startStopStateEnum_t startStopState;
  private:
    stateMachineStatesEnum_t state;
    stateMachineStatesEnum_t lastState;
    union statusUnion lastStatus;
    startStopStateEnum_t lastStartStopState;
};

#endif
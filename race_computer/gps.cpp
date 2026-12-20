#include <SPI.h>
#include "gps.h"
#include "timer.h"
#include "event.h"
#include "raceData.h"
#include "keypad.h"
#include "state_machine.h"
#include "display.h"

//GPS
SFE_UBLOX_GNSS gps;

//global variables
UBX_TIM_TM2_data_t startStopTimeStamp;
UBX_TIM_TM2_data_t timeStamp;

std::vector<double>::iterator speedListInsert;
std::vector<double> speedList;
struct gpsDataStruct gpsData;
event_t *gpsUpdateEvent;

void gpsSetup(void) {
  uint8_t flags;         // Odometer/Low-speed COG filter flags
  uint8_t odoCfg;        // Odometer filter settings
  uint8_t cogMaxSpeed;   // Speed below which course-over-ground (COG) is computed with the low-speed COG filter : m/s * 0.1
  uint8_t cogMaxPosAcc;  // Maximum acceptable position accuracy for computing COG with the low-speed COG filter
  uint8_t velLpGain;     // Velocity low-pass filter level
  uint8_t cogLpGain;     // COG low-pass filter level

  for (int i=0; i<AVG_SPEED_VALUES; i++) {
    speedList.push_back(0.0);
  }
  speedListInsert=speedList.begin();
  //Initialize the global GPS data structure to known values
  gpsData.lat = 0;
  gpsData.lon = 0;
  gpsData.siv = 0;
  gpsData.fix = 0;
  gpsData.gpsTime.hour = 0;
  gpsData.gpsTime.minute = 0;
  gpsData.gpsTime.second = 0;
  gpsData.speed = 0;
  gpsData.distance = 0;

  pinMode(GPS_INT, OUTPUT);
  digitalWrite(GPS_INT, HIGH);
  pinMode(GPS_RESET, OUTPUT);

  //reset GPS module
  digitalWrite(GPS_RESET, LOW);
  delay(50);
  digitalWrite(GPS_RESET, HIGH);
  delay(250);

  if (gps.begin(SPI, GPS_CS, SPI_SPEED) == false)  //Connect to the u-blox module using Wire port
  {
    Serial.println("u-blox GNSS not detected on SPI bus. Please check wiring. Freezing.");
    displayError("GPS not detected");
    while (1);
  }
  Serial.print("NEO-8MU protocol version:");

  gps.getProtocolVersion();
  Serial.print(gps.getProtocolVersionHigh());
  Serial.print(".");
  Serial.println(gps.getProtocolVersionLow());

  gps.getPowerSaveMode(false);
  gps.enableGNSS(true, SFE_UBLOX_GNSS_ID_GPS);
  gps.enableGNSS(true, SFE_UBLOX_GNSS_ID_SBAS);
  gps.enableGNSS(true, SFE_UBLOX_GNSS_ID_QZSS);
  gps.setPortOutput(COM_PORT_SPI, COM_TYPE_UBX);  //Set the SPI port to output UBX only (turn off NMEA noise)

  gps.setAutoTIMTM2callbackPtr(&TIMTM2dataCallback);
  gps.setAutoTIMTM2(true);


    // Disable the jamming / interference monitor
  UBX_CFG_ITFM_data_t jammingConfig; // Create storage for the jamming configuration
  if (gps.getJammingConfiguration(&jammingConfig)) // Read the jamming configuration
  {
    Serial.print("The jamming / interference monitor is ");
    if (jammingConfig.config.bits.enable == 0) // Check if the monitor is already enabled
      Serial.print("not ");
    Serial.println("enabled");

    if (jammingConfig.config.bits.enable == 1) // Check if the monitor is already enabled
    {
      Serial.print("Disabling the jamming / interference monitor: ");
      jammingConfig.config.bits.enable = 0; // Enable the monitor
      if (gps.setJammingConfiguration(&jammingConfig)) // Set the jamming configuration
        Serial.println("success");
      else
        Serial.println("failed!");
    }
  }


  // Create storage for the time pulse parameters
  UBX_CFG_TP5_data_t timePulseParameters;

  // Get the time pulse parameters
  if (gps.getTimePulseParameters(&timePulseParameters) == false) {
    Serial.println("getTimePulseParameters failed! Freezing...");
    displayError("TimePulse Param Error");
    while (1);  // Do nothing more
  }

  // Print the CFG TP5 version
  Serial.print("UBX_CFG_TP5 version: ");
  Serial.println(timePulseParameters.version);
  if (gps.setDynamicModel(DYN_MODEL_AUTOMOTIVE) == false)  
  {
    Serial.println("*** Warning: setDynamicModel failed ***");
  } else {
    Serial.println("Dynamic platform model changed successfully!");
  }

  //By default, the odometer is disabled. We need to enable it.
  //We can enable it using the default settings:
  gps.enableOdometer();

  if (gps.getOdometerConfig(&flags, &odoCfg, &cogMaxSpeed, &cogMaxPosAcc, &velLpGain, &cogLpGain)) {
    flags = UBX_CFG_ODO_USE_ODO;                                                            // Enable the odometer
    odoCfg = UBX_CFG_ODO_CAR;                                                               // Use the car profile (others are RUN, CYCLE, SWIM, CUSTOM)
    Serial.print("cogMaxSpeed: ");
    Serial.println(cogMaxSpeed);
    gps.setOdometerConfig(flags, odoCfg, cogMaxSpeed, cogMaxPosAcc, velLpGain, cogLpGain);  // Set the configuration
  } else {
    Serial.println("Could not read odometer config!");
  }
  gps.resetOdometer();
  gps.setAutoNAVODOcallbackPtr(&gpsODOcallback);  // Enable automatic NAV ODO messages with callback to printODOdata
  gps.setAutoNAVODO(true);

  timePulseParameters.tpIdx = 1;  // Or we could select the TIMEPULSE2 pin instead, if the module has one

  // We can configure the time pulse pin to produce a defined frequency or period
  // Here is how to set the frequency:

  // While the module is _locking_ to GNSS time, turn off output
  timePulseParameters.freqPeriod = 0;              // Set the frequency/period to 0Hz
  timePulseParameters.pulseLenRatio = 0x55555555;  // Set the pulse ratio to 1/3 * 2^32 to produce 33:67 mark:space

  // When the module is _locked_ to GNSS time, make it generate 1kHz
  timePulseParameters.freqPeriodLock = PPS_FREQUENCY;  // Set the frequency/period to 1kHz
  timePulseParameters.pulseLenRatioLock = 0x80000000;  // Set the pulse ratio to 1/2 * 2^32 to produce 50:50 mark:space

  timePulseParameters.flags.bits.active = 1;          // Make sure the active flag is set to enable the time pulse. (Set to 0 to disable.)
  timePulseParameters.flags.bits.lockedOtherSet = 1;  // Tell the module to use freqPeriod while locking and freqPeriodLock when locked to GNSS time
  timePulseParameters.flags.bits.isFreq = 1;          // Tell the module that we want to set the frequency (not the period)
  timePulseParameters.flags.bits.isLength = 0;        // Tell the module that pulseLenRatio is a ratio / duty cycle (* 2^-32) - not a length (in us)
  timePulseParameters.flags.bits.polarity = 1;        // Tell the module that we want the rising edge at the top of second. (Set to 0 for falling edge.)
  timePulseParameters.flags.bits.lockGnssFreq = 1;
  timePulseParameters.flags.bits.gridUtcGnss = 0;  //Time pulse timestamps on UTC timegrid;
  // Now set the time pulse parameters
  if (gps.setTimePulseParameters(&timePulseParameters) == false) {
    Serial.println("setTimePulseParameters failed!");
  } else {
    Serial.println("Success!");
  }

  gps.setAutoPVTcallbackPtr(&gpsNAVcallback);
  gps.setAutoPVT(true);  //Tell the GNSS to "send" each solution

  //Rate functions are a bit confusing in the library.  Measurement rate function takes a
  //period in milliseconds to set the rate.  The message rate functions take a divisor and
  //generate a message for every 1/n measurements.
  //Generate measurements every 50ms (20Hz)
  gps.setMeasurementRate(50);
  //Generate Nav, PVT, TIM, and ODO messages for every measurement
  gps.setNavigationRate(1);
  gps.setAutoPVTrate(1);
  gps.setAutoTIMTM2rate(1);
  gps.setAutoNAVODOrate(1);
  gpsUpdateEvent=new event_t(gpsUpdate, eventRepeat, true, false, 0, 5, &Serial, "gpsUpdate");
}

void TIMTM2dataCallback(UBX_TIM_TM2_data_t *ubxDataStruct) {
  double ts;
  double startDelay;
  double mark;

  Serial.println("GPS TIMTM2dataCallback");  
  if (ubxDataStruct->flags.bits.newFallingEdge) {
    ts= (ubxDataStruct->wnF * 604800000.0) + ubxDataStruct->towMsF;
    Serial.println("Falling edge");
    Serial.printf("ts: %f\n", ts);
    if (!race.legInProgress()) {
      keysLocked=true;
      //save the start time stamp.  We may adjust this later if we are delaying start to
      //align with a timing mark.
      race.startTs(ts, milliseconds);
      //check to see if we are aligning the start to a timing mark.
      //if not then we just start the race timing on button push.  If we
      //are aligning timing the we have to check the various scenarios to
      //figure out how long to wait before beginning timing.
      if (race.startMark(milliseconds) == 0) {
        race.timerOffset(0, milliseconds);
        race.raceLegStart();
      } else {
        mark = fmod(ts,race.startMark(milliseconds));
        //calculate the delay before next starting mark, in milliseconds.  This will be invalid if the button
        //was pushed exactly on the current starting mark, but that will be handled in a special case.
        startDelay = race.startMark(milliseconds) - mark;
        //calculate the possible timing delay based on whether the button push was
        //exactly on the second or not.
        if (mark == 0) {
          //We managed to push the start button exactly on the timing mark, so start
          //the race.
          race.raceLegStart();
        } else {
          //delay the start of timing until the next timing mark.  Adjust the start timestamp
          //to align with that mark;
          race.startTs(ts+startDelay, milliseconds);
          race.delayedStart(true);
          stateMachine.status.flags.delayedStart=true;
          race.timerOffset(startDelay, milliseconds);
          //event tick rate is 100Hz (every 10ms).  Scale the millisecond delay to the nearest 10ms
          //tick.  This really just controls when the display begins updating.  The actual start time was
          //adjusted to the millisecond above.
          delayedStartEvent->setDelay(startDelay / 10);
          delayedStartEvent->active = true;
        }
      }
    } else {
      Serial.println("Falling edge received while race in progress");
    }
  }
  if (ubxDataStruct->flags.bits.newRisingEdge) {
    ts= (ubxDataStruct->wnR * 604800000.0) + ubxDataStruct->towMsR;
    Serial.println("Rising edge");
    Serial.printf("ts: %f\n", ts);
    if(race.legInProgress()) {
      race.endTs(ts, milliseconds);
      keysLocked=false;
      race.raceLegStop();
      //Zero out speed values so that we don't have stale data if we start a new leg.
      for (int i=0; i<AVG_SPEED_VALUES; i++) {
        speedList[i]=0;
      } 
    } else {
      Serial.println("Rising edge received while idle");
    }
  }
}

void gpsUpdate(void) {
  if(SPILock) {
    Serial.println("gpsUpdate: SPI Collision");
    return;
  }
  //if something else is using the SPI bus, we don't want to try to use it.  We'll just skip this update and try again next time.
  //In reality, the only other things on the SPI bus are the LED and OLEDs.  The main program loop can touch the OLED and LED 
  //brightness which would involve SPI writes.  We don't want to collide there.
  doSPILock();
  gps.checkUblox();
  gps.checkCallbacks();
  doSPIUnlock();
}

void gpsODOcallback(UBX_NAV_ODO_data_t *ubxDataStruct) {
  double elapsedTime;
  //if(timer_run)
  //  Serial.println("GPS gpsODOcallback");
  //GPS reports distance in meters.  We convert to millimeters for internal use.
  gpsData.distance = (double)ubxDataStruct->distance*1000.0L;
  //Since we have an updated distamce, if we have a race in progress, then we should update
  //the average race stats since everything is based on time and distance travelled.
  //distance is in meters.  Time is in seconds.  We only update things when the race timer is running.  This 
  //keeps us from adding the the distance if there is a delay between hitting the start/stop button and recieving
  //the time mark from the GPS.
  if (race.legInProgress() && timer_run) {
    elapsedTime = getTimeStamp();
    race.updateRunning(elapsedTime, gpsData.distance);
  }
}

void gpsNAVcallback(UBX_NAV_PVT_data_t *ubxDataStruct) {
  double avgSpeed=0;
  //if(timer_run)
  //  Serial.println("GPS gpsNAVcallback");
  gpsData.fix = ubxDataStruct->fixType;
  gpsData.siv = ubxDataStruct->numSV;
  gpsData.lat = ubxDataStruct->lat / 10000000.0;
  gpsData.lon = ubxDataStruct->lon / 10000000.0;
  gpsData.fixValid=ubxDataStruct->flags.bits.gnssFixOK;
  gpsData.gpsTime.hour = ubxDataStruct->hour;
  gpsData.gpsTime.minute = ubxDataStruct->min;
  gpsData.gpsTime.second = ubxDataStruct->sec;
  gpsData.gpsTime.millis = ubxDataStruct->nano / 1000000;
  gpsData.timeValid=ubxDataStruct->valid.bits.validTime;

  //If time is valid then update the system time with GPS time.  This will keep system time in sync with GPS time, down
  //to within about 70ms -- 20Hz GPS update rate plus 10ms event tick plus 10ms max event tick execution.  System time
  //is only used for the clock on the main menu display.  It is not used for anything timing critical.  When a race leg
  //is in progress, well just let system time free-run as we aren't displaying it and no need to burn cycles updating it
  //every GPS update.
  if(gpsData.timeValid && !race.legInProgress()) {
    setTime(gpsData.gpsTime.hour, gpsData.gpsTime.minute, gpsData.gpsTime.second , ubxDataStruct->day, ubxDataStruct->month, ubxDataStruct->year);
  }
  //speed is reported in mm/s.  This is the same value as us/ms that is used for internal
  //speed representation, so we don't have to do any scaling or other conversions.
  //If we aren't actively tracking a leg, then force the speed to zero.  This keeps
  //the speed display from bouncing around at small values due to GPS wander.
  //We maintain a list of the last <n> speed values and calculate the avarage as the
  //current speed.  This is a tradeoff between absolute accurracy and rapid fluctuation of
  //displayed speed due to GPS variation.

  //We only update things when the race timer is running.  This 
  //keeps us from adding the the distance if there is a delay between hitting the start/stop button and recieving
  //the time mark from the GPS.
  if (race.legInProgress() && timer_run) {
    //GPS reports speed in integer mm/s. We need to convert to double mm/ms  
    (*speedListInsert)=((double)ubxDataStruct->gSpeed)/1000.0;
    speedListInsert++;
    if(speedListInsert==speedList.end()) {
      speedListInsert=speedList.begin();
    }
    for (int i=0; i<AVG_SPEED_VALUES; i++) {
      avgSpeed+=speedList[i];
    }
    avgSpeed/=AVG_SPEED_VALUES;
    gpsData.speed = avgSpeed;
  } else {
    gpsData.speed = 0;
  }
  if(gpsData.fix==3 || gpsData.fix==4) {
    stateMachine.status.flags.gpsReady=true;
  } else {
    stateMachine.status.flags.gpsReady=false;
  }
}

struct gpsDataStruct *getGpsData(void) {
  return (&gpsData);
}
orcTime_t *getGpsTime(void) {
  return (&gpsData.gpsTime);
}

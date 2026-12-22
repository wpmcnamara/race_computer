#include "storage.h"
#include "display.h"
#include <ArduinoJson.h>
#include "keypad.h"
#include "time_date.h"
//setup global objects on the board.
// set up variables using the SD utility library functions:
SdFat32 sdCard;
//SdVolume volume;
bool sdCardPresent;

void storageSetup(void) {
  unsigned int size;
  unsigned int sizeMB;
  if (!sdCard.begin(SdSpiConfig(SDCARD_CS, DEDICATED_SPI, SD_SCK_MHZ(8), &SPI1))) { 
    sdCardPresent=false; 
    if (sdCard.card()->errorCode()) { 
      Serial.println("initialization failed. Things to check:");
      Serial.println("* is a card inserted?");
      Serial.println("* is your wiring correct?");
      Serial.println("* did you change the chipSelect pin to match your shield or module?");
      Serial.printf("errorCode: 0x%0X\n",int(sdCard.card()->errorCode()));
      Serial.printf("errorData: 0x%0X\n",int(sdCard.card()->errorData()));
      return;
    }
    Serial.println("Can't determine error type\n");
    return;
  } else {
   Serial.println("Wiring is correct and a card is present.");
   sdCardPresent=true;
  }
  if (sdCard.fatType() == 0) {
    Serial.println("Can't find a valid FAT16/FAT32/exFAT partition.\n");
    return;
  }
  size = sdCard.card()->sectorCount();
  if (size == 0) {
    Serial.println("Can't determine the card size.\n");
    return;
  }
  sizeMB = 0.000512 * size + 0.5;
  Serial.printf("Card size: %d\n", sizeMB);
  if (sdCard.fatType() <= 32) {
    Serial.printf("Volume is FAT%d", int(sdCard.fatType()));
  } else {
    Serial.println("Volume is exFAT");
  }
  Serial.printf(", Cluster size (bytes): %d\n", sdCard.vol()->bytesPerCluster());

  Serial.println("Files found (date time size name):");
  sdCard.ls(LS_R | LS_DATE | LS_SIZE);

  return;
}

void saveSettings(void) {
  JsonDocument doc;
  JsonArray oledDisp;
  File32 settings;
  if(!sdCardPresent) {
    Serial.println("No SD card.  Unable to save settings.");
    return;
  }
  if(!sdCard.exists("orrc")) {
    return;
  }
  Serial.println("Saving settings...");
  doc["displayTimeout"]=displayTimeout;
  doc["oledBrightness"]=oledBrightness;
  doc["ledBrightness"]=ledBrightness;
  oledDisp=doc["oledDisp"].to<JsonArray>();
  oledDisp[0]=OLEDDisplayActive[0];
  oledDisp[1]=OLEDDisplayActive[1];
  oledDisp[2]=OLEDDisplayActive[2];
  oledDisp[3]=OLEDDisplayActive[3];
  doc["ledDisp"]=LEDDisplayActive;
  doc["adjustLegTime"]=autoAdjustLegTime;
  doc["speedBandSource"]=speedBandSource;
  doc["timezone"]=timeDateSettings.getTzIndex();
  if(sdCard.exists("orrc/system/settings.yml")) {
    Serial.println("clearing saved settings");
    sdCard.remove("orrc/system/settings.yml");
  }
  settings=sdCard.open("orrc/system/settings.yml", FILE_WRITE);
  if(!settings) {
    Serial.println("Settings open failed");
    return;
  }
  serializeYml(doc, settings);
  serializeYml(doc, Serial);
  Serial.println();
  settings.close();

};

void loadSettings(void) {
  JsonDocument doc;
  JsonArray oledDisp;
  File32 settings;
  DeserializationError error;
  unsigned char *buffer;
  uint32_t len;
  if(!sdCardPresent) {
    Serial.println("No SD card.  Unable to load saved settings");
    return;
  }
  if(!sdCard.exists("orrc/system/settings.yml")) { 
    Serial.println("No settings file found.");
    return;
  }  
  Serial.println("Found settings file");
  settings=sdCard.open("orrc/system/settings.yml");
  len=settings.fileSize();
  Serial.printf("file size: %d\n", len);
  buffer=(unsigned char *)malloc(len+1);
  //something went very wrong.  Need to add a message to display to one of the OLEDs, to give some
  //idea of what the failure was, but at this point, we can't continue.
  if(buffer==0) {
    Serial.println("malloc failed!");
    while(1);
  }
  len=settings.read(buffer, len);
  buffer[len]=0;
  settings.close();

  error=deserializeYml(doc, (const char *)buffer);
  free(buffer);
  if (error) {
    Serial.println("deserialization error");
    Serial.println(error.c_str());
    return;
  }
  if(!doc["displayTimeout"].isNull()) {
    displayTimeout=doc["displayTimeout"].as<uint8_t>();
    Serial.printf("displayTimeout=%d\n", displayTimeout);
  }
  if(!doc["oledBrightness"].isNull()) {
    oledBrightness=doc["oledBrightness"].as<uint8_t>();
    Serial.printf("oledBrightness=%d\n", oledBrightness);
    oledDisp1.setContrast(oledBrightness);
    oledDisp2.setContrast(oledBrightness);
    oledDisp3.setContrast(oledBrightness);
    oledDisp4.setContrast(oledBrightness);
  }
  if(!doc["ledBrightness"].isNull()) {
    ledBrightness=doc["ledBrightness"].as<uint8_t>();
    Serial.printf("ledBrightness=%d\n", ledBrightness);
    ledDisp.Set_Brightness(ledBrightness);
  }
  if(!doc["oledDisp"].isNull()) {
    oledDisp=doc["oledDisp"].as<JsonArray>();
    OLEDDisplayActive[0]=oledDisp[0].as<int>();
    Serial.printf("OLED Display 1=%d\n", OLEDDisplayActive[0]);
    if(OLEDDisplayActive[0]<OLEDDispFuncMinValue || OLEDDisplayActive[0] >= OLEDDispFuncMaxValue) {
      Serial.printf("  Invalid function for OLED Display 1, resetting to default.");
      OLEDDisplayActive[0]=GPSSpeedLarge;
    }
    OLEDDisplayActive[1]=oledDisp[1].as<int>();
    Serial.printf("OLED Display 2=%d\n", OLEDDisplayActive[1]);
    if(OLEDDisplayActive[1]<OLEDDispFuncMinValue || OLEDDisplayActive[1] >= OLEDDispFuncMaxValue) {
      Serial.printf("  Invalid function for OLED Display 2, resetting to default.");
      OLEDDisplayActive[1]=LegDistRemainLarge;
    }
    OLEDDisplayActive[2]=oledDisp[2].as<int>();
    Serial.printf("OLED Display 3=%d\n", OLEDDisplayActive[2]);
    if(OLEDDisplayActive[2]<OLEDDispFuncMinValue || OLEDDisplayActive[2] >= OLEDDispFuncMaxValue) {
      Serial.printf("  Invalid function for OLED Display 3, resetting to default.");
      OLEDDisplayActive[2]=LegDeltaTimeLarge;
    }
    OLEDDisplayActive[3]=oledDisp[3].as<int>();
    Serial.printf("OLED Display 4=%d\n", OLEDDisplayActive[3]);
    if(OLEDDisplayActive[3]<OLEDDispFuncMinValue || OLEDDisplayActive[3] >= OLEDDispFuncMaxValue) {
      Serial.printf("  Invalid function for OLED Display 4, resetting to default.");
      OLEDDisplayActive[3]=TurnPoints;
    }
  }
  if(!doc["ledDisp"].isNull()) {  
    LEDDisplayActive=doc["ledDisp"].as<int>();
    Serial.printf("LED Display=%d\n", LEDDisplayActive);
    if(LEDDisplayActive<LEDDispFuncMinValue || LEDDisplayActive>=LEDDispFuncMaxValue) {
      Serial.printf("  Invalid function for LED Display, resetting to default.");      
      LEDDisplayActive=LegDeltaSpeed;
    }
  }
  if(!doc["adjustLegTime"].isNull()) {  
    autoAdjustLegTime=doc["adjustLegTime"].as<bool>();
    Serial.printf("Auto Adjust Leg Time=%d\n", autoAdjustLegTime);
  }
  if(!doc["speedBandSource"].isNull()) {  
    speedBandSource=doc["speedBandSource"].as<int>();
    Serial.printf("Speed Band Comparison Source=%d\n", speedBandSource);
    if(speedBandSource!=SPEED_BAND_SOURCE_DISABLED && 
      speedBandSource!=SPEED_BAND_SOURCE_LEG && 
      speedBandSource!=SPEED_BAND_SOURCE_RACE) {
      Serial.println("Invalid Speed Band source.  Disabling");
      speedBandSource=SPEED_BAND_SOURCE_DISABLED;
    }
  }  
  if(!doc["timezone"].isNull()) {
    timeDateSettings.setTzIndex(doc["timezone"].as<int8_t>());
    Serial.printf("timezone index=%d\n", timeDateSettings.getTzIndex());
  }

};

void logRace(raceData_t *race, uint8_t type) {
  bool ret;
  bool writeHeader=false;
  char * buffer;
  char legStr[]="leg";
  char raceStr[]="race";
  String descr="";
  char *entryType;
  float targetTime=0;
  float targetSpeed=0;
  float targetDistance=0;
  float driveDistance=0;
  float driveSpeed=0;
  float adjustedTargetTime=0;
  float adjustedDriveSpeed=0;
  float eolTargetTime=0;
  float eolTargetSpeed=0;
  float eolTargetDistance=0;
  float eolDriveDistance=0;
  float eolDriveAvgSpeed=0;
  float targetDistanceComplete=0;
  float driveDistanceComplete=0;
  float actualDistanceComplete=0;
  float distanceComplete=0;
  float distanceRemaining=0;
  float eolDistanceRemaining=0;
  float targetTimeComplete=0;
  float timeComplete=0;
  float time=0;
  float averageSpeed;
  float adjustedAverageSpeed;
  float speedDelta;
  float eolSpeedDelta;
  float timeDelta;
  double startTs;
  double endTs;

  File32 logFile;
  Serial.println("Enter: logRace()");
  //Guard against NULL activeLeg or activeRace.  Given the call chain for this function, this should
  //absolutely never occur, but that's why we check for these things.  
  if(race->activeLeg==NULL) {
    Serial.println("activeLeg==NULL.  This should never happen.");
    return;
  }
  if(race->activeRace==NULL) {
    Serial.println("activeRace==NULL.  This should never happen.");
    return;
  }
  if(!sdCardPresent) {
    Serial.println("No SD card.  Unable to log race leg");
    return;
  }
  if(!sdCard.exists("orrc/logs")) {
    ret=sdCard.mkdir("orrc/logs");
    if(!ret) {
      Serial.println("error creating orrc/logs");
      return;
    }
  }  
  if(!sdCard.exists("orrc/logs/race_log.csv")) {
    writeHeader=true;
  }
  if(!logFile.open("orrc/logs/race_log.csv", O_WRITE | O_APPEND | O_CREAT)) {
    Serial.println("Error opening log file");
    return;
  }
  if(writeHeader) {
    Serial.println("logRace():  writeHeader");
    logFile.write("type,description,targetTime,targetSpeed,targetDistance,driveDistance,driveSpeed,adjustedTargetTime,adjustedDriveSpeed,EOL targetTime,EOL targetSpeed,EOL targetDistance,\
      EOL driveDistance,EOL driveAvgSpeed,targetDistanceComplete,driveDistanceComplete,actualDistanceComplete,distanceComplete,distanceRemaining,EOL distanceRemaining,\
      targetTimeComplete,timeComplete,time,averageSpeed,adjustedAverageSpeed,speedDelta,EOL speedDelta,timeDelta,startTS,endTS\n");
  }
  
  if(type==0) {
    Serial.println("logRace():  type==0");
    entryType=legStr;
    descr=race->activeLeg->descr();
    targetTime=race->activeLeg->targetTime(seconds);
    targetSpeed=race->activeLeg->speed(imperial);
    targetDistance=race->activeLeg->distance(imperial);
    driveDistance=race->activeLeg->driveDistance(imperial);
    driveSpeed=race->activeLeg->driveSpeed(imperial);
    adjustedTargetTime=race->legTargetTime(seconds);
    adjustedDriveSpeed=race->legAdjustedTargetSpeed(imperial);
    eolTargetTime=targetTime;
    eolTargetSpeed=targetSpeed;
    eolTargetDistance=targetDistance;
    eolDriveDistance=driveDistance;
    eolDriveAvgSpeed=driveSpeed;
    targetDistanceComplete=targetDistance;
    driveDistanceComplete=driveDistance;
    actualDistanceComplete=race->legDistanceComplete(imperial);
    distanceComplete=actualDistanceComplete;
    distanceRemaining=race->legDistanceRemaining(imperial);
    eolDistanceRemaining=distanceRemaining;
    time=race->legTime(seconds);
    targetTimeComplete=race->activeLeg->targetTime(seconds);
    timeComplete=time;
    averageSpeed=race->legAverageSpeed(imperial);
    adjustedAverageSpeed=race->legAdjustedAverageSpeed(imperial);
    speedDelta=race->legSpeedDelta(imperial);
    eolSpeedDelta=speedDelta;
    timeDelta=race->legTimeDelta(seconds);
    startTs=race->startTs(seconds);
    endTs=race->endTs(seconds);
  } else {
    Serial.println("logRace():  type==1");
    entryType=raceStr;
    descr=race->activeRace->descr;
    targetTime=race->activeRace->targetTime(seconds);
    targetSpeed=race->activeRace->speed(imperial);
    targetDistance=race->activeRace->distance(imperial);
    driveDistance=race->activeRace->driveDistance(imperial);
    driveSpeed=race->activeRace->driveSpeed(imperial);
    adjustedTargetTime=targetTime;
    adjustedDriveSpeed=driveSpeed;
    eolTargetTime=race->activeLeg->raceLegEndTargetTime(seconds);
    eolTargetSpeed=race->activeLeg->raceLegEndAvgSpeed(imperial);
    eolTargetDistance=race->activeLeg->raceLegEndTargetDistance(imperial);
    eolDriveDistance=race->activeLeg->raceLegEndDriveDistance(imperial);
    eolDriveAvgSpeed=race->activeLeg->raceLegEndDriveAvgSpeed(imperial);
    targetDistanceComplete=race->raceTargetDistanceComplete(imperial);
    driveDistanceComplete=race->raceDriveDistanceComplete(imperial);
    actualDistanceComplete=race->raceActualDistanceComplete(imperial);
    distanceComplete=race->raceDistanceComplete(imperial);
    distanceRemaining=race->raceDistanceRemaining(imperial);
    eolDistanceRemaining=race->raceLegEndDistanceRemaining(imperial);
    time=race->raceTime(seconds);
    targetTimeComplete=race->raceTargetTimeComplete(seconds);
    timeComplete=race->raceTimeComplete(seconds);
    averageSpeed=race->raceAverageSpeed(imperial);
    adjustedAverageSpeed=race->raceAdjustedAverageSpeed(imperial);
    speedDelta=race->raceSpeedDelta(imperial);
    eolSpeedDelta=race->raceLegEndSpeedDelta(imperial);
    timeDelta=race->raceTimeDelta(seconds);
    startTs=0;
    endTs=0;
  }
  Serial.println("logRace():  allocate and fill buffer");
  buffer=(char *)malloc(384);
  //If the allocation fails, we can safely bail out here and just not log the race entry.  Right now, it would
  //be a silent error, will the race/leg entry missing from the log and no info on why or what happened.  
  //figuring out how to handle that is a future issue.  Right now, lets just make sure we don't crash.
  if(buffer==nullptr) {
    Serial.println("Malloc failed: unable to log race entry");
    logFile.sync();
    logFile.close();
    return;
  }
  //note that we handle a comma (,) in the race/leg description but a double quote (") will still break things. 
  //Need to handle this somehow -- probably best to sanitize or error at race loading rather than here.
  snprintf(buffer, 384, "%s,\"%s\",%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f,%0.03f\n",
    entryType,
    descr.c_str(),
    targetTime,
    targetSpeed,
    targetDistance,
    driveDistance,
    driveSpeed,
    adjustedTargetTime,
    adjustedDriveSpeed,
    eolTargetTime,
    eolTargetSpeed,
    eolTargetDistance,
    eolDriveDistance,
    eolDriveAvgSpeed,
    targetDistanceComplete,
    driveDistanceComplete,
    actualDistanceComplete,
    distanceComplete,
    distanceRemaining,
    eolDistanceRemaining,
    targetTimeComplete,
    timeComplete,
    time,
    averageSpeed,
    adjustedAverageSpeed,
    speedDelta,
    eolSpeedDelta,
    timeDelta,
    startTs,
    endTs
  );
  Serial.println("logRace():  start write");
  logFile.write(buffer, strlen(buffer));
  logFile.sync();
  logFile.close();
  Serial.println("logRace():  end write");

  free(buffer);
  Serial.println("Exit: logRace()");
}

void resetSettings(void) {
  bool ret;
  if(!sdCardPresent) {
    Serial.println("No SD card.  Unable to to reset settings");
    return;
  }
  if(sdCard.exists("orrc/system/settings.yml")) {
    Serial.println("clearing saved settings");
    
    ret=sdCard.remove("orrc/system/settings.yml");
    if(ret) {
      Serial.println("success");
    } else {
      Serial.println("fail");
      sdCard.errorPrint(&Serial);
      printSdErrorText(&Serial, sdCard.sdErrorCode());
    }
  }
}
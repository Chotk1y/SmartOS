#pragma once
/*
  SmartOS BLE — iOS / CoreBluetooth
  Advertise: SmartOS-CYD

  Service  SOS_SVC
  RX write  SOS_RX   phone -> device
  TX notify SOS_TX   device -> phone
  INFO read SOS_INFO JSON snapshot
*/

#define SOS_DEVICE_NAME "SmartOS-CYD"

#define SOS_SVC  "A1B20001-C0DE-4F00-9A11-534D4152544F"
#define SOS_RX   "A1B20002-C0DE-4F00-9A11-534D4152544F"
#define SOS_TX   "A1B20003-C0DE-4F00-9A11-534D4152544F"
#define SOS_INFO "A1B20004-C0DE-4F00-9A11-534D4152544F"

/*
  Phone -> device (SOS_RX):
    plain text
    CMD:PLAY | CMD:PAUSE | CMD:NEXT | CMD:PREV | CMD:STOP
    CMD:HOME | CMD:STATUS | CMD:SCR:<name>
    CMD:BRIGHT:<0-255>
    CMD:VOLUME:<0-255>
    CMD:NOWPLAYING:<title>|<artist>|<playing 0/1>
    WIFI:<ssid>|<password>
    WIFI:SCAN
    WIFI:CLEAR
    CALL:<number>
    HANGUP

  Device -> phone (SOS_TX):
    ACK:...
    MSG:...
    STATUS:{json}
    WIFI_LIST:<ssid>|<rssi>;...
    EVT:WIFI_OK | EVT:WIFI_FAIL | EVT:CALL:<n> | EVT:BLE_CONNECTED
*/

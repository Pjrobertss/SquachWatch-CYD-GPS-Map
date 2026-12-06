// SquachWatch-CYD — GPS screen: everything the module is saying, on one page.
// Reached from the WARDRIVE page's GPS row (CYD_GPS builds).
//
// The status and the position large at the top, then the readings: accuracy,
// altitude, speed, heading, satellites, GPS time, how fresh the fix is. Last,
// the wire itself -- the pin, the speed found, bytes and sentences -- because
// on the day a module is first soldered on, "is anything arriving at all" is
// the question, and the answer belongs on the screen rather than the console.
//
// Drawing only: main.cpp owns the UART and hands over what it knows of it.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

// What main.cpp knows about the wire that the parser does not.
struct GpsLink {
    int8_t      pin        = -1;      // the RX pin being listened on; -1: none (I2C, or no UART)
    uint32_t    baud       = 0;       // the speed being tried, or the one that worked
    uint32_t    bytes      = 0;       // raw bytes off the pin since boot
    uint32_t    firstFixMs = 0;       // millis() of the first real fix this boot; 0: none yet
    const char* wardrive   = "OFF";   // the wardrive log's state, in a word or two
    uint32_t    wifiRows   = 0;       // written this drive
    uint32_t    bleRows    = 0;
};

void uiGpsInit(TFT_eSPI& t);
void uiGpsTick(TFT_eSPI& t, uint32_t now, const GpsLink& link);
// The MAP button, top right.
bool uiGpsMapHit(TFT_eSPI& t, int x, int y);

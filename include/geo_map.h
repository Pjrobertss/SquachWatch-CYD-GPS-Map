// SquachWatch-CYD — what the MAP screen draws: where the board has been, and
// where each device was caught.
//
// THE TRAIL. A point every TRAIL_STEP_M of movement. When the buffer is full
// every other point goes and the step doubles, so a long drive is kept whole
// at a coarser grain rather than its start being forgotten.
//
// THE PINS. One per device per place. A device seen again within
// PIN_MERGE_M of its pin is the same pin, and the pin moves to wherever the
// signal was STRONGEST -- the best guess at where the thing actually is,
// since the board only knows where it was itself. Seen further away, it is a
// new pin: a tracker riding along leaves a chain of them down the route,
// which is the picture that matters.
//
// Pure arithmetic over what it is fed (host-tested); main.cpp feeds it from
// loop() once a second, from the fresh fix and the detection log. RAM only
// (PSRAM where the board has it; see geo_map.cpp): the SD log is the record
// that survives a restart.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace GeoMap {

static const uint16_t TRAIL_N      = 720;   // points kept (8 bytes each)
static const uint16_t TRAIL_STEP_M = 10;    // the first step; doubles as the trail thins
static const uint16_t TRAIL_MAX_M  = 1280;  // ...up to this
static const uint8_t  PIN_N        = 128;   // pins kept; the stalest goes first
static const uint16_t PIN_MERGE_M  = 150;   // closer than this to its pin: the same pin

struct Point { int32_t lat7, lon7; };

struct Pin {
    int32_t     lat7, lon7;   // where the signal was strongest
    uint32_t    firstMs, lastMs;
    uint8_t     mac[6];
    uint8_t     type;         // DetectionType
    int8_t      rssi;         // the strongest
    uint16_t    seen;         // seconds it was heard here (one per feed it was in)
    const char* vendor;       // a constant from the signature tables, or nullptr
    char        name[20];
};

void reset();

// A fresh position. Adds a trail point once the board has moved a step.
void noteFix(int32_t lat7, int32_t lon7);
// A device heard just now, with the board at lat7/lon7.
void noteSighting(const uint8_t mac[6], uint8_t type, int8_t rssi, const char* vendor,
                  const char* name, int32_t lat7, int32_t lon7, uint32_t nowMs);

uint16_t trailCount();
Point    trailAt(uint16_t i);    // 0 = oldest
uint16_t trailStepM();           // the step the trail is keeping now
uint8_t  pinCount();
const Pin& pinAt(uint8_t i);     // in no particular order

// b relative to a, in metres east and north. Flat-earth about a's latitude:
// within a fraction of a percent across the tens of km a map screen spans.
void  offsetM(int32_t lat7a, int32_t lon7a, int32_t lat7b, int32_t lon7b, float& eastM, float& northM);
float distanceM(int32_t lat7a, int32_t lon7a, int32_t lat7b, int32_t lon7b);

}  // namespace GeoMap

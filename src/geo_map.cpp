// SquachWatch-CYD — the MAP screen's trail and pins. See geo_map.h.
#include "geo_map.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#if defined(ARDUINO_ARCH_ESP32)
#include <esp_heap_caps.h>
#endif

namespace GeoMap {

namespace {
// Off the internal heap where there is PSRAM (the S3 boards): 12 KB the radios
// would rather have. A board without it keeps a quarter of each, from the
// heap; with no memory at all the map just stays empty.
Point*   s_trail = nullptr;
Pin*     s_pins  = nullptr;
uint16_t s_trailCap = 0;
uint8_t  s_pinCap = 0;
uint16_t s_trailN = 0;
uint16_t s_step = TRAIL_STEP_M;
uint8_t  s_pinN = 0;

bool ready() {
    static bool tried = false;
    if (tried) return s_trail && s_pins;
    tried = true;
#if defined(ARDUINO_ARCH_ESP32)
    s_trail = (Point*)heap_caps_malloc(sizeof(Point) * TRAIL_N, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    s_pins  = (Pin*)heap_caps_malloc(sizeof(Pin) * PIN_N, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (s_trail && s_pins) { s_trailCap = TRAIL_N; s_pinCap = PIN_N; return true; }
    free(s_trail); free(s_pins);
    s_trail = (Point*)malloc(sizeof(Point) * (TRAIL_N / 4));
    s_pins  = (Pin*)malloc(sizeof(Pin) * (PIN_N / 4));
    if (s_trail && s_pins) { s_trailCap = TRAIL_N / 4; s_pinCap = PIN_N / 4; return true; }
    free(s_trail); free(s_pins); s_trail = nullptr; s_pins = nullptr;
    return false;
#else
    static Point trail[TRAIL_N];
    static Pin   pins[PIN_N];
    s_trail = trail; s_pins = pins; s_trailCap = TRAIL_N; s_pinCap = PIN_N;
    return true;
#endif
}

// Every other point, keeping the newest: the trail at twice the step.
void thin() {
    uint16_t w = 0;
    for (uint16_t r = (s_trailN - 1) % 2; r < s_trailN; r += 2) s_trail[w++] = s_trail[r];
    s_trailN = w;
    if (s_step < TRAIL_MAX_M) s_step = (uint16_t)(s_step * 2);
}
}  // namespace

void offsetM(int32_t lat7a, int32_t lon7a, int32_t lat7b, int32_t lon7b, float& eastM, float& northM) {
    // Differences in 64 bits: two longitudes either side of the antimeridian
    // differ by more than an int32 holds. Wrapped to the short way round.
    int64_t dLon = (int64_t)lon7b - lon7a;
    if (dLon > 1800000000LL)  dLon -= 3600000000LL;
    if (dLon < -1800000000LL) dLon += 3600000000LL;
    const int64_t dLat = (int64_t)lat7b - lat7a;
    const float cosLat = cosf((float)lat7a * 1e-7f * 0.017453293f);
    northM = (float)dLat * 1e-7f * 111320.0f;
    eastM  = (float)dLon * 1e-7f * 111320.0f * cosLat;
}

float distanceM(int32_t lat7a, int32_t lon7a, int32_t lat7b, int32_t lon7b) {
    float e, n;
    offsetM(lat7a, lon7a, lat7b, lon7b, e, n);
    return sqrtf(e * e + n * n);
}

void reset() {
    s_trailN = 0;
    s_step = TRAIL_STEP_M;
    s_pinN = 0;
}

void noteFix(int32_t lat7, int32_t lon7) {
    if (!ready()) return;
    if (s_trailN) {
        const Point& last = s_trail[s_trailN - 1];
        if (distanceM(last.lat7, last.lon7, lat7, lon7) < s_step) return;
    }
    if (s_trailN == s_trailCap) thin();
    s_trail[s_trailN++] = { lat7, lon7 };
}

void noteSighting(const uint8_t mac[6], uint8_t type, int8_t rssi, const char* vendor,
                  const char* name, int32_t lat7, int32_t lon7, uint32_t nowMs) {
    if (!ready()) return;
    // The same device near its pin: that pin, moved here if this is closer.
    for (uint8_t i = 0; i < s_pinN; i++) {
        Pin& p = s_pins[i];
        if (p.type != type || memcmp(p.mac, mac, 6) != 0) continue;
        if (distanceM(p.lat7, p.lon7, lat7, lon7) >= PIN_MERGE_M) continue;
        if (rssi > p.rssi) { p.rssi = rssi; p.lat7 = lat7; p.lon7 = lon7; }
        p.lastMs = nowMs;
        if (p.seen < 65535) p.seen++;
        if (name && name[0] && !p.name[0]) { strncpy(p.name, name, sizeof p.name - 1); p.name[sizeof p.name - 1] = 0; }
        if (vendor && !p.vendor) p.vendor = vendor;
        return;
    }
    // A new pin, in a free slot or over the one heard longest ago.
    uint8_t slot = s_pinN;
    if (s_pinN == s_pinCap) {
        slot = 0;
        for (uint8_t i = 1; i < s_pinCap; i++)
            if ((int32_t)(s_pins[i].lastMs - s_pins[slot].lastMs) < 0) slot = i;
    } else {
        s_pinN++;
    }
    Pin& p = s_pins[slot];
    p.lat7 = lat7; p.lon7 = lon7;
    p.firstMs = p.lastMs = nowMs;
    memcpy(p.mac, mac, 6);
    p.type = type;
    p.rssi = rssi;
    p.seen = 1;
    p.vendor = vendor;
    p.name[0] = 0;
    if (name) { strncpy(p.name, name, sizeof p.name - 1); p.name[sizeof p.name - 1] = 0; }
}

uint16_t trailCount() { return s_trailN; }
Point trailAt(uint16_t i) { return i < s_trailN ? s_trail[i] : Point{ 0, 0 }; }
uint16_t trailStepM() { return s_step; }
uint8_t pinCount() { return s_pinN; }
const Pin& pinAt(uint8_t i) {
    static const Pin none = {};
    return s_pinN ? s_pins[i < s_pinN ? i : 0] : none;
}

}  // namespace GeoMap

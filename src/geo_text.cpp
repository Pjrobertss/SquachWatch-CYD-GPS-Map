// SquachWatch-CYD — a GPS position as text. See geo_text.h.
#include "geo_text.h"
#include <stdio.h>

namespace GeoText {

// One coordinate, rounded half away from zero to `places` (2 or 5). The sign
// is written by hand: -0.5 degrees has a whole part of 0, which %d would lose.
static int one(char* out, size_t n, int32_t v7, int places) {
    const bool neg = v7 < 0;
    uint32_t a = neg ? (uint32_t)(-(int64_t)v7) : (uint32_t)v7;
    const uint32_t div = places == 2 ? 100000u : 100u;   // 10^7 -> 10^places
    const uint32_t scale = places == 2 ? 100u : 100000u;
    a = (a + div / 2) / div;                              // now degrees x 10^places
    if (a == 0) return snprintf(out, n, places == 2 ? "0.00" : "0.00000");
    return snprintf(out, n, places == 2 ? "%s%lu.%02lu" : "%s%lu.%05lu", neg ? "-" : "",
                    (unsigned long)(a / scale), (unsigned long)(a % scale));
}

const char* coords(char* out, size_t n, int32_t lat7, int32_t lon7, bool coarse) {
    if (!out || !n) return out;
    const int places = coarse ? 2 : 5;
    char la[16], lo[16];
    one(la, sizeof la, lat7, places);
    one(lo, sizeof lo, lon7, places);
    snprintf(out, n, "%s%s %s", coarse ? "~" : "", la, lo);
    return out;
}

const char* compass(int16_t deg) {
    static const char* const P[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
    if (deg < 0) return "";
    return P[((deg % 360) + 22) / 45 % 8];
}

const char* speed(char* out, size_t n, uint16_t kmh10) {
    // mph = km/h / 1.609344, rounded; both from the tenths to keep them consistent.
    const unsigned kmh = (kmh10 + 5u) / 10u;
    const unsigned mph = (unsigned)(((uint32_t)kmh10 * 1000u + 8047u) / 16093u);
    snprintf(out, n, "%u MPH  %u KM/H", mph, kmh);
    return out;
}

const char* altitude(char* out, size_t n, int16_t m) {
    const long ft = (long)m * 3281L;   // feet x 1000
    const long r  = ft >= 0 ? (ft + 500) / 1000 : (ft - 500) / 1000;
    snprintf(out, n, "%d M  %ld FT", (int)m, r);
    return out;
}

const char* age(char* out, size_t n, uint32_t atMs, uint32_t nowMs) {
    if (!atMs) { snprintf(out, n, "NEVER"); return out; }
    const uint32_t d = nowMs - atMs;
    if (d < 10000)          snprintf(out, n, "%lu.%lu S AGO", (unsigned long)(d / 1000), (unsigned long)(d % 1000 / 100));
    else if (d < 120000)    snprintf(out, n, "%lu S AGO", (unsigned long)(d / 1000));
    else if (d < 7200000)   snprintf(out, n, "%lu MIN AGO", (unsigned long)(d / 60000));
    else                    snprintf(out, n, "%lu H AGO", (unsigned long)(d / 3600000));
    return out;
}

}  // namespace GeoText

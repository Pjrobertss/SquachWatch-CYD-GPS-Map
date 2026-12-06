// SquachWatch-CYD — a GPS position as text, for the screens.
//
// Degrees x 10^7 in, decimal degrees out, done in integers so a float's seven
// significant digits never cost the last place. Pure (host-tested): nothing
// here knows about a module or a screen.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace GeoText {

// "39.12345 -84.56789": five places, about a metre. coarse (privacy mode):
// "~39.12 -84.57", two places, about a kilometre -- the town, not the street.
// Writes into `out`, which is returned.
const char* coords(char* out, size_t n, int32_t lat7, int32_t lon7, bool coarse);

// "N", "NE", ... "NW" for 0..359; "" for -1 (no course given).
const char* compass(int16_t deg);
// "26 MPH  42 KM/H", from km/h x 10.
const char* speed(char* out, size_t n, uint16_t kmh10);
// "213 M  699 FT"
const char* altitude(char* out, size_t n, int16_t m);
// How long ago a fix came: "0.4 S AGO", "12 S AGO", "3 MIN AGO", "2 H AGO";
// "NEVER" for atMs 0.
const char* age(char* out, size_t n, uint32_t atMs, uint32_t nowMs);

}  // namespace GeoText

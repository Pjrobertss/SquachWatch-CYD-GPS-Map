// SquachWatch-CYD — the MAP screen's trail and pins (include/geo_map.h).
#include "test_util.h"
#include "geo_map.h"
#include <cstring>

// Metres to degrees x 10^7, north; and east at the equator.
static int32_t mN(float m) { return (int32_t)(m / 111320.0f * 1e7f); }

int main() {
    using namespace GeoMap;
    const int32_t LAT = 391000000, LON = -845000000;   // 39.1 N, 84.5 W

    suite("Distances");
    ckf("1 km north", distanceM(LAT, LON, LAT + mN(1000), LON), 1000.0f, 1.0f);
    {
        float e, n;
        offsetM(0, 0, 0, mN(500), e, n);
        ckf("500 m east at the equator", e, 500.0f, 0.5f);
        offsetM(0, 1799999000, 0, -1799999000, e, n);
        ck("across the antimeridian: the short way", e > 0 && e < 300);
    }
    // 1 degree of longitude at 39.1 N is about 86.4 km.
    ckf("a degree east at 39.1 N", distanceM(LAT, LON, LAT, LON + 10000000), 86380.0f, 150.0f);

    suite("The trail");
    reset();
    noteFix(LAT, LON);
    ck("the first fix is a point", trailCount() == 1);
    noteFix(LAT + mN(5), LON);
    ck("5 m: not yet", trailCount() == 1);
    noteFix(LAT + mN(12), LON);
    ck("12 m: a point", trailCount() == 2);
    reset();
    for (int i = 0; i < TRAIL_N; i++) noteFix(LAT + mN(11.0f * i), LON);
    ck("full", trailCount() == TRAIL_N);
    const Point newest = trailAt(TRAIL_N - 1);
    noteFix(LAT + mN(11.0f * TRAIL_N + 30), LON);
    ck("thinned to half and one more", trailCount() == TRAIL_N / 2 + 1);
    ck("the step doubled", trailStepM() == TRAIL_STEP_M * 2);
    ck("the newest point kept", trailAt(trailCount() - 2).lat7 == newest.lat7);
    ck("the start kept too (whole drive)", trailAt(0).lat7 < LAT + mN(30));

    suite("Pins");
    reset();
    const uint8_t A[6] = { 1, 2, 3, 4, 5, 6 }, B[6] = { 9, 9, 9, 9, 9, 9 };
    noteSighting(A, 3, -80, "Flock", "", LAT, LON, 1000);
    ck("a pin", pinCount() == 1 && pinAt(0).rssi == -80 && !strcmp(pinAt(0).vendor, "Flock"));
    noteSighting(A, 3, -60, nullptr, "FS Ext", LAT + mN(40), LON, 2000);
    ck("closer, 40 m on: same pin", pinCount() == 1);
    ck("moved to the stronger spot", pinAt(0).lat7 == LAT + mN(40) && pinAt(0).rssi == -60);
    ck("a name learned later is kept", !strcmp(pinAt(0).name, "FS Ext"));
    noteSighting(A, 3, -75, nullptr, "", LAT + mN(80), LON, 3000);
    ck("weaker: stays put", pinAt(0).lat7 == LAT + mN(40) && pinAt(0).seen == 3 && pinAt(0).lastMs == 3000);
    noteSighting(A, 3, -70, nullptr, "", LAT + mN(2000), LON, 4000);
    ck("2 km on: a second pin (following)", pinCount() == 2);
    noteSighting(A, 7, -70, nullptr, "", LAT, LON, 5000);
    ck("same address, other type: its own pin", pinCount() == 3);
    noteSighting(B, 3, -70, nullptr, "", LAT, LON, 6000);
    ck("another device: its own pin", pinCount() == 4);

    suite("Full: the stalest goes");
    reset();
    for (int i = 0; i < PIN_N; i++) { uint8_t m[6] = { 0, 0, 0, 0, (uint8_t)(i >> 8), (uint8_t)i }; noteSighting(m, 1, -70, nullptr, "", LAT, LON, 10000 + i); }
    ck("full", pinCount() == PIN_N);
    { uint8_t m[6] = { 0, 0, 0, 0, 0, 0 }; noteSighting(m, 1, -50, nullptr, "", LAT, LON, 20000); }   // pin 0 heard again: freshest now
    noteSighting(B, 1, -70, nullptr, "", LAT, LON, 30000);
    bool bIn = false, oneGone = true;
    for (int i = 0; i < pinCount(); i++) {
        if (!memcmp(pinAt(i).mac, B, 6)) bIn = true;
        if (pinAt(i).mac[5] == 1 && pinAt(i).mac[4] == 0) oneGone = false;
    }
    ck("still full", pinCount() == PIN_N);
    ck("the new one is in", bIn);
    ck("the stalest (#1) went, not the one heard again (#0)", oneGone);

    return report();
}

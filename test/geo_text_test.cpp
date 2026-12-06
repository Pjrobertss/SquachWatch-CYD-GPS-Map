// SquachWatch-CYD — GPS position text (include/geo_text.h).
//
// The alert card's AT row and the GPS screen print these. The cases that
// bite are the sign of a coordinate between 0 and -1 degrees (whole part 0)
// and the rounding at the last place, which is why the formatter is
// integer-only.
#include "test_util.h"
#include "geo_text.h"
#include <cstring>

static bool is(int32_t lat7, int32_t lon7, bool coarse, const char* want) {
    char b[40];
    GeoText::coords(b, sizeof b, lat7, lon7, coarse);
    if (strcmp(b, want) != 0) { printf("    got \"%s\", want \"%s\"\n", b, want); return false; }
    return true;
}

int main() {
    suite("Fine: five places");
    ck("north-west",            is(391234567, -845678912, false, "39.12346 -84.56789"));
    ck("south-east",            is(-338688000, 1512093000, false, "-33.86880 151.20930"));
    ck("zero",                  is(0, 0, false, "0.00000 0.00000"));
    ck("-0.5 keeps its sign",   is(-5000000, 5000000, false, "-0.50000 0.50000"));
    ck("rounds up into degree", is(399999996, 0, false, "40.00000 0.00000"));
    ck("tiny negative is zero", is(-40, 40, false, "0.00000 0.00000"));
    ck("extremes",              is(900000000, -1800000000, false, "90.00000 -180.00000"));

    suite("Coarse (privacy): two places, marked");
    ck("north-west",            is(391234567, -845678912, true, "~39.12 -84.57"));
    ck("-0.5 keeps its sign",   is(-5000000, 0, true, "~-0.50 0.00"));
    ck("rounds up",             is(399950000, 0, true, "~40.00 0.00"));

    suite("Short buffer: truncated, terminated");
    char tiny[8];
    GeoText::coords(tiny, sizeof tiny, 391234567, -845678912, false);
    ck("terminated", strlen(tiny) == sizeof tiny - 1);

    suite("Compass");
    ck("none",  GeoText::compass(-1)[0] == 0);
    ck("0 N",   !strcmp(GeoText::compass(0), "N"));
    ck("22 N",  !strcmp(GeoText::compass(22), "N"));
    ck("23 NE", !strcmp(GeoText::compass(23), "NE"));
    ck("90 E",  !strcmp(GeoText::compass(90), "E"));
    ck("200 S", !strcmp(GeoText::compass(200), "S"));
    ck("338 N", !strcmp(GeoText::compass(338), "N"));
    ck("337 NW", !strcmp(GeoText::compass(337), "NW"));

    suite("Speed, altitude, age");
    char b[32];
    ck("stopped",        !strcmp(GeoText::speed(b, sizeof b, 0), "0 MPH  0 KM/H"));
    ck("41.5 km/h",      !strcmp(GeoText::speed(b, sizeof b, 415), "26 MPH  42 KM/H"));
    ck("100 km/h",       !strcmp(GeoText::speed(b, sizeof b, 1000), "62 MPH  100 KM/H"));
    ck("213 m",          !strcmp(GeoText::altitude(b, sizeof b, 213), "213 M  699 FT"));
    ck("below sea",      !strcmp(GeoText::altitude(b, sizeof b, -28), "-28 M  -92 FT"));
    ck("never",          !strcmp(GeoText::age(b, sizeof b, 0, 5000), "NEVER"));
    ck("0.4 s",          !strcmp(GeoText::age(b, sizeof b, 1000, 1400), "0.4 S AGO"));
    ck("45 s",           !strcmp(GeoText::age(b, sizeof b, 1000, 46000), "45 S AGO"));
    ck("3 min",          !strcmp(GeoText::age(b, sizeof b, 1000, 1000 + 185000), "3 MIN AGO"));
    ck("2 h",            !strcmp(GeoText::age(b, sizeof b, 1000, 1000 + 7300000), "2 H AGO"));

    return report();
}

// SquachWatch-CYD — MAP screen: the trail and the catches, around the board.
//
// North up, centred on the fix (or the last one, marked as such). The trail
// is a line, each pin a dot in its type's colour at the spot its signal was
// strongest (geo_map.h), and the board an arrow along its course when it is
// moving. + and - step the scale from 50 m to 25 km across the short side;
// a tap on a pin says what it is, how strong, how long ago and how far, and
// another tap on the same spot goes on to the next pin under the finger.
// A drag moves the map; it then stays put until ME puts the board back in the
// centre and follows it again.
// No map tiles: the screen knows nothing of streets, only of where you went
// and what was there, which is the part SquachWatch can vouch for.
//
// Opened from the main screen's GPS tag, and from the GPS screen's MAP button.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

enum class MapTap : uint8_t { NONE, BACK, ZOOM_IN, ZOOM_OUT, GPS, ME };

void uiMapInit(TFT_eSPI& t);
void uiMapTick(TFT_eSPI& t, uint32_t now);
// A tap. Zoom and pin picks are handled here; BACK and GPS are for main.cpp.
MapTap uiMapTap(TFT_eSPI& t, int x, int y);
// A finger down at x,y: true if a drag from there moves the map (not on a
// button, the title or BACK). Then, as it moves, how far it is from there.
bool uiMapDragBegin(TFT_eSPI& t, int x, int y);
void uiMapDrag(TFT_eSPI& t, int dx, int dy);

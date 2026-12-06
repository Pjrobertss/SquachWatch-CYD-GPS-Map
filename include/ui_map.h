// SquachWatch-CYD — MAP screen: the trail and the catches, around the board.
//
// North up, centred on the fix (or the last one, marked as such). The trail
// is a line, each pin a dot in its type's colour at the spot its signal was
// strongest (geo_map.h), and the board an arrow along its course when it is
// moving. + and - step the scale from 50 m to 25 km across the short side;
// a tap on a pin says what it is, how strong, how long ago and how far.
// No map tiles: the screen knows nothing of streets, only of where you went
// and what was there, which is the part SquachWatch can vouch for.
//
// Opened from the main screen's GPS tag, and from the GPS screen's MAP button.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

enum class MapTap : uint8_t { NONE, BACK, ZOOM_IN, ZOOM_OUT, GPS };

void uiMapInit(TFT_eSPI& t);
void uiMapTick(TFT_eSPI& t, uint32_t now);
// A tap. Zoom and pin picks are handled here; BACK and GPS are for main.cpp.
MapTap uiMapTap(TFT_eSPI& t, int x, int y);

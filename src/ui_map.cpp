// SquachWatch-CYD — MAP screen. See ui_map.h.
#include "ui_map.h"
#include "geo_map.h"
#include "geo_text.h"
#include "gnss.h"
#include "privacy.h"
#include "state.h"
#include "theme.h"
#include <Arduino.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// The scale: metres from the centre to the near edge of the map.
static const uint16_t ZOOM_M[] = { 50, 100, 250, 500, 1000, 2500, 5000, 10000, 25000 };
static const uint8_t  ZOOM_N = sizeof ZOOM_M / sizeof ZOOM_M[0];
static uint8_t s_zoom = 3;   // 500 m

// The picked pin, found again each frame by what it is rather than where it
// sits in the table (which the stalest-goes-first rule reorders).
static bool    s_pick = false;
static uint8_t s_pickMac[6], s_pickType;
static int32_t s_pickLat7, s_pickLon7;
static uint8_t s_pickNo = 0, s_pickOf = 0;   // "2 of 5" under the finger when it was picked

// Dragged: the centre stays where the finger left it, not on the board.
static bool    s_free = false;
static int32_t s_ctrLat7 = 0, s_ctrLon7 = 0;
static int32_t s_dragLat7 = 0, s_dragLon7 = 0;   // the centre when the finger went down

static const uint16_t RING  = 0x4208;   // the range rings
static const uint16_t TRAIL = 0x2D7F;   // a dim cyan
static const uint16_t KEY   = 0x8410;

// ---- geometry, the one place every drawing and every tap agrees on ----
struct View {
    int x0, y0, x1, y1;       // the map's own rectangle
    int cx, cy;               // the centre, in pixels
    float pxPerM;
    int32_t lat7, lon7;       // what is at the centre
    int32_t youLat7, youLon7; // where the board is: the centre too, unless dragged
    bool has;                 // false: no position ever, nothing to centre on
    bool live;                // the board's position is a fresh fix
    int btn;                  // the zoom buttons' side
};

static View viewFor(TFT_eSPI& t, uint32_t now) {
    View v;
    const int w = t.width(), h = t.height();
    v.x0 = 0; v.y0 = Theme::TITLE_ICON_BAND_H + 2;
    v.x1 = w; v.y1 = h - Theme::pinnedBackH(w) - 2;
    v.cx = (v.x0 + v.x1) / 2; v.cy = (v.y0 + v.y1) / 2;
    const int half = ((v.x1 - v.x0) < (v.y1 - v.y0) ? (v.x1 - v.x0) : (v.y1 - v.y0)) / 2 - 6;
    v.pxPerM = (float)half / ZOOM_M[s_zoom];
    v.btn = Theme::large() ? 44 : 34;
    const Gnss::Fix& f = Gnss::fix();
    v.live = f.valid && Gnss::fresh(now);
    v.has = true;
    if (f.valid) { v.lat7 = f.lat7; v.lon7 = f.lon7; }
    else if (GeoMap::trailCount()) { const GeoMap::Point p = GeoMap::trailAt(GeoMap::trailCount() - 1); v.lat7 = p.lat7; v.lon7 = p.lon7; }
    else { v.has = false; v.lat7 = v.lon7 = 0; }
    v.youLat7 = v.lat7; v.youLon7 = v.lon7;
    if (v.has && s_free) { v.lat7 = s_ctrLat7; v.lon7 = s_ctrLon7; }
    return v;
}

static void toPx(const View& v, int32_t lat7, int32_t lon7, float& x, float& y) {
    float e, n;
    GeoMap::offsetM(v.lat7, v.lon7, lat7, lon7, e, n);
    x = v.cx + e * v.pxPerM;
    y = v.cy - n * v.pxPerM;
}

// Liang-Barsky: the part of a segment inside the map, or false. A trail point
// 20 km off a 50 m map is millions of pixels away, and drawLine would walk
// every one of them.
static bool clip(const View& v, float& x0, float& y0, float& x1, float& y1) {
    const float dx = x1 - x0, dy = y1 - y0;
    float a = 0, b = 1;
    const float p[4] = { -dx, dx, -dy, dy };
    const float q[4] = { x0 - v.x0, (v.x1 - 1) - x0, y0 - v.y0, (v.y1 - 1) - y0 };
    for (int i = 0; i < 4; i++) {
        if (p[i] == 0) { if (q[i] < 0) return false; continue; }
        const float r = q[i] / p[i];
        if (p[i] < 0) { if (r > b) return false; if (r > a) a = r; }
        else          { if (r < a) return false; if (r < b) b = r; }
    }
    x1 = x0 + b * dx; y1 = y0 + b * dy;
    x0 = x0 + a * dx; y0 = y0 + a * dy;
    return true;
}

static bool inside(const View& v, float x, float y, int margin = 0) {
    return x >= v.x0 + margin && x < v.x1 - margin && y >= v.y0 + margin && y < v.y1 - margin;
}

// The zoom buttons, top right of the map; GPS under them, then ME once dragged.
static int btnCount(const View& v) { return v.has && s_free ? 4 : 3; }
static void btnRect(const View& v, int i, int& x, int& y, int& s) {
    s = v.btn;
    x = v.x1 - s - 6;
    y = v.y0 + 6 + i * (s + 6);
}

static void button(TFT_eSPI& t, int x, int y, int s, const char* label, uint8_t size) {
    t.fillRoundRect(x, y, s, s, 6, Theme::BG);
    t.drawRoundRect(x, y, s, s, 6, Theme::CYAN);
    t.setTextFont(1);
    t.setTextSize(size);
    t.setTextColor(Theme::CYAN, Theme::BG);
    t.setCursor(x + (s - t.textWidth(label)) / 2 + 1, y + (s - t.fontHeight()) / 2 + 1);
    t.print(label);
    t.setTextSize(1);
}

// "200 M  660 FT", "1 KM  0.6 MI"
static void scaleText(char* out, size_t n, uint32_t m) {
    if (m < 1000) snprintf(out, n, "%lu M  %lu FT", (unsigned long)m, (unsigned long)((m * 3281u + 500u) / 1000u / 10u * 10u));
    else {
        const uint32_t mi10 = (m * 10u + 804u) / 1609u;   // tenths of a mile
        snprintf(out, n, "%lu KM  %lu.%lu MI", (unsigned long)(m / 1000), (unsigned long)(mi10 / 10), (unsigned long)(mi10 % 10));
    }
}

static const GeoMap::Pin* pickedPin() {
    if (!s_pick) return nullptr;
    for (uint8_t i = 0; i < GeoMap::pinCount(); i++) {
        const GeoMap::Pin& p = GeoMap::pinAt(i);
        if (p.type == s_pickType && !memcmp(p.mac, s_pickMac, 6) &&
            GeoMap::distanceM(p.lat7, p.lon7, s_pickLat7, s_pickLon7) < GeoMap::PIN_MERGE_M) {
            s_pickLat7 = p.lat7; s_pickLon7 = p.lon7;   // it moves to stronger spots: follow it
            return &p;
        }
    }
    s_pick = false;   // gone: evicted
    return nullptr;
}

void uiMapInit(TFT_eSPI& t) {
    s_pick = false;
    s_free = false;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

static void drawYou(TFT_eSPI& t, const View& v, int ux, int uy) {
    const Gnss::Fix& f = Gnss::fix();
    const int r = Theme::large() ? 9 : 7;
    const uint16_t col = v.live ? Theme::WHITE : KEY;
    // An arrow along the course when it is moving (over 3 km/h, where a
    // course means something); a dot standing still.
    if (f.course >= 0 && f.kmh10 > 30) {
        const float a = f.course * 0.017453293f;
        const float sx = sinf(a), cy = -cosf(a);
        const float tipX = ux + sx * r * 1.6f, tipY = uy + cy * r * 1.6f;
        const float bx = ux - sx * r * 0.8f, by = uy - cy * r * 0.8f;
        const float px = -cy * r, py = sx * r;
        t.fillTriangle((int)tipX, (int)tipY, (int)(bx + px), (int)(by + py), (int)(bx - px), (int)(by - py), col);
        t.drawTriangle((int)tipX, (int)tipY, (int)(bx + px), (int)(by + py), (int)(bx - px), (int)(by - py), Theme::BG);
    } else {
        t.fillCircle(ux, uy, r - 2, col);
        t.drawCircle(ux, uy, r - 1, Theme::BG);
        t.drawCircle(ux, uy, r, col);
    }
}

static void drawInfo(TFT_eSPI& t, const View& v, const GeoMap::Pin& p, uint32_t now) {
    Theme::bodyFontOn(t);
    const int lh = t.fontHeight() + 3;
    const int bh = lh * 2 + 8, by = v.y1 - bh - 4;
    t.fillRect(v.x0 + 4, by, v.x1 - v.x0 - 8, bh, Theme::BG);
    const uint16_t col = Theme::colorFor((DetectionType)p.type);
    t.drawRect(v.x0 + 4, by, v.x1 - v.x0 - 8, bh, col);
    char l1[64], l2[72], nm[24], ago[20];
    const char* name = p.name[0] ? Privacy::name(p.name, nm, sizeof nm) : (p.vendor ? p.vendor : "");
    if (s_pickOf > 1) snprintf(l1, sizeof l1, "%u/%u  %s  %s", (unsigned)s_pickNo, (unsigned)s_pickOf, detectionTypeName((DetectionType)p.type), name);
    else              snprintf(l1, sizeof l1, "%s  %s", detectionTypeName((DetectionType)p.type), name);
    GeoText::age(ago, sizeof ago, p.lastMs, now);
    const float d = v.has ? GeoMap::distanceM(v.youLat7, v.youLon7, p.lat7, p.lon7) : 0;
    char dist[16];
    if (d < 1000) snprintf(dist, sizeof dist, "%d M", (int)(d + 0.5f));
    else          snprintf(dist, sizeof dist, "%.1f KM", d / 1000.0f);
    snprintf(l2, sizeof l2, "BEST %d DBM  %s  %s AWAY", (int)p.rssi, ago, dist);
    t.setTextColor(col, Theme::BG);
    t.setCursor(v.x0 + 10, by + 4); t.print(l1);
    t.setTextColor(Theme::WHITE, Theme::BG);
    t.setCursor(v.x0 + 10, by + 4 + lh); t.print(l2);
    Theme::bodyFontOff(t);
}

void uiMapTick(TFT_eSPI& t, uint32_t now) {
    const int w = t.width(), h = t.height();
    t.fillRect(0, 0, w, h, Theme::BG);
    const View v = viewFor(t, now);

    if (!v.has) {
        Theme::bodyFontOn(t);
        t.setTextColor(Theme::AMBER, Theme::BG);
        const char* a = "NO POSITION YET";
        const char* b = "The map starts at the first GPS fix.";
        t.setCursor((w - t.textWidth(a)) / 2, v.cy - t.fontHeight());
        t.print(a);
        t.setTextColor(KEY, Theme::BG);
        t.setCursor((w - t.textWidth(b)) / 2, v.cy + 4);
        t.print(b);
        Theme::bodyFontOff(t);
    } else {
        // Range rings round the board at half and the whole scale, and north.
        // Dragged, the board can be far off the map: every point is checked
        // as a float before it is drawn.
        const int R = (int)(ZOOM_M[s_zoom] * v.pxPerM);
        float ux, uy; toPx(v, v.youLat7, v.youLon7, ux, uy);
        for (int a = 0; a < 360; a += 6) {
            const float s = sinf(a * 0.017453293f), c = cosf(a * 0.017453293f);
            for (int k = 1; k <= 2; k++) {
                const float rx = ux + s * R / k, ry = uy - c * R / k;
                if (inside(v, rx, ry)) t.drawPixel((int)rx, (int)ry, RING);
            }
        }
        t.drawFastHLine(v.cx - 4, v.cy, 9, RING);
        t.drawFastVLine(v.cx, v.cy - 4, 9, RING);
        t.setTextFont(1); t.setTextSize(1);
        t.setTextColor(KEY, Theme::BG);
        t.setCursor(v.cx - 2, v.cy - R - 10 > v.y0 ? v.cy - R - 10 : v.y0 + 2);
        t.print("N");

        // The trail, oldest to newest, then the last leg to where the board is now.
        const uint16_t tn = GeoMap::trailCount();
        float px = 0, py = 0;
        for (uint16_t i = 0; i < tn; i++) {
            const GeoMap::Point p = GeoMap::trailAt(i);
            float x, y; toPx(v, p.lat7, p.lon7, x, y);
            if (i) {
                float a0 = px, b0 = py, a1 = x, b1 = y;
                if (clip(v, a0, b0, a1, b1)) {
                    t.drawLine((int)a0, (int)b0, (int)a1, (int)b1, TRAIL);
                    t.drawLine((int)a0 + 1, (int)b0, (int)a1 + 1, (int)b1, TRAIL);
                }
            }
            px = x; py = y;
        }
        if (tn) {
            float a0 = px, b0 = py, a1 = ux, b1 = uy;
            if (clip(v, a0, b0, a1, b1)) t.drawLine((int)a0, (int)b0, (int)a1, (int)b1, TRAIL);
        }

        // The pins: the stale first so the fresh sit on top; a ring on the
        // ones heard in the last ten seconds, and round the one picked.
        const int pr = Theme::large() ? 5 : 4;
        const GeoMap::Pin* picked = pickedPin();
        for (int pass = 0; pass < 2; pass++) {
            for (uint8_t i = 0; i < GeoMap::pinCount(); i++) {
                const GeoMap::Pin& p = GeoMap::pinAt(i);
                const bool fresh = now - p.lastMs < 10000;
                if (fresh != (pass == 1)) continue;
                float x, y; toPx(v, p.lat7, p.lon7, x, y);
                if (!inside(v, x, y, pr)) continue;
                const uint16_t col = Theme::colorFor((DetectionType)p.type);
                t.fillCircle((int)x, (int)y, pr, col);
                t.drawCircle((int)x, (int)y, pr + 1, Theme::BG);
                if (fresh && (now / 400) % 2) t.drawCircle((int)x, (int)y, pr + 4, col);
                if (&p == picked) { t.drawCircle((int)x, (int)y, pr + 3, Theme::WHITE); t.drawCircle((int)x, (int)y, pr + 4, Theme::WHITE); }
            }
        }
        if (inside(v, ux, uy)) drawYou(t, v, (int)ux, (int)uy);

        // Top left: how many pins, and whether the centre is live.
        Theme::bodyFontOn(t);
        char top[40];
        snprintf(top, sizeof top, "%u PINS", (unsigned)GeoMap::pinCount());
        t.setTextColor(Theme::WHITE, Theme::BG);
        t.setCursor(v.x0 + 6, v.y0 + 4); t.print(top);
        if (!v.live) {
            t.setTextColor(Theme::AMBER, Theme::BG);
            t.setCursor(v.x0 + 6, v.y0 + 4 + t.fontHeight() + 2);
            t.print(Gnss::faked() ? "BENCH FIX" : "NO FIX: LAST KNOWN");
        } else if (Gnss::faked()) {
            t.setTextColor(Theme::AMBER, Theme::BG);
            t.setCursor(v.x0 + 6, v.y0 + 4 + t.fontHeight() + 2);
            t.print("BENCH FIX");
        }

        // Bottom left: the scale bar, about a quarter of the way across.
        static const uint32_t NICE[] = { 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000, 2500, 5000, 10000, 20000 };
        uint32_t len = NICE[0];
        for (uint32_t m : NICE) if (m * v.pxPerM <= (v.x1 - v.x0) / 3) len = m;
        const int bl = (int)(len * v.pxPerM), bx = v.x0 + 8, byy = v.y1 - 8;
        if (!picked) {
            t.drawFastHLine(bx, byy, bl, Theme::WHITE);
            t.drawFastVLine(bx, byy - 4, 5, Theme::WHITE);
            t.drawFastVLine(bx + bl, byy - 4, 5, Theme::WHITE);
            char sc[24]; scaleText(sc, sizeof sc, len);
            t.setTextColor(Theme::WHITE, Theme::BG);
            t.setCursor(bx, byy - 6 - t.fontHeight()); t.print(sc);
        }
        Theme::bodyFontOff(t);

        if (picked) drawInfo(t, v, *picked, now);
    }

    // The buttons, over the map.
    int bx, by, s;
    btnRect(v, 0, bx, by, s); button(t, bx, by, s, "+", 2);
    btnRect(v, 1, bx, by, s); button(t, bx, by, s, "-", 2);
    btnRect(v, 2, bx, by, s); button(t, bx, by, s, "GPS", 1);
    if (btnCount(v) > 3) { btnRect(v, 3, bx, by, s); button(t, bx, by, s, "ME", 1); }

    // The frame round the map: the title band and the BACK strip, drawn last
    // so nothing on the map lands on them.
    t.fillRect(0, 0, w, v.y0, Theme::BG);
    t.fillRect(0, v.y1, w, h - v.y1, Theme::BG);
    char title[32];
    snprintf(title, sizeof title, ">> MAP <<");
    Theme::drawTitleBar(t, title);
    Theme::drawPinnedBack(t, "[ BACK ]");
}

MapTap uiMapTap(TFT_eSPI& t, int x, int y) {
    const int w = t.width(), h = t.height();
    if (Theme::pinnedBackHit(x, y, w, h)) return MapTap::BACK;
    const View v = viewFor(t, millis());
    int bx, by, s;
    for (int i = 0; i < btnCount(v); i++) {
        btnRect(v, i, bx, by, s);
        if (x >= bx - 4 && x < bx + s + 4 && y >= by - 3 && y < by + s + 3) {
            if (i == 0) { if (s_zoom > 0) s_zoom--; return MapTap::ZOOM_IN; }
            if (i == 1) { if (s_zoom + 1 < ZOOM_N) s_zoom++; return MapTap::ZOOM_OUT; }
            if (i == 3) { s_free = false; return MapTap::ME; }
            return MapTap::GPS;
        }
    }
    if (!v.has || y < v.y0 || y >= v.y1) return MapTap::NONE;
    // The nearest pin within a fingertip, or nothing (which clears a pick).
    const int reach = Theme::large() ? 24 : 18;
    // Where several are under it, the nearest first and then, tap by tap, the
    // rest in table order and round again: zoomed out, a street's pins are one blob.
    const GeoMap::Pin* was = pickedPin();
    int best = -1, next = -1, first = -1, count = 0; float bestD = (float)reach * reach;
    bool wasHere = false;
    for (uint8_t i = 0; i < GeoMap::pinCount(); i++) {
        const GeoMap::Pin& p = GeoMap::pinAt(i);
        float px, py; toPx(v, p.lat7, p.lon7, px, py);
        if (!inside(v, px, py)) continue;
        const float d = (px - x) * (px - x) + (py - y) * (py - y);
        if (d >= (float)reach * reach) continue;
        count++;
        if (first < 0) first = i;
        if (wasHere && next < 0) next = i;
        if (&p == was) wasHere = true;
        if (d < bestD) { bestD = d; best = i; }
    }
    if (best < 0) { s_pick = false; return MapTap::NONE; }
    if (wasHere) {
        best = next >= 0 ? next : first;
        s_pickNo = (s_pickOf == count && s_pickNo < count) ? s_pickNo + 1 : 1;
    } else s_pickNo = 1;
    s_pickOf = (uint8_t)count;
    const GeoMap::Pin& p = GeoMap::pinAt((uint8_t)best);
    s_pick = true;
    memcpy(s_pickMac, p.mac, 6); s_pickType = p.type;
    s_pickLat7 = p.lat7; s_pickLon7 = p.lon7;
    return MapTap::NONE;
}

bool uiMapDragBegin(TFT_eSPI& t, int x, int y) {
    const View v = viewFor(t, millis());
    if (!v.has || !inside(v, x, y)) return false;
    for (int i = 0; i < btnCount(v); i++) {
        int bx, by, s; btnRect(v, i, bx, by, s);
        if (x >= bx - 4 && x < bx + s + 4 && y >= by - 3 && y < by + s + 3) return false;
    }
    s_dragLat7 = v.lat7; s_dragLon7 = v.lon7;
    return true;
}

void uiMapDrag(TFT_eSPI& t, int dx, int dy) {
    const View v = viewFor(t, millis());
    if (!v.has) return;
    // The ground under the finger stays under it: east when dragged left,
    // north when dragged down. offsetM's own scale, turned round.
    float mE, mN;
    GeoMap::offsetM(s_dragLat7, s_dragLon7, s_dragLat7 + 100000, s_dragLon7 + 100000, mE, mN);   // a hundredth of a degree
    if (mE < 1 || mN < 1) return;                  // the poles
    const double la = s_dragLat7 + (double)dy / v.pxPerM / mN * 100000.0;
    const double lo = s_dragLon7 - (double)dx / v.pxPerM / mE * 100000.0;
    if (la > 850000000.0 || la < -850000000.0 || lo > 1800000000.0 || lo < -1800000000.0) return;
    s_ctrLat7 = (int32_t)la; s_ctrLon7 = (int32_t)lo;
    s_free = true;
}

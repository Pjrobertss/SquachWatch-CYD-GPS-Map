// SquachWatch-CYD — GPS screen. See ui_gps.h.
//
// A plain black page rather than the list screens' animated backdrop: this one
// is read at a glance, often from a car mount in daylight, and every pixel of
// rain behind the numbers costs that.
#include "ui_gps.h"
#include "gnss.h"
#include "geo_text.h"
#include "privacy.h"
#include "theme.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

static const int TOP_MARGIN = 16;
static const int PAD = 8;
static const uint16_t KEY = 0x8410;    // the key column's grey, as on the alert card

void uiGpsInit(TFT_eSPI& t) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

// The headline: what the GPS is doing, in a colour that says whether to trust
// it. Wiring trouble is named outright, because it is the likely trouble on
// the first day and the screen knows enough to tell.
static const char* headline(const GpsLink& link, uint32_t now, char* buf, size_t n,
                            uint16_t& col, const char*& hint) {
    hint = nullptr;
    const Gnss::Fix& f = Gnss::fix();
    const bool fresh = Gnss::fresh(now);
    if (fresh && Gnss::faked())     { col = Theme::AMBER; return "BENCH FIX"; }
    if (fresh && Gnss::fromPhone()) { col = Theme::CYAN;  return "PHONE FIX"; }
    if (fresh) { col = Theme::GREEN; snprintf(buf, n, "FIX  %u SATS", (unsigned)f.used); return buf; }
    if (link.pin >= 0 && link.bytes == 0) {
        col = Theme::RED;
        hint = "Nothing on the wire. Check GPS TX to RXD, 5V, GND.";
        return "NO GPS DATA";
    }
    if (link.pin >= 0 && Gnss::good() == 0) {
        col = Theme::AMBER;
        hint = "Data, but no sentences yet: trying other speeds.";
        return "LISTENING";
    }
    col = Theme::AMBER;
    if (f.valid) hint = "Fix lost: last position kept below.";
    else         hint = "Outdoors, sky in view: first fix takes 30-60 s.";
    return Gnss::status(now, buf, n);
}

// Running text over as many lines as it needs, broken at spaces. Returns the y under it.
static int wrapText(TFT_eSPI& t, int x, int y, int maxW, int lineH, int bottom, const char* s) {
    char line[64];
    while (*s && y + lineH <= bottom) {
        size_t take = 0, lastSpace = 0;
        while (s[take]) {
            if (take + 1 >= sizeof line) break;
            memcpy(line, s, take + 1); line[take + 1] = 0;
            if (t.textWidth(line) > maxW) break;
            take++;
            if (s[take] == ' ' || s[take] == 0) lastSpace = take;
        }
        if (s[take] && lastSpace) take = lastSpace;   // break at the last space that fit
        if (!take) take = 1;                          // one word wider than the line: cut it
        memcpy(line, s, take); line[take] = 0;
        t.setCursor(x, y); t.print(line);
        y += lineH;
        s += take;
        while (*s == ' ') s++;
    }
    return y;
}

// The MAP button: top right, level with the headline.
static void mapBtn(TFT_eSPI& t, int& x, int& y, int& bw, int& bh) {
    bh = Theme::large() ? 40 : 30;
    bw = Theme::large() ? 72 : 54;
    x = t.width() - PAD - bw;
    y = TOP_MARGIN + Theme::listHeadingH() + 2;
}
bool uiGpsMapHit(TFT_eSPI& t, int x, int y) {
    int bx, by, bw, bh;
    mapBtn(t, bx, by, bw, bh);
    return x >= bx - 6 && x < bx + bw + 6 && y >= by - 6 && y < by + bh + 6;
}

static void putRow(TFT_eSPI& t, int w, int& y, int rowH, const char* k, const char* v, uint16_t vc) {
    t.setTextColor(KEY, Theme::BG);
    t.setCursor(PAD, y);
    t.print(k);
    t.setTextColor(vc, Theme::BG);
    t.setCursor(w - PAD - t.textWidth(v), y);
    t.print(v);
    y += rowH;
}

void uiGpsTick(TFT_eSPI& t, uint32_t now, const GpsLink& link) {
    const int w = t.width(), h = t.height();
    t.fillRect(0, 0, w, h, Theme::BG);
    Theme::drawTitleBar(t, ">> GPS <<");
    Theme::drawListHeading(t, "GPS", Theme::GREEN);

    int y = TOP_MARGIN + Theme::listHeadingH() + 6;
    const int bottom = h - Theme::pinnedBackH(w) - 2;
    const Gnss::Fix& f = Gnss::fix();
    char buf[48];

    // ---- the headline and the position, large ----
    uint16_t col; const char* hint;
    const char* head = headline(link, now, buf, sizeof buf, col, hint);
    t.setTextFont(1);
    t.setTextSize(Theme::upSize(2));
    t.setTextColor(col, Theme::BG);
    t.setCursor(PAD, y);
    t.print(head);
    y += t.fontHeight() + 6;

    if (f.valid) {
        char pos[40];
        GeoText::coords(pos, sizeof pos, f.lat7, f.lon7, Privacy::on());
        const uint16_t pc = Gnss::fresh(now) ? Theme::WHITE : Theme::blend(Theme::BG, Theme::WHITE, 120);
        t.setTextColor(pc, Theme::BG);
        if (t.textWidth(pos) <= w - 2 * PAD) {
            t.setCursor(PAD, y); t.print(pos); y += t.fontHeight() + 4;
        } else {
            // Too wide for one line at this size: latitude over longitude.
            char* sp = strchr(pos, ' ');
            if (sp) *sp = 0;
            t.setCursor(PAD, y); t.print(pos); y += t.fontHeight() + 2;
            if (sp) { t.setCursor(PAD, y); t.print(sp + 1); y += t.fontHeight() + 4; }
        }
    }
    t.setTextSize(1);

    Theme::bodyFontOn(t);
    const int rowH = t.fontHeight() + 4;
    if (hint && y + rowH <= bottom) {
        t.setTextColor(Theme::blend(Theme::BG, col, 200), Theme::BG);
        y = wrapText(t, PAD, y, w - 2 * PAD, rowH, bottom, hint);
    }
    t.drawFastHLine(PAD, y + 1, w - 2 * PAD, (uint16_t)0x2945);
    y += 6;

    // ---- the readings, most useful first; the rest drop off the bottom ----
    const Gnss::Sky sky = Gnss::sky();
    struct { const char* k; char v[40]; uint16_t c; } rows[11];
    int n = 0;
    auto add = [&](const char* k, uint16_t c) -> char* { rows[n].k = k; rows[n].c = c; rows[n].v[0] = 0; return rows[n++].v; };

    if (f.valid) {
        snprintf(add("ACCURACY", Theme::WHITE), 40, "+/- %u M  %u FT", (unsigned)f.accM, (unsigned)((f.accM * 3281u + 500u) / 1000u));
        GeoText::altitude(add("ALTITUDE", Theme::WHITE), 40, f.altM);
        GeoText::speed(add("SPEED", Theme::WHITE), 40, f.kmh10);
        char* hd = add("HEADING", Theme::WHITE);
        if (f.course >= 0) snprintf(hd, 40, "%d DEG  %s", (int)f.course, GeoText::compass(f.course));
        else               snprintf(hd, 40, "--");
    }
    snprintf(add("SATELLITES", Theme::WHITE), 40, "%u USED  %u SEEN  %u HEARD",
             (unsigned)f.used, (unsigned)sky.view, (unsigned)sky.heard);
    {
        const uint32_t e = Gnss::utcEpoch();
        char* v = add("GPS TIME", Theme::WHITE);
        if (e) snprintf(v, 40, "%02lu:%02lu:%02lu UTC", (unsigned long)(e / 3600 % 24), (unsigned long)(e / 60 % 60), (unsigned long)(e % 60));
        else   snprintf(v, 40, "--");
    }
    GeoText::age(add("LAST FIX", Gnss::fresh(now) ? Theme::GREEN : Theme::WHITE), 40, f.valid ? f.atMs : 0, now);
    {
        char* v = add("FIRST FIX", Theme::WHITE);
        if (link.firstFixMs) snprintf(v, 40, "%lu S AFTER BOOT", (unsigned long)(link.firstFixMs / 1000));
        else                 snprintf(v, 40, "NOT YET");
    }
    snprintf(add("WARDRIVE", Theme::WHITE), 40, "%s  %lu WIFI  %lu BT", link.wardrive,
             (unsigned long)link.wifiRows, (unsigned long)link.bleRows);
    {
        char* v = add("WIRE", Theme::WHITE);
        if (link.pin >= 0) snprintf(v, 40, "GPIO%d  %lu BAUD", (int)link.pin, (unsigned long)link.baud);
        else               snprintf(v, 40, "I2C");
    }
    {
        const uint32_t b = link.bytes;
        char* v = add("DATA", Gnss::bad() > Gnss::good() ? Theme::AMBER : Theme::WHITE);
        if (b < 100000) snprintf(v, 40, "%lu B  %lu OK  %lu BAD", (unsigned long)b, (unsigned long)Gnss::good(), (unsigned long)Gnss::bad());
        else            snprintf(v, 40, "%lu KB  %lu OK  %lu BAD", (unsigned long)(b / 1024), (unsigned long)Gnss::good(), (unsigned long)Gnss::bad());
    }

    for (int i = 0; i < n && y + rowH <= bottom; i++) putRow(t, w, y, rowH, rows[i].k, rows[i].v, rows[i].c);
    Theme::bodyFontOff(t);

    {
        int bx, by, bw, bh;
        mapBtn(t, bx, by, bw, bh);
        t.fillRoundRect(bx, by, bw, bh, 6, Theme::BG);
        t.drawRoundRect(bx, by, bw, bh, 6, Theme::CYAN);
        t.setTextFont(1);
        t.setTextSize(Theme::large() ? 2 : 1);
        t.setTextColor(Theme::CYAN, Theme::BG);
        t.setCursor(bx + (bw - t.textWidth("MAP")) / 2 + 1, by + (bh - t.fontHeight()) / 2 + 1);
        t.print("MAP");
        t.setTextSize(1);
    }
    Theme::drawPinnedBack(t, "[ BACK ]");
}

// Round Bot (kawaii edition) - animated desk robot face for a 1.28" GC9A01 round screen (240x240)
// Reactions: normal, happy, love, wink, surprised, sad, angry (pouty), sleepy, sleeping, squee (>_<)
// BOOT button: tap = poke (squee >_< then happy/love/wink, wakes it up), hold 1 s = pouty
// POMODORO with a potentiometer (middle pin -> G32, outer pins -> 3V3 and GND):
//   turn = set focus minutes in 5 min steps (5-60); BOOT tap = start / pause / resume; BOOT hold 1 s = cancel
//   focus ends -> happy + 5 min break starts by itself -> "again?" (tap BOOT to go again)
// LAPTOP LINK: run deskbot_link.py on the laptop (USB cable) -> happy while you work, pouty then crying
//   while you doom-scroll, asleep when the laptop sleeps or you walk away. Unplugged = moods on its own.
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_GC9A01A.h>

// wiring: SCL G18, SDA G23, DC G2, CS G27, RST G4, VCC 3V3, GND GND
Adafruit_GC9A01A tft(27, 2, 4);
#define BTN 0

// screen split in two tiles (one 240x240 canvas is too big for one malloc)
const int TA_H = 135, TB_Y = 135, TB_H = 105;
GFXcanvas16 *ta, *tb;

// pastel colours (RGB565)
const uint16_t BG     = 0x0000;
const uint16_t EYE    = 0x7EFF;   // pastel sky blue
const uint16_t EYELO  = 0xBF9F;   // lighter glow at the bottom of the eye
const uint16_t WHITE  = 0xFFFF;
const uint16_t PINK   = 0xFB56;   // blush
const uint16_t DPINK  = 0x9A4D;   // soft blush
const uint16_t LINES  = 0xF9F1;   // blush lines ///
const uint16_t POUT   = 0xFACB;   // pouty pink-red eyes
const uint16_t HEART  = 0xFA8F;
const uint16_t TEAR   = 0x9E7F;
const uint16_t STAR   = 0xFFB3;   // pale yellow sparkle
const uint16_t MOUTH  = 0xFDF7;   // soft pink-white mouth
const uint16_t TONGUE = 0xF9F1;

enum Mood { NORMAL, HAPPY, LOVE, WINK, SURPRISED, SAD, ANGRY, SLEEPY, SLEEPING, SQUEE, FOCUS };
const char *MOODS[] = {"normal","happy","love","wink","surprised","sad","pouty","sleepy","sleeping","squee","focus"};
Mood mood = NORMAL;

const int EYE_LX = 74, EYE_RX = 166, EYE_Y = 84;
float lookX = 0, lookY = 0, tgtX = 0, tgtY = 0, blink = 0;
bool blinking = false;
uint32_t nextLook = 0, nextBlink = 1500, nextMood = 4000, blinkStart = 0, lastPoke = 0;
Mood afterSquee = HAPPY;

// ---------- pomodoro ----------
#define POT_PIN 32               // potentiometer middle pin (outer pins -> 3V3 and GND)
const uint16_t TOMATO = 0xFB08, MINT = 0x7F36, RINGOFF = 0x2104;
enum App { FACE, SETTING, FOCUS_RUN, BREAK_RUN, PAUSED, DONE };
App app = FACE, pausedApp = FOCUS_RUN;
int focusMin = 25;
const int BREAK_MIN = 5;
uint32_t endAt = 0, remainMs = 0, totalMs = 1, lastInput = 0, celebrateUntil = 0, doneAt = 0;

// potentiometer position -> 5, 10, 15 ... 60 minutes, with hysteresis so it doesn't flicker
int potIndex = -1;
int potMinutes() {
  long sum = 0;
  for (int i = 0; i < 16; i++) sum += analogRead(POT_PIN);
  float p = (sum / 16.0) / 4095.0 * 11.0;      // 0..11 -> 12 positions
  if (potIndex < 0 || fabs(p - potIndex) > 0.65) potIndex = constrain((int)lroundf(p), 0, 11);
  return 5 + potIndex * 5;
}

uint32_t msLeft(uint32_t now) {
  if (app == FOCUS_RUN || app == BREAK_RUN) return endAt > now ? endAt - now : 0;
  if (app == PAUSED) return remainMs;
  return focusMin * 60000UL;
}

void startBlink() { blinking = true; blinkStart = millis(); }
void setMood(Mood m) { mood = m; startBlink(); Serial.printf("mood %s\n", MOODS[m]); }

// ---------- little shapes ----------
void heartShape(GFXcanvas16 *c, int cx, int cy, float r, uint16_t col) {
  c->fillCircle(cx - r * 0.9, cy - r * 0.3, r, col);
  c->fillCircle(cx + r * 0.9, cy - r * 0.3, r, col);
  c->fillTriangle(cx - r * 1.85, cy + r * 0.05, cx + r * 1.85, cy + r * 0.05, cx, cy + r * 2.0, col);
}

void sparkle(GFXcanvas16 *c, int x, int y, int s, uint16_t col) {   // 4-point star
  if (s < 2) return;
  c->fillTriangle(x - s / 4, y, x + s / 4, y, x, y - s, col);
  c->fillTriangle(x - s / 4, y, x + s / 4, y, x, y + s, col);
  c->fillTriangle(x, y - s / 4, x, y + s / 4, x - s, y, col);
  c->fillTriangle(x, y - s / 4, x, y + s / 4, x + s, y, col);
}

void thickLine(GFXcanvas16 *c, int x0, int y0, int x1, int y1, int t, uint16_t col) {
  for (int i = 0; i <= 12; i++) {
    int x = x0 + (x1 - x0) * i / 12, y = y0 + (y1 - y0) * i / 12;
    c->fillCircle(x, y, t, col);
  }
}

void arcEye(GFXcanvas16 *c, int cx, int cy, bool up, uint16_t col) {   // ^ (up) or u (down)
  if (up) { c->fillCircle(cx, cy + 8, 28, col); c->fillCircle(cx, cy + 20, 28, BG); c->fillRect(cx - 31, cy + 12, 62, 30, BG); }
  else    { c->fillCircle(cx, cy - 8, 28, col); c->fillCircle(cx, cy - 20, 28, BG); c->fillRect(cx - 31, cy - 42, 62, 30, BG); }
}

// ---------- angry animation: huffs in 1.6 s cycles (shake + puff), anger mark throbs all the time ----------
int angryShake(uint32_t now) {                   // side-to-side tremble for the first 0.6 s of each huff
  uint32_t p = now % 1600;
  return p < 600 ? (int)lroundf(5 * sin(now / 26.0)) : 0;
}
float angryPuff(uint32_t now) {                  // 0..1: cheeks inflate during the huff, then deflate
  uint32_t p = now % 1600;
  if (p < 250) return p / 250.0;
  if (p < 700) return 1.0;
  if (p < 1000) return 1.0 - (p - 700) / 300.0;
  return 0;
}

// ---------- eyes ----------
void drawEye(GFXcanvas16 *c, int baseX, bool left, float bob, uint32_t now) {
  int cx = baseX + (int)(lookX * 12) + (mood == ANGRY ? angryShake(now) : 0);
  int cy = EYE_Y + (int)(lookY * 9) + (int)bob;

  if (mood == LOVE) {
    float r = 19 + 2.5 * sin(now / 140.0);
    heartShape(c, cx, cy - 6, r, HEART);
    c->fillCircle(cx + 12, cy - 16, 6, WHITE);
    c->fillCircle(cx - 14, cy - 2, 3, WHITE);
    return;
  }
  if (mood == SQUEE) {          // > <
    int d = left ? 1 : -1;
    thickLine(c, cx - 18 * d, cy - 20, cx + 16 * d, cy, 5, EYE);
    thickLine(c, cx + 16 * d, cy, cx - 18 * d, cy + 20, 5, EYE);
    return;
  }
  if (mood == HAPPY || (mood == WINK && !left)) { arcEye(c, cx, cy, true, EYE); return; }
  if (mood == SLEEPING) {       // thin closed eyes (u) so it can't read as wide-eyed
    int ey = cy + 14;
    c->fillCircle(cx, ey - 8, 26, EYE); c->fillCircle(cx, ey - 15, 26, BG); c->fillRect(cx - 29, ey - 40, 58, 30, BG);
    return;
  }

  int w = 62, h = 80;
  uint16_t col = EYE;
  if (mood == SURPRISED) { w = 70; h = 92; }
  if (mood == ANGRY) col = POUT;
  int hh = max(6, (int)(h * (1.0 - blink)));
  int x0 = cx - w / 2, x1 = cx + w / 2, top = cy - hh / 2;
  c->fillRoundRect(x0, top, w, hh, min(26, hh / 2), col);
  if (hh < 24) return;

  // soft glow at the bottom of the eye
  if (mood != ANGRY) c->fillRoundRect(x0 + 10, cy + hh / 6, w - 20, hh / 4, hh / 8, EYELO);

  if (mood == SLEEPY) c->fillRect(x0 - 2, top - 2, w + 4, hh / 2 + 2, BG);
  if (mood == FOCUS)  c->fillRect(x0 - 2, top - 2, w + 4, hh / 4 + 2, BG);
  if (mood == ANGRY) {          // inner top corner cut = pouty brow
    if (left) c->fillTriangle(x1 + 2, top - 2, x1 - w * 0.8, top - 2, x1 + 2, top + hh * 0.42, BG);
    else      c->fillTriangle(x0 - 2, top - 2, x0 + w * 0.8, top - 2, x0 - 2, top + hh * 0.42, BG);
  }
  if (mood == SAD) {            // outer top corner cut = droopy
    if (left) c->fillTriangle(x0 - 2, top - 2, x0 + w * 0.8, top - 2, x0 - 2, top + hh * 0.45, BG);
    else      c->fillTriangle(x1 + 2, top - 2, x1 - w * 0.8, top - 2, x1 + 2, top + hh * 0.45, BG);
  }
  // big glossy highlights (kawaii shine)
  int sy = (mood == SLEEPY) ? cy + 6 : cy - hh / 5;
  int big = mood == SURPRISED ? 13 : 11;
  c->fillCircle(cx + w / 6, sy, big, WHITE);
  c->fillCircle(cx - w / 5, cy + hh / 6, 5, WHITE);
  if (mood != SLEEPY) c->fillCircle(cx + w / 6 + 13, sy + 12, 3, WHITE);
}

// progress ring around the edge of the round screen
void drawRing(GFXcanvas16 *c, int y0, int h, float frac, uint16_t on) {
  for (int y = 0; y < h; y++) {
    int dy = y + y0 - 120, dy2 = dy * dy;
    if (dy2 > 117 * 117) continue;
    for (int x = 0; x < 240; x++) {
      int dx = x - 120, d2 = dx * dx + dy2;
      if (d2 < 108 * 108 || d2 > 117 * 117) continue;
      float a = atan2f(dx, -dy); if (a < 0) a += 2 * PI;
      c->drawPixel(x, y, a / (2 * PI) <= frac ? on : RINGOFF);
    }
  }
}
float ringFrac(uint32_t now) {
  if (app == SETTING || app == DONE) return focusMin / 60.0;
  return (float)msLeft(now) / totalMs;
}
uint16_t ringCol() {
  if (app == SETTING || app == DONE) return PINK;
  if (app == BREAK_RUN || (app == PAUSED && pausedApp == BREAK_RUN)) return MINT;
  return TOMATO;
}

int zPhase = 0;
void drawTop(uint32_t now) {
  ta->fillScreen(BG);
  float bob = (mood == SLEEPING) ? 3 * sin(now / 900.0) : 2 * sin(now / 600.0);
  drawEye(ta, EYE_LX, true, bob, now);
  drawEye(ta, EYE_RX, false, bob, now);

  // twinkling sparkles around the face
  if (mood != SLEEPING && mood != SAD && mood != ANGRY && mood != FOCUS && mood != SLEEPY) {
    bool party = (mood == HAPPY || mood == LOVE || mood == SQUEE || mood == WINK);
    const int sx[] = {32, 208, 120, 22, 218}, syy[] = {52, 48, 22, 100, 96};
    int n = party ? 5 : 2;
    for (int i = 0; i < n; i++) {
      float t = sin(now / 260.0 + i * 1.7);
      int s = (int)(t * (party ? 9 : 6));
      sparkle(ta, sx[i], syy[i], s, STAR);
    }
  }
  // little hearts floating up in love mode
  if (mood == LOVE) {
    for (int i = 0; i < 2; i++) {
      int p = (now / 30 + i * 55) % 110;
      int y = 130 - p, x = (i ? 212 : 28) + (i ? -1 : 1) * p / 6 + (int)(4 * sin(now / 200.0 + i));
      heartShape(ta, x, y, 5, HEART);
    }
  }
  if (mood == SLEEPING) {
    int y = 52 - zPhase / 2;
    ta->setTextColor(EYE);
    ta->setTextSize(2); ta->setCursor(160, y + 10); ta->print("z");
    ta->setTextSize(3); ta->setCursor(176, y - 12); ta->print("Z");
  }
  if (app != FACE) drawRing(ta, 0, TA_H, ringFrac(now), ringCol());
  if (mood == ANGRY) {          // throbbing anger mark (it beats like a vein)
    float s = 1.0 + 0.45 * fabs(sin(now / 160.0));
    int ax = 198 + angryShake(now), ay = 40;
    int o = (int)(8 * s), r = (int)(6 * s), cut = (int)(4 * s);
    for (int i = 0; i < 4; i++) {
      int dx = (i & 1) ? o : -o, dy = (i & 2) ? o : -o;
      ta->fillCircle(ax + dx, ay + dy, r, POUT);
      ta->fillCircle(ax + dx + (dx > 0 ? cut : -cut), ay + dy + (dy > 0 ? cut : -cut), r - 1, BG);
    }
  }
}

// ---------- cheeks + mouth ----------
void blushCheek(int cx, int cy, bool bright) {
  tb->fillRoundRect(cx - 20, cy - 8, 40, 16, 8, bright ? PINK : DPINK);
  if (bright) for (int i = -1; i <= 1; i++)            // kawaii /// lines
    thickLine(tb, cx + i * 9 - 3, cy + 5, cx + i * 9 + 3, cy - 5, 1, LINES);
}

void catMouth(int mx, int my) {                          // ω
  tb->fillCircle(mx - 8, my, 9, MOUTH); tb->fillCircle(mx - 8, my - 4, 8, BG);
  tb->fillCircle(mx + 8, my, 9, MOUTH); tb->fillCircle(mx + 8, my - 4, 8, BG);
  tb->fillRect(mx - 18, my - 12, 36, 10, BG);
}

void centerText(const char *t, int y, int size, uint16_t col) {
  tb->setTextSize(size); tb->setTextColor(col);
  tb->setCursor(120 - strlen(t) * 3 * size, y); tb->print(t);
}

void drawPomoBottom(uint32_t now) {
  const char *label = "focus";
  uint16_t lc = ringCol();
  if (app == SETTING) label = "set focus";
  if (app == BREAK_RUN) label = "break";
  if (app == PAUSED)  label = ((now / 500) % 2) ? "paused" : "";
  if (app == DONE)    label = "again?";
  centerText(label, 8, 2, lc);
  uint32_t ms = msLeft(now) + 999;
  char buf[8];
  snprintf(buf, sizeof buf, "%02lu:%02lu", (unsigned long)(ms / 60000), (unsigned long)((ms / 1000) % 60));
  centerText(buf, 30, 4, MOUTH);
  drawRing(tb, TB_Y, TB_H, ringFrac(now), ringCol());
}

void drawBottom(uint32_t now) {
  tb->fillScreen(BG);
  if (app != FACE) { drawPomoBottom(now); return; }
  int mx = 120 + (int)(lookX * 6), my = 40;
  bool bright = (mood == HAPPY || mood == LOVE || mood == WINK || mood == SQUEE);
  if (mood == ANGRY) {                                   // puffed-up cheeks that swell with each huff
    int sh = angryShake(now); mx += sh;
    float p = angryPuff(now);
    int r = 13 + (int)(7 * p);
    for (int side = -1; side <= 1; side += 2) {
      int cx = 120 + side * 70 + sh, cy = 16 + (int)(2 * p);
      tb->fillCircle(cx, cy, r, POUT);
      tb->fillCircle(cx - side * 3 - 3, cy - r / 3, max(2, r / 4), WHITE);   // shiny puff highlight
    }
  } else {
    blushCheek(EYE_LX - 16, 14, bright);
    blushCheek(EYE_RX + 16, 14, bright);
  }
  switch (mood) {
    case HAPPY:
    case LOVE:
    case SQUEE:     // open happy mouth with tongue
      tb->fillCircle(mx, my - 6, 18, MOUTH);
      tb->fillRect(mx - 20, my - 26, 40, 20, BG);
      tb->fillCircle(mx, my + 6, 8, TONGUE);
      break;
    case WINK:
      catMouth(mx, my);
      tb->fillCircle(mx + 9, my + 9, 5, TONGUE);
      break;
    case SURPRISED: {
      int r = 10 + (int)(2 * sin(now / 120.0));
      tb->fillCircle(mx, my, r, MOUTH); tb->fillCircle(mx, my, r - 4, BG);
      break; }
    case ANGRY:     // puffy pout: small wavy line
      thickLine(tb, mx - 12, my + 4, mx - 4, my, 2, MOUTH);
      thickLine(tb, mx - 4, my, mx + 4, my + 4, 2, MOUTH);
      thickLine(tb, mx + 4, my + 4, mx + 12, my, 2, MOUTH);
      break;
    case SAD: {
      tb->fillCircle(mx, my + 12, 13, MOUTH); tb->fillCircle(mx, my + 17, 13, BG);
      tb->fillRect(mx - 15, my + 12, 30, 20, BG);
      int ty = (now / 25) % 70;                          // falling tear
      int tx = EYE_LX - 8 + (int)(lookX * 12);
      tb->fillCircle(tx, ty + 6, 5, TEAR);
      tb->fillTriangle(tx - 5, ty + 5, tx + 5, ty + 5, tx, ty - 6, TEAR);
      tb->fillCircle(tx + 2, ty + 5, 1, WHITE);
      break; }
    case SLEEPY:    tb->fillCircle(mx, my, 6, MOUTH); tb->fillCircle(mx, my, 3, BG); break;
    case SLEEPING: {                                     // relaxed little mouth + snot bubble that grows and pops
      tb->fillRoundRect(mx - 7, my - 2, 14, 4, 2, MOUTH);
      uint32_t p = now % 2600;
      if (p < 2300) {
        int r = 3 + (int)(13 * p / 2300.0);
        int bx = mx + 14 + r, by = my - 6 - r / 3;
        tb->fillCircle(bx, by, r, TEAR); tb->fillCircle(bx, by, r - 2, BG);
        tb->fillCircle(bx - r / 3, by - r / 3, max(1, r / 4), WHITE);
      } else {                                           // pop!
        int bx = mx + 30, by = my - 11;
        for (int i = 0; i < 6; i++) { float a = i * PI / 3; tb->fillCircle(bx + 12 * cos(a), by + 12 * sin(a), 2, TEAR); }
      }
      break; }
    default:        catMouth(mx, my); break;             // ω
  }
}

// ---------- push to screen ----------
void render(uint32_t now) {
  static long keyB = -1;
  static uint32_t full = 0;
  if (now - full > 5000) { full = now; keyB = -1; }

  drawTop(now);                                          // top always animates (sparkles, bob)
  tft.drawRGBBitmap(0, 0, ta->getBuffer(), 240, TA_H);

  long b = mood * 1000000L + (long)(lookX * 6 + 10) * 1000;
  if (app != FACE) b = app * 100000000L + (long)(msLeft(now) / 1000) * 10 + (now / 500) % 2 + focusMin * 1000000L;
  if (mood == SAD)       b += (now / 25) % 70;
  if (mood == SURPRISED) b += (long)(2 * sin(now / 120.0)) + 5;
  if (mood == SLEEPING)  b += (now % 2600) / 60;                 // bubble grows / pops
  if (mood == ANGRY && app == FACE) b += (angryShake(now) + 10) * 10 + (long)(angryPuff(now) * 7) * 1000 + 100000;
  if (b != keyB) { keyB = b; drawBottom(now); tft.drawRGBBitmap(0, TB_Y, tb->getBuffer(), 240, TB_H); }
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN, INPUT_PULLUP);
  analogReadResolution(12);
  potMinutes();                               // remember where the knob starts
  SPI.begin(18, 19, 23);
  tft.begin(8000000);          // jumper wires get noisy above ~10 MHz
  tft.fillScreen(BG);
  ta = new GFXcanvas16(240, TA_H);
  tb = new GFXcanvas16(240, TB_H);
  if (!ta->getBuffer() || !tb->getBuffer()) Serial.println("canvas alloc FAILED");
  else Serial.printf("round bot ready, free heap %u\n", ESP.getFreeHeap());
  randomSeed(esp_random());
  lastPoke = millis();
}

void poke(uint32_t now) {
  if (mood == SLEEPING || mood == SLEEPY) { setMood(SURPRISED); nextMood = now + 2500; }
  else { Mood p[] = {HAPPY, LOVE, WINK}; afterSquee = p[random(3)]; setMood(SQUEE); nextMood = now + 900; }
  tgtX = tgtY = 0; lastPoke = now;
}
void pout(uint32_t now) { setMood(ANGRY); nextMood = now + 3000; lastPoke = now; }
void backToFace(uint32_t now) { app = FACE; setMood(NORMAL); nextMood = now + 6000; lastPoke = now; }
void startFocus(uint32_t now) {
  app = FOCUS_RUN; totalMs = focusMin * 60000UL; endAt = now + totalMs; setMood(FOCUS); tgtX = tgtY = 0;
}
void encPress(uint32_t now) {
  lastInput = now;
  switch (app) {
    case FACE:      poke(now); break;
    case SETTING:
    case DONE:      startFocus(now); break;
    case FOCUS_RUN:
    case BREAK_RUN: remainMs = endAt > now ? endAt - now : 0; pausedApp = app; app = PAUSED; setMood(SLEEPY); break;
    case PAUSED:    app = pausedApp; endAt = now + remainMs; setMood(app == FOCUS_RUN ? FOCUS : NORMAL); break;
  }
}
void encHold(uint32_t now) {
  if (app == FACE) pout(now); else backToFace(now);
}

// ---------- laptop link (deskbot_link.py on the laptop sends one line every ~2 s over USB) ----------
// "M <mood>" sets the mood the laptop wants: happy = working, pouty = doom-scrolling, sad = still scrolling
// (cries), sleeping = you walked away, normal = anything else. No line for 12 s = laptop asleep -> bot sleeps.
bool linked = false;            // true once the laptop script has talked to us
Mood hostMood = NORMAL;
uint32_t hostLast = 0, wakeUntil = 0;
String hostBuf;

Mood moodFromName(const String &s) {
  for (int i = 0; i <= FOCUS; i++) if (s == MOODS[i]) return (Mood)i;
  if (s == "angry") return ANGRY;
  return NORMAL;
}
void hostSetMood(Mood m, uint32_t now) {
  bool wasAsleep = linked && hostMood == SLEEPING;
  linked = true; hostLast = now; lastPoke = now;            // laptop is awake: never doze on our own
  if (wasAsleep && m != SLEEPING && app == FACE) {          // laptop woke up -> surprised, then its mood
    hostMood = m; setMood(SURPRISED); tgtX = tgtY = 0; wakeUntil = now + 2500; nextMood = wakeUntil;
    return;
  }
  hostMood = m;
  if (app == FACE && now > wakeUntil && m != NORMAL && mood != m) { setMood(m); nextMood = now + 4000; }
}
void readHost(uint32_t now) {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      hostBuf.trim();
      if (hostBuf.startsWith("M ")) hostSetMood(moodFromName(hostBuf.substring(2)), now);
      else if (hostBuf == "PING") hostSetMood(hostMood == SLEEPING ? NORMAL : hostMood, now);
      hostBuf = "";
    } else if (hostBuf.length() < 40) hostBuf += c;
  }
  // laptop went quiet (asleep, lid closed, script stopped) -> fall asleep with it
  if (linked && hostMood != SLEEPING && now - hostLast > 12000) {
    hostMood = SLEEPING;
    if (app == FACE) { setMood(SLEEPING); nextMood = now + 4000; }
  }
}

void loop() {
  uint32_t now = millis();
  readHost(now);

  // BOOT button: tap = poke / start / pause / resume, hold 1 s = pouty / cancel timer
  static bool was = false; static uint32_t downAt = 0; static bool held = false;
  bool down = digitalRead(BTN) == LOW;
  if (down && !was) { downAt = now; held = false; }
  if (down && !held && now - downAt > 1000) { held = true; encHold(now); }
  if (!down && was && !held) encPress(now);
  was = down;

  // potentiometer: turning it opens the timer and sets minutes
  static uint32_t potT = 0; static int lastPm = -1;
  if (now - potT > 40) {
    potT = now;
    int pm = potMinutes();
    if (lastPm < 0) lastPm = pm;
    if (pm != lastPm) {
      bool up = pm > lastPm; lastPm = pm; lastInput = now;
      if (app == FACE || app == DONE) { app = SETTING; setMood(NORMAL); }
      if (app == SETTING) { focusMin = pm; tgtX = up ? 0.8 : -0.8; tgtY = 0; }   // eyes follow the knob
    }
  }


  // pomodoro timing
  if (app == FOCUS_RUN && now >= endAt) {                 // focus done -> celebrate + break
    app = BREAK_RUN; totalMs = BREAK_MIN * 60000UL; endAt = now + totalMs;
    setMood(HAPPY); celebrateUntil = now + 5000;
  }
  if (app == BREAK_RUN && mood == HAPPY && now > celebrateUntil) setMood(NORMAL);
  if (app == BREAK_RUN && now >= endAt) { app = DONE; doneAt = now; setMood(SURPRISED); }
  if (app == DONE && now - doneAt > 60000) backToFace(now);
  if (app == SETTING && now - lastInput > 8000) backToFace(now);

  // wandering gaze
  if (mood != SLEEPING && now > nextLook) {
    if (random(3) == 0) tgtX = tgtY = 0;
    else { tgtX = random(-100, 101) / 100.0; tgtY = random(-100, 101) / 100.0; }
    nextLook = now + random(1200, 4000);
  }
  lookX += (tgtX - lookX) * 0.25;
  lookY += (tgtY - lookY) * 0.25;

  // blinking
  if (!blinking && now > nextBlink && mood != SLEEPING) startBlink();
  if (blinking) {
    float t = (now - blinkStart) / 200.0;
    blink = t < 0.5 ? t * 2 : 2 - t * 2;
    if (t >= 1) { blinking = false; blink = 0; nextBlink = now + random(2000, 6000);
                  if (random(5) == 0) nextBlink = now + 250; }   // sometimes a double blink
  }

  // mood changes (face mode only); gets sleepy after 60 s without a poke, wakes itself after a 2 min nap
  // laptop linked and it wants a specific mood (working / doom-scrolling / away / asleep): hold that face
  if (app == FACE && linked && hostMood != NORMAL && now > nextMood) {
    if (mood != hostMood) setMood(hostMood);
    nextMood = now + 3000;
  }
  if (app == FACE && now > nextMood) {
    if (mood == SQUEE) setMood(afterSquee);
    else if (mood == SLEEPING && now - lastPoke > 180000) { setMood(SURPRISED); lastPoke = now; }
    else if (now - lastPoke > 60000) setMood((mood == SLEEPY || mood == SLEEPING) ? SLEEPING : SLEEPY);
    else { Mood p[] = {NORMAL, NORMAL, NORMAL, HAPPY, LOVE, WINK, SURPRISED, SAD, ANGRY, SLEEPY};
           Mood m = p[random(10)]; if (m == mood) m = NORMAL; setMood(m); }
    nextMood = now + (mood == NORMAL ? random(6000, 12000) : random(3000, 5000));
  }

  static uint32_t zt = 0;
  if (now - zt > 120) { zt = now; zPhase = (zPhase + 1) % 60; }
  render(now);
  delay(5);
}

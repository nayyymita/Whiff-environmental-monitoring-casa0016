/*
  WHIFF - a bathroom air purifier that learns your scents
  Board: Arduino MKR WiFi 1010

  What it does
    - Reads CO2 + humidity + temperature (SCD41) and a smell index (SGP40, "VOC index": 100 = normal air).
    - Runs a 12 V fan through a MOSFET board: faster when smell or CO2 rise.
    - One 30-LED strip on D7: lower bar (yellow) = CO2 level, upper bar (orange) = smell level.
    - Dot display, 3 s each: an air picture (leaf = fresh, cloud = stale, waves = smelly, ? = checking a new smell),
      "CO2" + CO2 in ppm, then "SM" + the smell index (100 = normal);
      flower/bird + a countdown while learning or holding your scent. OLED is optional (shows words if fitted). INA226 measures the whole device's power (without it, power is estimated from the fan's rating).
    - SCENT TOKENS: put the flower or bird token on the seat and spray.
        * for 2 minutes the fan stops and the smell is NOT treated as stale air
        * meanwhile Whiff records the spray's signature (how fast the smell jumps, how high it peaks,
          whether CO2 and humidity changed) and saves it for that token
    - RECOGNITION: later, with no token, a smell spike that matches a saved signature is treated as
      your scent: lights go pink, the screen names it, the fan stays low for 2 minutes (demo; 15 for real use).
      While a new smell is being checked (30 s, question mark) the fan pauses, so it is measured the same way it was taught.
    - ENERGY: during those holds it adds up the energy saved compared with running the fan normally
      (measured with the INA226).

  Pins (see the wiring table in the build guide)
    D2  hall sensor KY-003 under the seat, LEFT  (flower token)  S -> D2, middle (+) -> 3.3 V, - -> GND
    D3  hall sensor KY-003 under the seat, RIGHT (bird token)    S -> D3, middle (+) -> 3.3 V, - -> GND
        (if a sensor flickers at 3.3 V: + to 5 V and a 10k from S to GND, measure S stays under 3.3 V first)
    D5  fan PWM -> DollaTek MOSFET board PWM
    D7  LED strip data -> 220 ohm -> LED 1 (one 30-LED strip; serial 'bars' sets which LEDs make each bar)
    D6  the same LED data again (spare; the MKR's own small LED on D6 flickers with it: normal)
    D10 dot matrix DIN, D9 dot matrix CLK, D8 dot matrix CS   (3x MAX7219 8x8 modules, VCC 5 V; wires on module 1's IN end)
    SDA (11), SCL (12): SCD41, SGP40, INA226, OLED  (all powered from the MKR's VCC = 3.3 V)
    Power: 12 V adapter -> INA226 -> fan (via MOSFET) + 12->5 V step-down -> USB into the MKR. GND common to everything

  Libraries (Arduino IDE > Library Manager):
    WiFiNINA, ArduinoMqttClient, Adafruit NeoPixel, Adafruit SSD1306, Adafruit GFX Library,
    INA226 (Rob Tillaart), Adafruit SGP40 Sensor, SparkFun SCD4x Arduino Library, FlashStorage (cmaglie),
    (the dot matrix needs no library: Whiff drives it directly, slowly, like matrix_test)

  Serial monitor (115200): type  help  for the list (sensors, status, test, hall, scan, plot, fan, forget)
*/
#include <Wire.h>
#include <Adafruit_NeoPixel.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <INA226.h>
#include <Adafruit_SGP40.h>
#include <SparkFun_SCD4x_Arduino_Library.h>
#include <FlashStorage.h>
#include <WiFiNINA.h>
#include <ArduinoMqttClient.h>
#include "config.h"

// ---------------- pins ----------------
const int PIN_REED_FLOWER = 2, PIN_REED_BIRD = 3, PIN_FAN = 5, PIN_PIX = 7;
const int PIN_MX_DIN = 10, PIN_MX_CLK = 9, PIN_MX_CS = 8;   // matches the wiring (found with matrix_test2, try 6)

// ---------------- dot-matrix display (3 x 8x8 stacked = 8 wide x 24 tall) ----------------
const int MX_N = 3;
const bool MX_FIRST_IS_TOP = true;    // the module wired to the MKR is the TOP one. false if it's the bottom one
const bool MX_FLIP_X = false;         // fix the boot test pattern with these three (see the build guide)
const bool MX_FLIP_Y = false;
const bool MX_SWAP_XY = false;
const uint8_t MX_BRIGHT = 4;          // 0-15 (keep low on USB power)
const bool MX_ROT180_DEFAULT = true;  // the matrix is mounted upside down (wires at the top). Serial 'flip' toggles it

// ---------------- LEDs ----------------
// One continuous strip of N_PIX LEDs. LED 1 = the end with the data wire.
// Each bar is a run of LEDs on it: "from" = the LED at the BOTTOM of the bar (where it starts filling), "to" = the top.
// The LEDs between the two bars (and after the last one) stay off.
// Change the bars without uploading: type   bars 1 12 19 28   (lower from, lower to, upper from, upper to). It is saved.
const int N_PIX = 30;
const int PIN_PIX_ALT = 6;            // the same picture is also sent on D6, so the strip works on either data wire
const int LOWER_FROM = 1, LOWER_TO = 12, UPPER_FROM = 19, UPPER_TO = 28;   // defaults (LED numbers, 1 = first)
const uint8_t LED_BRIGHTNESS = 70;    // 0-255. Keep low: 30 LEDs at full white = ~1.8 A

// ---------------- behaviour (tune here) ----------------
const unsigned long WARMUP_S     = 60;    // SGP40 smell index needs ~45 s after power-up
const unsigned long TOKEN_HOLD_S = 120;   // token placed: fan off + learning for 2 min (demo length; a real bathroom would use longer)
const unsigned long RECOG_HOLD_S = 120;   // recognised scent: fan low for up to 2 min (demo length; 900 = 15 min for real use)
const unsigned long DECIDE_S     = 30;    // a smell spike is measured for 30 s before deciding what it is
const float EVENT_START = 15;             // smell index above its baseline by this much = a spike begins
const float EVENT_JUMP = 12;              // ...AND it rose this much in the last 10 s (a spray jumps; slow drift doesn't)
const float EVENT_MIN_PEAK = 30;          // smaller spikes are ignored
const float MATCH_MAX = 2.0;              // lower = stricter scent matching (see distance())
const float FAN_IDLE = 0.25, FAN_HOLD_LOW = 0.20;   // fan duty 0..1
const float VOC_GOOD = 100, VOC_BAD = 250;          // smell index range for the fan + orange bar
const float CO2_GOOD = 600, CO2_BAD = 1400;         // ppm range for the fan + yellow bar
const float FAN_W_DEFAULT = 2.5;                    // used if the INA226 is missing (12 V x 0.21 A)

// ---------------- objects ----------------
Adafruit_NeoPixel pixA(N_PIX, PIN_PIX, NEO_GRB + NEO_KHZ800);       // the strip on D7
Adafruit_NeoPixel pixB(N_PIX, PIN_PIX_ALT, NEO_GRB + NEO_KHZ800);   // same picture on D6
struct Strip {                 // index 0 = LED 1
  void begin() { pixA.begin(); pixB.begin(); }
  void setBrightness(uint8_t b) { pixA.setBrightness(b); pixB.setBrightness(b); }
  void clear() { pixA.clear(); pixB.clear(); }
  void show() { pixA.show(); pixB.show(); }
  void setPixelColor(int i, uint32_t c) { if (i >= 0 && i < N_PIX) { pixA.setPixelColor(i, c); pixB.setPixelColor(i, c); } }
  static uint32_t Color(uint8_t r, uint8_t g, uint8_t b) { return Adafruit_NeoPixel::Color(r, g, b); }
} pix;
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
INA226 ina(0x40);
const float INA_SHUNT_OHM = 0.010;   // the R010 resistor on the PENGLIN board
Adafruit_SGP40 sgp;
SCD4x scd;
WiFiClient wifi;
MqttClient mqtt(wifi);
bool okOled = false, okIna = false, okSgp = false, okScd = false;

// ---------------- learned scents (kept in flash, survive power-off; erased by a new upload) ----------------
struct Scent { uint8_t n; float rise, peak, dco2, drh, fade; };
struct Store { uint32_t magic; Scent s[2]; };
FlashStorage(flashStore, Store);
struct LedCfg { uint32_t magic; int16_t loFrom, loTo, upFrom, upTo; };
FlashStorage(ledStore, LedCfg);
const uint32_t LED_MAGIC = 0x4C454431;   // "LED1"
LedCfg bars = {LED_MAGIC, LOWER_FROM, LOWER_TO, UPPER_FROM, UPPER_TO};
unsigned long ledHoldUntil = 0;           // serial 'led' / 'bars' pause the normal lights for a few seconds
struct DispCfg { uint32_t magic; uint8_t rot180; };
FlashStorage(dispStore, DispCfg);
const uint32_t DISP_MAGIC = 0x44495331;  // "DIS1"
DispCfg disp = {DISP_MAGIC, MX_ROT180_DEFAULT};
unsigned long mxHoldUntil = 0;            // serial 'flip' shows the test pattern for a few seconds
Store store;
struct BootLog { uint32_t magic; uint16_t starts, powerOn, brownOut, button, watchdog, software; };
FlashStorage(bootStore, BootLog);
const uint32_t BOOT_MAGIC = 0x424F4F31;  // "BOO1"
BootLog boots;
const char* bootWhy = "unknown";
const uint32_t MAGIC = 0x57486631;   // "WHf1"
const char* TOKEN_NAME[2] = {"flower", "bird"};
const char* SCENT_NAME[2] = {SCENT_NAME_FLOWER, SCENT_NAME_BIRD};

// ---------------- state ----------------
enum Mode { WARMUP, NORMAL, TOKEN, RECOGNISED };
enum Air { FRESH, STALE, SMELLY, CHECKING };      // what the dot display names in NORMAL mode
const char* AIR_NAME[] = {"fresh", "stale", "smelly", "checking"};
Air air = FRESH;
const float STALE_CO2 = 1000, STALE_RH = 75;      // stale air: CO2 above this (ppm) or humidity above this (%)
const float SMELLY_LEVEL = 0.3;                   // smelly: smell level above 30% of the VOC_GOOD..VOC_BAD range
Mode mode = WARMUP;
const char* MODE_NAME[] = {"warmup", "normal", "token", "recognised"};
unsigned long modeSince = 0, bootMs = 0;
int scentIdx = -1;                 // which scent the current hold is for

float co2 = 0, tempC = 22, rh = 50, voc = 100, vocBase = 100;
float powerW = 0, pIdleW = 0, pFanW = FAN_W_DEFAULT;
double usedJ = 0, savedJ = 0;
int fanForce = -1;                 // serial "fan 0..100" forces the fan, "fan auto" (-1) hands it back
float fanDuty = 0, wouldDuty = 0;
unsigned long kickUntil = 0;

// spike tracking (used for recognition and for teaching)
struct Spike { bool active, decided; unsigned long t0; float base, peak, tPeak, co2_0, rh_0, fade; } sp;

int tokenNow = -1, tokenRaw = -1; unsigned long tokenRawSince = 0;
char msg[40] = ""; unsigned long msgUntil = 0;
bool taughtThisHold = false;

// start counter (defined here, after all the types, so the Arduino IDE's automatic prototypes compile)
void logBoot() {                          // call first thing in setup()
#if defined(ARDUINO_ARCH_SAMD)
  uint8_t rc = PM->RCAUSE.reg;            // why the chip last reset (SAMD21)
#else
  uint8_t rc = 0;
#endif
  boots = bootStore.read();
  if (boots.magic != BOOT_MAGIC) { memset(&boots, 0, sizeof(boots)); boots.magic = BOOT_MAGIC; }
  boots.starts++;
  if (rc & 0x06)      { boots.brownOut++; bootWhy = "BROWN-OUT (the power dipped)"; }
  else if (rc & 0x20) { boots.watchdog++; bootWhy = "watchdog"; }
  else if (rc & 0x40) { boots.software++; bootWhy = "software (an upload)"; }
  else if (rc & 0x10) { boots.button++;   bootWhy = "reset button"; }
  else if (rc & 0x01) { boots.powerOn++;  bootWhy = "power switched on (or a cable swapped)"; }
  bootStore.write(boots);
}
void printBoots() {
  Serial.print("Starts since upload: "); Serial.print(boots.starts);
  Serial.print(" (power on "); Serial.print(boots.powerOn); Serial.print(", BROWN-OUT "); Serial.print(boots.brownOut);
  Serial.print(", reset button "); Serial.print(boots.button); Serial.print(", software "); Serial.print(boots.software);
  Serial.print(", watchdog "); Serial.print(boots.watchdog); Serial.print(") | this start: "); Serial.print(bootWhy);
  Serial.print(" | running for "); Serial.print(millis() / 60000UL); Serial.println(" min");
}

// ================= helpers =================
void publish(bool now);
void say(const char* m, unsigned long ms);
float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
float smellLevel() { return clamp01((voc - VOC_GOOD) / (VOC_BAD - VOC_GOOD)); }
float co2Level()   { return co2 <= 0 ? 0 : clamp01((co2 - CO2_GOOD) / (CO2_BAD - CO2_GOOD)); }
unsigned long secsIn() { return (millis() - modeSince) / 1000; }
void say(const char* m, unsigned long ms) { strncpy(msg, m, sizeof(msg) - 1); msg[sizeof(msg) - 1] = 0; msgUntil = millis() + ms; Serial.println(m); }

void setMode(Mode m, int scent) {
  if (m == mode && scent == scentIdx) return;
  // leaving a hold: the scent is still in the air, so treat today's air as the new baseline
  if ((mode == TOKEN || mode == RECOGNISED) && m == NORMAL) { vocBase = max(vocBase, voc); sp.active = false; }
  mode = m; scentIdx = scent; modeSince = millis();
  Serial.print("MODE -> "); Serial.print(MODE_NAME[m]); if (scent >= 0) { Serial.print(" ("); Serial.print(SCENT_NAME[scent]); Serial.print(")"); } Serial.println();
  publish(true);
}

float distance(const Scent& s, float rise, float peak, float dco2, float drh) {
  return fabs(rise - s.rise) / max(4.0f, 0.5f * s.rise)
       + fabs(peak - s.peak) / max(25.0f, 0.4f * s.peak)
       + fabs(dco2 - s.dco2) / 80.0f
       + fabs(drh - s.drh) / 4.0f;
}

void saveScent(int k) {
  Scent& s = store.s[k];
  float rise = sp.tPeak, peak = sp.peak - sp.base, dco2 = (co2 > 0 && sp.co2_0 > 0) ? co2 - sp.co2_0 : 0, drh = rh - sp.rh_0;
  uint8_t n = min((int)s.n, 4);                       // running average over the last ~5 teachings
  s.rise = (s.rise * n + rise) / (n + 1); s.peak = (s.peak * n + peak) / (n + 1);
  s.dco2 = (s.dco2 * n + dco2) / (n + 1); s.drh = (s.drh * n + drh) / (n + 1);
  s.fade = sp.fade > 0 ? (n ? (s.fade * n + sp.fade) / (n + 1) : sp.fade) : s.fade;
  s.n = min(255, s.n + 1);
  store.magic = MAGIC; flashStore.write(store);
  char b[40]; snprintf(b, sizeof(b), "Learned %s (%d)", TOKEN_NAME[k], s.n); say(b, 8000);
  Serial.print("  rise "); Serial.print(rise); Serial.print(" s, peak +"); Serial.print(peak);
  Serial.print(", dCO2 "); Serial.print(dco2); Serial.print(" ppm, dRH "); Serial.println(drh);
}

// ================= sensors =================
unsigned long scdAt = 0, sgpAt = 0;   // when the CO2 and smell sensors last gave a fresh reading (for the 'sensors' check)
void readSensors() {          // called once per second
  static unsigned long retryAt = 0;
  if ((!okScd || !okSgp) && millis() - retryAt > 15000UL) {
    retryAt = millis();
    if (!okSgp && (okSgp = sgp.begin())) Serial.println("SGP40 found");
    if (!okScd && (okScd = scd.begin())) Serial.println("SCD41 found");
  }
  if (okScd && scd.readMeasurement()) { co2 = scd.getCO2(); tempC = scd.getTemperature(); rh = scd.getHumidity(); scdAt = millis(); }
  if (okSgp) { int32_t v = sgp.measureVocIndex(tempC, rh); if (v > 0) { voc = v; sgpAt = millis(); } }
  if (okIna) powerW = ina.getPower();          // watts
}

void calibrateFan() {         // measure what the fan alone costs: off vs full
  if (!okIna) {                // no power sensor: just spin the fan at full for 3 s so you can see it works
    Serial.println("Fan test: full for 3 s. No INA226, so power is ESTIMATED from the fan's rating: 2.5 W at full, less at lower speeds");
    analogWrite(PIN_FAN, 255); delay(3000); analogWrite(PIN_FAN, 0);
    return;
  }
  analogWrite(PIN_FAN, 0); delay(1500);
  float p0 = 0; for (int i = 0; i < 10; i++) { p0 += ina.getPower() * 1000.0f; delay(50); }
  analogWrite(PIN_FAN, 255); delay(2500);
  float p1 = 0; for (int i = 0; i < 10; i++) { p1 += ina.getPower() * 1000.0f; delay(50); }
  analogWrite(PIN_FAN, 0);
  pIdleW = p0 / 10000.0f; float f = (p1 - p0) / 10000.0f;
  if (f > 0.3f && f < 10) pFanW = f;
  Serial.print("Power: idle "); Serial.print(pIdleW); Serial.print(" W, fan at full adds "); Serial.print(pFanW); Serial.println(" W");
}

// ================= tokens =================
bool hallWatch = true;            // serial "hall" turns this off/on: prints every time a hall sensor sees / loses a magnet
int hallLast[2] = {-1, -1}, hallFlips[2] = {0, 0};
unsigned long hallCheckAt = 0;
const char* HALL_PIN[2] = {"flower D2", "bird D3"};

void readTokens() {
  bool f = digitalRead(PIN_REED_FLOWER) == LOW, b = digitalRead(PIN_REED_BIRD) == LOW;
  bool now[2] = {f, b};
  for (int k = 0; k < 2; k++) if ((int)now[k] != hallLast[k]) {
    if (hallLast[k] >= 0) hallFlips[k]++;
    hallLast[k] = now[k];
    if (hallWatch) { Serial.print("Hall "); Serial.print(HALL_PIN[k]); Serial.println(now[k] ? ": MAGNET" : ": no magnet"); }
  }
  if (millis() - hallCheckAt > 30000UL) {                      // a sensor that keeps flipping on its own is faulty
    for (int k = 0; k < 2; k++) if (hallFlips[k] > 8) {
      Serial.print("WARNING: hall sensor "); Serial.print(HALL_PIN[k]);
      Serial.println(" is flickering by itself. Check its 3 wires, keep loose magnets away, or try it on 5 V (see build guide).");
    }
    hallFlips[0] = hallFlips[1] = 0; hallCheckAt = millis();
  }
  int raw = (f && !b) ? 0 : (b && !f) ? 1 : -1;
  if (raw != tokenRaw) { tokenRaw = raw; tokenRawSince = millis(); }
  if (millis() - tokenRawSince < 1000 || raw == tokenNow) return;    // the magnet must stay put for 1 s
  int prev = tokenNow; tokenNow = raw;
  if (mode == TOKEN && tokenNow == scentIdx) return;                  // same token again while learning: keep learning, don't restart
  if (tokenNow >= 0 && prev < 0 && mode != WARMUP) {           // a token was just placed
    Serial.print("Token placed: "); Serial.println(TOKEN_NAME[tokenNow]);
    sp.active = false; taughtThisHold = false;
    setMode(TOKEN, tokenNow);
    say("Spray now", 10000);
  }
}

// ================= spike detection / learning / recognition =================
void trackSpike() {           // once per second
  if (mode == WARMUP) return;
  static float vocHist[10]; static int vh = 0; static bool vhFull = false;   // the smell index over the last 10 s
  float vocAgo = vhFull ? vocHist[vh] : voc;
  vocHist[vh] = voc; vh = (vh + 1) % 10; if (vh == 0) vhFull = true;
  float t = (millis() - sp.t0) / 1000.0f;
  if (!sp.active) {
    if (mode == RECOGNISED) return;
    if (voc - vocBase > EVENT_START && voc - vocAgo >= EVENT_JUMP) {     // only a real jump starts a spike
      sp = {true, false, millis(), vocBase, voc, 0, co2, rh, 0};
      Serial.print("Spike started, smell "); Serial.println(voc);
    } else if (mode == NORMAL) {                                   // no jump: slow drift, so the baseline follows it
      vocBase += (voc - vocBase) / 120.0f;                       // slow baseline, ~2 min (follows the room both ways)
    }
    return;
  }
  if (voc > sp.peak) { sp.peak = voc; sp.tPeak = min(t, (float)DECIDE_S); }
  float rel = sp.peak - sp.base;
  if (sp.fade == 0 && sp.peak > voc && voc < sp.base + rel / 2 && t > DECIDE_S) sp.fade = t - sp.tPeak;

  if (!sp.decided && t >= DECIDE_S) {
    sp.decided = true;
    if (rel < EVENT_MIN_PEAK) { sp.active = false; vocBase = max(vocBase, voc - 5); Serial.println("Spike too small, ignored"); return; }
    if (mode == TOKEN) {                                          // teaching
      saveScent(scentIdx); taughtThisHold = true;
    } else if (mode == NORMAL) {                                  // recognition
      float dco2 = (co2 > 0 && sp.co2_0 > 0) ? co2 - sp.co2_0 : 0, drh = rh - sp.rh_0;
      int best = -1; float bestD = 1e9;
      for (int k = 0; k < 2; k++) if (store.s[k].n) {
        float d = distance(store.s[k], sp.tPeak, rel, dco2, drh);
        Serial.print("  distance to "); Serial.print(SCENT_NAME[k]); Serial.print(": "); Serial.println(d);
        if (d < bestD) { bestD = d; best = k; }
      }
      if (best >= 0 && bestD < MATCH_MAX) { setMode(RECOGNISED, best); say("Recognised!", 6000); }
      else Serial.println("Not a known scent: treating as stale air");
    }
  }
  if (sp.decided && (voc < sp.base + 10 || t > 300)) {            // spike over (or the room just stays like this:
    if (voc >= sp.base + 10) vocBase = voc;                        //  then that is the new normal, so it doesn't re-trigger)
    sp.active = false;
  }
}

void updateMode() {
  switch (mode) {
    case WARMUP:
      if (millis() - bootMs > WARMUP_S * 1000UL) { vocBase = max(voc, 100.0f); setMode(NORMAL, -1); }   // the smell index still climbs to ~100 after power-up
      break;
    case TOKEN:
      if (secsIn() >= TOKEN_HOLD_S) {
        if (taughtThisHold) setMode(RECOGNISED, scentIdx);      // the scent you just sprayed is still in the air
        else { say("No spray seen", 6000); setMode(NORMAL, -1); }
      }
      break;
    case RECOGNISED: {                                          // ends after 15 min, or 1 min after the scent has faded
      static unsigned long calmSince = 0;
      if (voc < vocBase + 10) { if (!calmSince) calmSince = millis(); } else calmSince = 0;
      bool faded = calmSince && millis() - calmSince > 60000UL && secsIn() > 120;
      if (secsIn() >= RECOG_HOLD_S || faded) { calmSince = 0; if (faded) say("Scent faded", 5000); setMode(NORMAL, -1); }
      break;
    }
    default: break;
  }
}

// ================= air state (fresh / stale / smelly) =================
void updateAir() {
  Air a;
  if (sp.active && !sp.decided) a = CHECKING;                       // a spike is being measured (30 s)
  else if (smellLevel() > SMELLY_LEVEL) a = SMELLY;
  else if ((co2 > STALE_CO2) || rh > STALE_RH) a = STALE;
  else a = FRESH;
  if (a != air) { air = a; Serial.print("Air: "); Serial.println(AIR_NAME[air]); publish(true); }
}

// ================= fan + energy =================
void updateFan() {            // once per second
  float lvl = max(smellLevel(), co2Level());
  wouldDuty = (mode == WARMUP) ? FAN_IDLE : FAN_IDLE + (1 - FAN_IDLE) * lvl;   // what a normal purifier would do
  float d;
  if (mode == TOKEN) d = 0;
  else if (mode == RECOGNISED) d = FAN_HOLD_LOW;
  else if (mode == NORMAL && sp.active && !sp.decided) d = 0;              // checking a new smell (30 s): fan paused, so every spray
                                                                           //  is measured the same way as when it was taught (fan off)
  else d = wouldDuty;
  if (d > 0 && fanDuty == 0) kickUntil = millis() + 400;                  // kick-start from standstill
  fanDuty = d;
  float dutyNow = fanForce >= 0 ? fanForce / 100.0f : fanDuty;            // the speed the fan is really at
  float pNow = okIna ? powerW : pIdleW + dutyNow * pFanW;
  if (!okIna) powerW = pNow;                                               // no INA226: show the estimate (fan only) everywhere
  usedJ += pNow;
  if (mode == TOKEN || mode == RECOGNISED) savedJ += max(0.0f, (pIdleW + wouldDuty * pFanW) - pNow);
}

bool plotOn = false;          // serial: "plot" streams numbers for Tools > Serial Plotter
bool powerOn = false;         // serial: "power" prints the power reading every 2 s
bool logOn = false;           // serial: "log" prints a tab-separated line every 2 s (paste into the test sheet's Raw log)
String logRun = "run1";       // serial: "run <name>" labels every logged line, e.g. "run bare1", "run inside-fanoff"
String logNote = "";          // serial: "mark <text>" tags the next logged line, e.g. "mark step1" or "mark spray1"
// serial test: "fan 0..100" forces the fan, "fan auto" hands it back
void writeFan() {
  if (fanForce >= 0) { analogWrite(PIN_FAN, fanForce * 255 / 100); return; }
  analogWrite(PIN_FAN, millis() < kickUntil ? 255 : (int)(fanDuty * 255));
}

// ================= lights =================
int barLen(int from, int to) { return abs(to - from) + 1; }
int barIdx(int from, int to, int i) { return (from <= to ? from + i : from - i) - 1; }   // i = 0 is the bar's bottom LED
void fillBar(int from, int to, uint32_t c) { for (int i = 0; i < barLen(from, to); i++) pix.setPixelColor(barIdx(from, to, i), c); }
void setBar(int from, int to, float level, uint32_t col) {
  int n = barLen(from, to);
  int lit = (int)roundf(level * n); if (lit < 1) lit = 1;                  // always one LED as a pilot light
  for (int i = 0; i < n; i++) pix.setPixelColor(barIdx(from, to, i), i < lit ? col : 0);
}

void updateLights() {         // ~30 times a second
  if (millis() < ledHoldUntil) return;                                       // 'led' / 'bars' test is showing
  float t = millis() / 1000.0f;
  int nLo = barLen(bars.loFrom, bars.loTo), nUp = barLen(bars.upFrom, bars.upTo);
  pix.clear();                                                               // LEDs outside the two bars stay off
  if (mode == WARMUP) {                                                      // blue dot runs up the lower bar, then the upper
    int p = (int)(t * 8) % (nLo + nUp);
    if (p < nLo) pix.setPixelColor(barIdx(bars.loFrom, bars.loTo, p), pix.Color(80, 120, 255));
    else pix.setPixelColor(barIdx(bars.upFrom, bars.upTo, p - nLo), pix.Color(80, 120, 255));
  } else if (mode == TOKEN || mode == RECOGNISED) {
    float br = mode == TOKEN ? 0.35f + 0.65f * (0.5f + 0.5f * sinf(t * 2.2f)) : 0.6f;   // breathe while learning
    uint32_t c = pix.Color(255 * br, 70 * br, 130 * br);
    fillBar(bars.loFrom, bars.loTo, c); fillBar(bars.upFrom, bars.upTo, c);
  } else {
    setBar(bars.loFrom, bars.loTo, co2Level(), pix.Color(255, 190, 0));      // yellow = CO2
    setBar(bars.upFrom, bars.upTo, smellLevel(), pix.Color(255, 80, 0));     // orange = smell
    if (sp.active && !sp.decided && (millis() / 250) % 2)                    // a new smell: bar flashes for 30 s
      fillBar(bars.upFrom, bars.upTo, 0);
  }
  pix.show();
}

void showBarMap(unsigned long ms) {   // lower bar yellow, upper bar orange, the bottom LED of each white
  pix.clear();
  fillBar(bars.loFrom, bars.loTo, pix.Color(255, 190, 0)); fillBar(bars.upFrom, bars.upTo, pix.Color(255, 80, 0));
  pix.setPixelColor(bars.loFrom - 1, pix.Color(255, 255, 255)); pix.setPixelColor(bars.upFrom - 1, pix.Color(255, 255, 255));
  pix.show(); ledHoldUntil = millis() + ms;
  Serial.print("LED bars: lower (CO2) LED "); Serial.print(bars.loFrom); Serial.print(" -> "); Serial.print(bars.loTo);
  Serial.print(", upper (smell) LED "); Serial.print(bars.upFrom); Serial.print(" -> "); Serial.print(bars.upTo);
  Serial.println("   (white = bottom of each bar)");
}

// ================= dot-matrix display =================
uint8_t fb[24];                                    // one byte per row, bit 7 = leftmost dot
const uint8_t DIGIT[10][5] = {                     // 3x5 digits, low 3 bits used
  {7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},
  {7,4,7,1,7},{7,4,7,5,7},{7,1,1,1,1},{7,5,7,5,7},{7,5,7,1,7}};
const uint8_t ICON[2][8] = {
  {0x1C,0x2A,0x3E,0x2A,0x1C,0x08,0x18,0x08},       // flower (head, stem, leaf)
  {0x00,0x60,0xF0,0x7F,0x3E,0x1C,0x08,0x00}};      // bird
const uint8_t AIR_ICON[4][8] = {
  {0x07,0x1F,0x3E,0x7E,0x7C,0x78,0x40,0x80},       // fresh: leaf
  {0x00,0x18,0x3C,0x7E,0xFF,0xFF,0x00,0x00},       // stale: cloud
  {0x24,0x48,0x24,0x12,0x24,0x48,0x24,0x00},       // smelly: wavy lines
  {0x3C,0x42,0x02,0x0C,0x10,0x00,0x10,0x00}};      // checking: question mark

// MAX7219 driver: the same slow signals that worked in matrix_test.ino (no library)
void mxByte(uint8_t b) {
  for (int i = 7; i >= 0; i--) {
    digitalWrite(PIN_MX_CLK, LOW); digitalWrite(PIN_MX_DIN, (b >> i) & 1); delayMicroseconds(10);
    digitalWrite(PIN_MX_CLK, HIGH); delayMicroseconds(10);
  }
  digitalWrite(PIN_MX_CLK, LOW);
}
void mxSend(uint8_t reg, const uint8_t* val) {     // val[m] goes to module m (0 = the one wired to the MKR)
  digitalWrite(PIN_MX_CS, LOW); delayMicroseconds(10);
  for (int m = MX_N - 1; m >= 0; m--) { mxByte(reg); mxByte(val[m]); }   // the far module's bytes go first
  delayMicroseconds(10); digitalWrite(PIN_MX_CS, HIGH); delayMicroseconds(10);
}
void mxReg(uint8_t reg, uint8_t val) {             // the same setting to every module
  uint8_t a[MX_N]; memset(a, val, sizeof(a)); mxSend(reg, a);
}
void mxInit(uint8_t bright) {                      // test off, no decode, all 8 rows, brightness, wake up
  mxReg(0x0F, 0); mxReg(0x09, 0); mxReg(0x0B, 7); mxReg(0x0A, bright); mxReg(0x0C, 1);
}
void mxClear() { memset(fb, 0, sizeof(fb)); }
const uint8_t LET_C[5] = {7,4,4,4,7}, LET_O[5] = {7,5,5,5,7}, LET_S[5] = {7,4,7,1,7}, LET_M[5] = {5,7,7,5,5};
void mxGlyph(const uint8_t* g, int x, int y) { for (int r = 0; r < 5; r++) fb[y + r] |= (g[r] << 5) >> x; }
void mxDigit(int d, int x, int y) {                // x = 0 or 4, y = top row
  for (int r = 0; r < 5; r++) fb[y + r] |= (DIGIT[d][r] << 5) >> x;
}
void mxPair(int v, int y) { v = constrain(v, 0, 99); mxDigit(v / 10, 0, y); mxDigit(v % 10, 4, y); }
void mxNumber4(int v, int y) { v = constrain(v, 0, 9999); if (v >= 100) mxPair(v / 100, y); mxPair(v % 100, y + 6); }   // 4 digits as 2 rows
void mxIcon(int k, int y) { for (int r = 0; r < 8; r++) fb[y + r] |= ICON[k][r]; }
void mxAirIcon(int k, int y) { for (int r = 0; r < 8; r++) fb[y + r] |= AIR_ICON[k][r]; }

void mxShow() {
  uint8_t mb[MX_N][8]; memset(mb, 0, sizeof(mb));
  for (int y = 0; y < 8 * MX_N; y++) for (int x = 0; x < 8; x++) {
    if (!(fb[y] & (0x80 >> x))) continue;
    int yy = disp.rot180 ? 8 * MX_N - 1 - y : y, xx = disp.rot180 ? 7 - x : x;   // upside-down mounting
    int m = yy / 8; if (!MX_FIRST_IS_TOP) m = MX_N - 1 - m;
    int r = yy % 8, c = xx;
    if (MX_FLIP_X) c = 7 - c;
    if (MX_FLIP_Y) r = 7 - r;
    if (MX_SWAP_XY) { int t = r; r = c; c = t; }
    mb[m][r] |= 0x80 >> c;
  }
  for (int r = 0; r < 8; r++) { uint8_t a[MX_N]; for (int m = 0; m < MX_N; m++) a[m] = mb[m][r]; mxSend(r + 1, a); }
}

void mxTestPattern() {      // top row full, left column full, one dot bottom-right
  mxClear(); fb[0] = 0xFF; for (int y = 0; y < 24; y++) fb[y] |= 0x80; fb[23] |= 0x01; mxShow();
}

void drawMatrix() {         // twice a second
  static unsigned long lastInit = 0;
  if (millis() < mxHoldUntil) return;                                      // 'flip' test pattern is showing
  if (millis() - lastInit > 2000) { lastInit = millis(); mxInit(MX_BRIGHT); }
  mxClear();
  if (mode == WARMUP) {
    int y = (millis() / 150) % 24; fb[y] = 0xFF;                           // scanning line
  } else if (mode == TOKEN) {
    unsigned long left = TOKEN_HOLD_S - min(TOKEN_HOLD_S, secsIn());
    if ((millis() / 500) % 2 || taughtThisHold) mxIcon(scentIdx, 1);     // top: flower or bird, blinks until learned
    mxPair(left / 60, 12); mxPair(left % 60, 18);                         // bottom: countdown mm / ss
  } else if (mode == RECOGNISED) {
    unsigned long left = RECOG_HOLD_S - min(RECOG_HOLD_S, secsIn());
    mxIcon(scentIdx, 1);                                                  // top: your scent's icon
    mxPair(left / 60, 12); mxPair(left % 60, 18);                         // bottom: time left on the quiet hold
  } else {
    // three pages, 3 s each:
    //   1. the air picture: leaf = fresh, cloud = stale (CO2 or humidity high), waves = smelly, ? = checking a new smell
    //   2. "CO" + small "2", then CO2 in ppm (13/62 = 1362)
    //   3. "SM", then the smell index (100 = normal air)
    // While a new smell is being checked (30 s): only the ? and SM pages, both blinking. No CO2 reading: no CO2 page.
    bool checking = air == CHECKING, blinkOn = (millis() / 300) % 2;
    bool co2Page = co2 > 0 && !checking;
    int page = (millis() / 3000) % (co2Page ? 3 : 2);                     // 0 = picture, then CO2 (if shown), then SM
    if (page == 0) {
      if (!checking || blinkOn) mxAirIcon(air, 8);                          // the picture, in the middle
    } else if (page == 1 && co2Page) {
      mxGlyph(LET_C, 0, 0); mxGlyph(LET_O, 4, 0); mxDigit(2, 4, 6);      // "CO" with the "2" below on the right
      mxNumber4((int)co2, 12);
    } else {
      if (!checking || blinkOn) { mxGlyph(LET_S, 0, 0); mxGlyph(LET_M, 4, 0); }
      mxNumber4((int)voc, 12);
    }
  }
  mxShow();
}

// ================= screen =================
void drawScreen() {           // twice a second
  if (!okOled) return;
  oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE); oled.setTextSize(1); oled.setCursor(0, 0);
  oled.print("whiff"); oled.setCursor(98, 0); oled.print(WiFi.status() == WL_CONNECTED ? "wifi" : "");
  char b[24];
  if (mode == WARMUP) {
    oled.setCursor(0, 20); oled.setTextSize(2); oled.print("warming"); oled.setCursor(0, 40); oled.print("up "); oled.print(WARMUP_S - min(WARMUP_S, (millis() - bootMs) / 1000)); oled.print("s");
  } else if (mode == TOKEN) {
    unsigned long left = TOKEN_HOLD_S - min(TOKEN_HOLD_S, secsIn());
    oled.setCursor(0, 12); oled.print(TOKEN_NAME[scentIdx]); oled.print(": "); oled.print(SCENT_NAME[scentIdx]);
    oled.setTextSize(2); oled.setCursor(0, 26);
    oled.print(millis() < msgUntil ? msg : (taughtThisHold ? "got it" : (sp.active ? "learning" : "spray now")));
    oled.setTextSize(1); oled.setCursor(0, 48); snprintf(b, sizeof(b), "fan paused %lu:%02lu", left / 60, left % 60); oled.print(b);
  } else if (mode == RECOGNISED) {
    unsigned long left = RECOG_HOLD_S - min(RECOG_HOLD_S, secsIn());
    oled.setCursor(0, 12); oled.print("recognised:");
    oled.setTextSize(2); oled.setCursor(0, 24); oled.print(SCENT_NAME[scentIdx]);
    oled.setTextSize(1); oled.setCursor(0, 46); snprintf(b, sizeof(b), "fan low %lu:%02lu", left / 60, left % 60); oled.print(b);
    oled.setCursor(0, 56); oled.print("saved "); oled.print(savedJ / 3600.0, 3); oled.print(" Wh");
  } else {
    oled.setCursor(0, 12); oled.print("CO2   "); oled.print((int)co2); oled.print(" ppm");
    oled.setCursor(0, 22); oled.print("smell "); oled.print((int)voc); oled.print(sp.active && !sp.decided ? "  checking.." : "");
    oled.setCursor(0, 32); oled.print("fan   "); oled.print((int)(fanDuty * 100)); oled.print("%  "); oled.print(powerW, 1); oled.print(" W");
    oled.setCursor(0, 42); oled.print(tempC, 1); oled.print(" C  "); oled.print((int)rh); oled.print("% RH");
    oled.setCursor(0, 54);
    if (millis() < msgUntil) oled.print(msg); else { oled.print("saved "); oled.print(savedJ / 3600.0, 3); oled.print(" Wh"); }
  }
  oled.display();
}

// ================= network =================
void netLoop() {
#if USE_WIFI
  static unsigned long lastTry = 0;
  bool busy = mode == TOKEN || (sp.active && !sp.decided);      // never block during learning/deciding
  if (WiFi.status() != WL_CONNECTED) {
    if (busy || (lastTry && millis() - lastTry < 60000UL)) return;
    lastTry = millis();
#ifdef WIFI_SSID2                                                // two networks (e.g. home + lab): try them in turn
    static int net = 0;
    const char* ssid = net ? WIFI_SSID2 : WIFI_SSID; const char* pass = net ? WIFI_PASS2 : WIFI_PASS; net ^= 1;
#else
    const char* ssid = WIFI_SSID; const char* pass = WIFI_PASS;
#endif
    Serial.print("Wi-Fi: connecting to "); Serial.println(ssid);
    WiFi.begin(ssid, pass);                                      // blocks a few seconds
    return;
  }
  if (!mqtt.connected()) {
    if (busy || (lastTry && millis() - lastTry < 30000UL)) return;
    lastTry = millis();
    if (strlen(MQTT_USER)) mqtt.setUsernamePassword(MQTT_USER, MQTT_PASSWD);
    Serial.println(mqtt.connect(MQTT_HOST, MQTT_PORT) ? "MQTT connected" : "MQTT failed");
    return;
  }
  mqtt.poll();
#endif
}

void publish(bool now) {
#if USE_WIFI
  static unsigned long last = 0;
  if (!now && millis() - last < 10000UL) return;
  last = millis();
  if (WiFi.status() != WL_CONNECTED || !mqtt.connected()) return;
  String j = "{\"co2\":" + String((int)co2) + ",\"temp\":" + String(tempC, 1) + ",\"rh\":" + String(rh, 1)
           + ",\"smell\":" + String((int)voc) + ",\"fan\":" + String((int)(fanDuty * 100))
           + ",\"power_w\":" + String(powerW, 2) + ",\"power_src\":\"" + (okIna ? "measured" : "estimated") + "\"" + ",\"used_wh\":" + String(usedJ / 3600.0, 3)
           + ",\"saved_wh\":" + String(savedJ / 3600.0, 3) + ",\"mode\":\"" + MODE_NAME[mode] + "\"" + ",\"air\":\"" + (mode == RECOGNISED ? "your scent" : AIR_NAME[air]) + "\""
           + ",\"scent\":\"" + (scentIdx >= 0 ? SCENT_NAME[scentIdx] : "none") + "\""
           + ",\"token\":\"" + (tokenNow >= 0 ? TOKEN_NAME[tokenNow] : "none") + "\""
           + ",\"starts\":" + String(boots.starts) + ",\"uptime_min\":" + String(millis() / 60000UL) + "}";
  mqtt.beginMessage(MQTT_TOPIC, true); mqtt.print(j); mqtt.endMessage();
#else
  (void)now;
#endif
}

// ================= hardware test (serial: test) =================
void hwTest() {
  Serial.println("TEST 1/4  dot matrix: ALL dots on (3 s)");
  mxInit(2); for (int r = 1; r <= 8; r++) mxReg(r, 0xFF);
  delay(3000);
  Serial.println("TEST 2/4  dot matrix: top row + left edge + one dot bottom-right (3 s). Take a photo!");
  mxInit(MX_BRIGHT); mxTestPattern(); delay(3000);
  Serial.println("TEST 3/4  LED strip: all RED, then all GREEN, then all BLUE (1.5 s each)");
  uint32_t cols[3] = {pix.Color(255, 0, 0), pix.Color(0, 255, 0), pix.Color(0, 0, 255)};
  for (int k = 0; k < 3; k++) { for (int i = 0; i < N_PIX; i++) pix.setPixelColor(i, cols[k]); pix.show(); delay(1500); }
  Serial.println("TEST 4/4  LED strip: the two bars (yellow = lower, orange = upper, white = bottom LED of each) (5 s)");
  showBarMap(0); delay(5000);
  Serial.println("Test done.");
}

// ================= serial commands =================
void printPower() {
  Serial.print("Power: "); Serial.print(powerW, 2);
  Serial.print(okIna ? " W (measured by the INA226)" : " W (estimated: fan rating x fan speed, no INA226)");
  Serial.print(" | fan "); Serial.print(fanForce >= 0 ? fanForce : (int)(fanDuty * 100)); Serial.print("%");
  Serial.print(" | used "); Serial.print(usedJ / 3600.0, 4); Serial.print(" Wh | saved "); Serial.print(savedJ / 3600.0, 4); Serial.println(" Wh");
}

void printStatus() {
  printBoots();
  Serial.print("mode "); Serial.print(MODE_NAME[mode]); Serial.print(" | CO2 "); Serial.print(co2); Serial.print(" | smell "); Serial.print(voc);
  Serial.print(" (base "); Serial.print(vocBase); Serial.print(") | RH "); Serial.print(rh); Serial.print(" | fan "); Serial.print(fanDuty * 100);
  Serial.print("% | "); Serial.print(powerW); Serial.print(okIna ? " W measured | saved " : " W estimated | saved "); Serial.print(savedJ / 3600.0, 4); Serial.println(" Wh");
  Serial.print("  hall sensors (0 = magnet): flower D2 = "); Serial.print(digitalRead(PIN_REED_FLOWER)); Serial.print(", bird D3 = "); Serial.println(digitalRead(PIN_REED_BIRD));
  for (int k = 0; k < 2; k++) {
    Scent& s = store.s[k];
    Serial.print("  "); Serial.print(TOKEN_NAME[k]); Serial.print(" = "); Serial.print(SCENT_NAME[k]);
    if (!s.n) { Serial.println(": not learned yet"); continue; }
    Serial.print(": "); Serial.print(s.n); Serial.print(" sprays, rise "); Serial.print(s.rise); Serial.print(" s, peak +"); Serial.print(s.peak);
    Serial.print(", dCO2 "); Serial.print(s.dco2); Serial.print(", dRH "); Serial.print(s.drh); Serial.print(", fade "); Serial.print(s.fade); Serial.println(" s");
  }
}

// serial "sensors" (or "check"): asks every part if it is there right now, and shows its live reading
bool i2cAnswers(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }
const char* WIRES = "MISSING: not answering. Unplug power, push in its 4 wires (SDA row 17, SCL row 19, 3.3 V, GND), plug back in";
void ageNote(unsigned long at) {
  if (!at) { Serial.println(millis() < 60000UL ? " (still warming up, check again in a minute)" : " (answers, but NO reading yet: wait 10 s and check again)"); return; }
  unsigned long s = (millis() - at) / 1000UL;
  Serial.print(", last reading "); Serial.print(s); Serial.print(" s ago");
  Serial.println(s > 15 ? "  <- STUCK: answers but stopped reading. Unplug power and plug back in" : "");
}
void checkSensors() {
  Serial.println("--- Sensor check ---");
  int bad = 0; String missing = "";
  bool a = i2cAnswers(0x62); if (a && !okScd) okScd = scd.begin();
  Serial.print("CO2 sensor    SCD41  (0x62): ");
  if (!a) { Serial.println(WIRES); bad++; missing = missing + " CO2"; }
  else { Serial.print("OK, "); Serial.print((int)co2); Serial.print(" ppm, "); Serial.print(tempC, 1); Serial.print(" C, ");
         Serial.print((int)rh); Serial.print("% RH"); ageNote(scdAt); }
  a = i2cAnswers(0x59); if (a && !okSgp) okSgp = sgp.begin();
  Serial.print("Smell sensor  SGP40  (0x59): ");
  if (!a) { Serial.println(WIRES); bad++; missing = missing + " smell"; }
  else { Serial.print("OK, smell index "); Serial.print((int)voc); Serial.print(" (normal air "); Serial.print((int)vocBase); Serial.print(")"); ageNote(sgpAt); }
  a = i2cAnswers(0x40);
  Serial.print("Power sensor  INA226 (0x40): ");
  if (!a) { Serial.println("MISSING: power is only ESTIMATED. Check its SDA/SCL/VCC/GND wires"); bad++; missing = missing + " power"; }
  else if (!okIna) Serial.println("answers, but was not set up at start: restart the board (unplug, plug back in)");
  else { Serial.print("OK, "); Serial.print(ina.getBusVoltage(), 2); Serial.print(" V, "); Serial.print(ina.getCurrent() * 1000.0f, 0);
         Serial.print(" mA, "); Serial.print(ina.getPower(), 2); Serial.println(" W"); }
  Serial.print("Token sensors: flower D2 "); Serial.print(digitalRead(PIN_REED_FLOWER) == LOW ? "MAGNET" : "no magnet");
  Serial.print(" | bird D3 "); Serial.print(digitalRead(PIN_REED_BIRD) == LOW ? "MAGNET" : "no magnet");
  Serial.println("  (put a token on, run 'sensors' again: it should say MAGNET)");
  Serial.println("Can't check themselves: dot display and light bars (type 'test' and watch), fan (type 'fan 100', then 'fan auto')");
  if (bad) { Serial.print(">> "); Serial.print(bad); Serial.print(" MISSING:"); Serial.println(missing); }
  else Serial.println(">> All 3 sensors OK");
}

void i2cScan() {             // lists every I2C address that answers: 0x59 = SGP40, 0x62 = SCD41, 0x40 = INA226
  Serial.print("I2C scan:"); int n = 0;
  for (uint8_t a = 1; a < 127; a++) { Wire.beginTransmission(a); if (Wire.endTransmission() == 0) { Serial.print(" 0x"); Serial.print(a, HEX); n++; } }
  Serial.println(n ? "" : " nothing found (check 3.3 V, GND, SDA row 17, SCL row 19)");
}

void serialCommands() {
  if (!Serial.available()) return;
  String c = Serial.readStringUntil('\n'); c.trim();
  if (c == "forget") { memset(&store, 0, sizeof(store)); store.magic = MAGIC; flashStore.write(store); say("Scents forgotten", 5000); }
  else if (c == "status") printStatus();
  else if (c == "scan") i2cScan();
  else if (c == "sensors" || c == "check") checkSensors();
  else if (c == "test") hwTest();
  else if (c == "hall") { hallWatch = !hallWatch; Serial.println(hallWatch ? "Hall messages on" : "Hall messages off"); }
  else if (c == "power") { powerOn = !powerOn; if (powerOn) printPower(); else Serial.println("Power readings off"); }
  else if (c == "plot") { plotOn = !plotOn; Serial.println(plotOn ? "Plot on: open Tools > Serial Plotter" : "Plot off"); }
  else if (c == "log") { logOn = !logOn; if (logOn) Serial.println("run\tt_s\tco2_ppm\ttemp_c\trh_pct\tsmell_index\tfan_pct\tpower_w\tmode\tnote"); else Serial.println("Log off"); }
  else if (c.startsWith("mark")) { logNote = c.substring(4); logNote.trim(); logNote.replace("\t", " "); Serial.print("Marked: "); Serial.println(logNote); }
  else if (c.startsWith("run ")) { logRun = c.substring(4); logRun.trim(); logRun.replace("\t", " "); Serial.print("Run label: "); Serial.println(logRun); }
  else if (c == "fan auto") { fanForce = -1; Serial.println("Fan: automatic"); }
  else if (c.startsWith("fan ")) { int v = c.substring(4).toInt(); fanForce = constrain(v, 0, 100); Serial.print("Fan forced to "); Serial.print(fanForce); Serial.println("%"); }
  else if (c.startsWith("led ")) {
    int n = c.substring(4).toInt();
    if (n < 1 || n > N_PIX) { Serial.print("LED number must be 1 to "); Serial.println(N_PIX); return; }
    pix.clear(); pix.setPixelColor(n - 1, pix.Color(255, 255, 255)); pix.show(); ledHoldUntil = millis() + 6000;
    Serial.print("Only LED "); Serial.print(n); Serial.println(" is on (6 s)");
  }
  else if (c == "bars") showBarMap(8000);
  else if (c.startsWith("bars ")) {
    int a, b, d, e;
    if (sscanf(c.c_str() + 5, "%d %d %d %d", &a, &b, &d, &e) != 4 || min(min(a, b), min(d, e)) < 1 || max(max(a, b), max(d, e)) > N_PIX) {
      Serial.print("Type: bars <lower bottom> <lower top> <upper bottom> <upper top>, LED numbers 1 to "); Serial.println(N_PIX); return;
    }
    bars = {LED_MAGIC, (int16_t)a, (int16_t)b, (int16_t)d, (int16_t)e}; ledStore.write(bars);
    Serial.print("Saved. "); showBarMap(8000);
  }
  else if (c == "flip") {
    disp.rot180 = !disp.rot180; disp.magic = DISP_MAGIC; dispStore.write(disp);
    mxInit(MX_BRIGHT); mxTestPattern(); mxHoldUntil = millis() + 5000;
    Serial.print("Dot matrix turned "); Serial.print(disp.rot180 ? "upside down (180)" : "back to normal");
    Serial.println(". Saved. Check: top row + left edge + one dot bottom-right (5 s). Wrong? type flip again");
  }
  else if (c == "flip lower" || c == "flip upper") {
    if (c == "flip lower") { int16_t t = bars.loFrom; bars.loFrom = bars.loTo; bars.loTo = t; }
    else                   { int16_t t = bars.upFrom; bars.upFrom = bars.upTo; bars.upTo = t; }
    bars.magic = LED_MAGIC; ledStore.write(bars);
    Serial.print("Flipped and saved. "); showBarMap(8000);
  }
  else if (c == "help") Serial.println("commands: sensors | status | test | hall | scan | plot | log | run <name> | mark <text> | fan 0..100 | fan auto | power | forget | led <n> | bars [a b c d] | flip | flip lower | flip upper");
}

// ================= setup / loop =================
void setup() {
  logBoot();                       // count this start and remember why it happened (before anything else)
  Serial.begin(115200);
  unsigned long t = millis(); while (!Serial && millis() - t < 2500) {}   // don't wait forever without USB
  pinMode(PIN_REED_FLOWER, INPUT_PULLUP); pinMode(PIN_REED_BIRD, INPUT_PULLUP);
  pinMode(PIN_FAN, OUTPUT); analogWrite(PIN_FAN, 0);
  pix.begin(); pix.setBrightness(LED_BRIGHTNESS); pix.clear(); pix.show();
  { LedCfg l = ledStore.read(); if (l.magic == LED_MAGIC) bars = l; }
  { DispCfg d = dispStore.read(); if (d.magic == DISP_MAGIC) disp = d; }
  showBarMap(1500);                // quick look at both bars at power-up
  pinMode(PIN_MX_DIN, OUTPUT); pinMode(PIN_MX_CLK, OUTPUT); pinMode(PIN_MX_CS, OUTPUT); digitalWrite(PIN_MX_CS, HIGH);
  for (int r = 1; r <= 8; r++) mxReg(r, 0);     // clear the dot matrix
  mxInit(MX_BRIGHT);               // also sets 'all 8 rows' + 'no decode' (if those get lost the display stays blank)
  mxTestPattern();                 // check: top row + left column + one dot bottom-right
  delay(1200);                     // the SCD41 needs ~1 s after power-up before it answers
  Wire.begin();
  i2cScan();
  okOled = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (okOled) { oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE); oled.setTextSize(2); oled.setCursor(0, 20); oled.print("whiff"); oled.display(); }
  okIna = ina.begin();
  if (okIna) ina.setMaxCurrentShunt(2.0, INA_SHUNT_OHM);   // up to 2 A through a 10 mOhm shunt
  okSgp = sgp.begin();
  okScd = scd.begin();
  Serial.print("OLED "); Serial.print(okOled ? "ok" : "MISSING"); Serial.print(" | INA226 "); Serial.print(okIna ? "ok" : "MISSING");
  Serial.print(" | SGP40 "); Serial.print(okSgp ? "ok" : "MISSING"); Serial.print(" | SCD41 "); Serial.println(okScd ? "ok" : "MISSING");
  printBoots();
  store = flashStore.read();
  if (store.magic != MAGIC) { memset(&store, 0, sizeof(store)); store.magic = MAGIC; }
  calibrateFan();
  bootMs = modeSince = millis();
#if USE_WIFI
  if (WiFi.status() == WL_NO_MODULE) Serial.println("Wi-Fi module not found");
#endif
  printStatus();
  Serial.println("Lights: yellow bar = CO2, orange bar = smell (1 LED = fresh air, more LEDs = worse; orange flashes = checking a new smell)");
  Serial.println("        pink breathing = learning a token's spray, steady pink = scent recognised, blue running dot = warming up");
  Serial.println("Type  help  for commands (test = check dot matrix + LED strip)");
}

void loop() {
  static unsigned long t1 = 0, tLed = 0, tOled = 0;
  readTokens();
  serialCommands();
  if (millis() - t1 >= 1000) {
    t1 += 1000; if (millis() - t1 > 5000) t1 = millis();          // catch up after a long Wi-Fi block
    readSensors(); trackSpike(); updateMode(); updateAir(); updateFan(); publish(false);
    if (plotOn) { Serial.print("CO2_ppm:"); Serial.print(co2); Serial.print(",Smell_index:"); Serial.print(voc);
                  Serial.print(",Humidity_pct:"); Serial.print(rh); Serial.print(",Fan_pct:"); Serial.println(fanDuty * 100); }
    static unsigned long tPow = 0;
    if (powerOn && millis() - tPow >= 2000) { tPow = millis(); printPower(); }
    static unsigned long tLog = 0;
    if (logOn && millis() - tLog >= 2000) {       // one tab-separated line for the test sheet: copy the lines from the Serial Monitor
      tLog = millis();
      Serial.print(logRun); Serial.print('\t'); Serial.print((millis() - bootMs) / 1000); Serial.print('\t'); Serial.print((int)co2); Serial.print('\t');
      Serial.print(tempC, 1); Serial.print('\t'); Serial.print(rh, 1); Serial.print('\t'); Serial.print((int)voc); Serial.print('\t');
      Serial.print(fanForce >= 0 ? fanForce : (int)(fanDuty * 100)); Serial.print('\t'); if (okIna) Serial.print(powerW, 2); Serial.print('\t'); Serial.print(MODE_NAME[mode]);   // power left empty if no INA226
      Serial.print('\t'); Serial.println(logNote); logNote = "";
    }
  }
  writeFan();
  if (millis() - tLed >= 33) { tLed = millis(); updateLights(); }
  if (millis() - tOled >= 500) { tOled = millis(); drawScreen(); if (millis() - bootMs > 3000) drawMatrix(); }
  netLoop();
}

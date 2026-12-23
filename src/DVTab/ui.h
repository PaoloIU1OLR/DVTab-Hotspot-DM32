// ============================================================================
//  ui.h  -  DVTab  -  IU1OLR
//  Schermo touch del Tab5 (1280 x 720, orizzontale o verticale), nello stile
//  di YaesuTab:
//   DASHBOARD  chi parla (nominativo gigante), TG, durata, stato di rete / radio
//              / WiFi, talkgroup rapidi, ultimi ascoltati
//   ASCOLTATI  elenco completo, scorrevole
//   TALKGROUP  gli 8 tasti rapidi: attiva, cambia numero, chiama un TG a mano
//   IMPOST.    WIFI, HOTSPOT, RADIO, SCHERMO, INFO
//  Con la tastiera le frecce spostano il riquadro giallo tra i tasti (kbd.h).
//  Touch e giroscopio sono letti da un task separato e messi in coda.
// ============================================================================
#pragma once
#ifndef DV_SIM
#include "freertos/queue.h"
#endif
#include "splash_image.h"
#include "font_big.h"

static M5Canvas cv(&M5.Display);

#define C_BG     0x0000
#define C_BAR    0x10A2
#define C_PANEL  0x0861
#define C_CARD   0x10C3
#define C_TXT    0xDEFB
#define C_DIM    0x8C71
#define C_YEL    0xFEA0
#define C_CYAN   0x06DF
#define C_OK     0x07E0
#define C_BAD    0xF800
#define C_TXRED  0xE8E4
#define C_ORANGE 0xFC60
#define C_BTN    0x2124
#define C_BTNON  0x03EF
#define C_BTNOK  0x0420
#define C_BTNHIT 0x6D7F
#define C_MENU   0x0841
#define C_LABEL  0x0000

#define F9   &fonts::FreeSans9pt7b
#define F9B  &fonts::FreeSansBold9pt7b
#define F12  &fonts::FreeSans12pt7b
#define F12B &fonts::FreeSansBold12pt7b
#define F18B &fonts::FreeSansBold18pt7b
#define F24B &fonts::FreeSansBold24pt7b

enum {
  B_MENU = 100, B_CLOSE, B_PAGE = 110, B_TAB = 120,
  B_TGQ = 140,                 // + 0..7 attiva il talkgroup rapido
  B_TGE = 150,                 // + 0..7 cambia il numero
  B_CARDN = 155, B_CARDR, B_CARDF, B_CARDW,     // schede della dashboard: aprono la pagina giusta
  B_TGMAN = 160, B_TGOFF, B_TGEDIT, B_UP, B_DN,
  B_WSCAN = 200, B_WNET = 210, B_WSAVED = 240,
  B_CALL = 300, B_ID, B_SUFM, B_SUFP, B_PASS, B_SRVM, B_SRVP, B_HOST, B_SELF,
  B_FREQ = 330, B_CCM, B_CCP, B_RFTX, B_DUTY, B_MODEM, B_HELP,
  B_LANG = 360, B_AUTOROT, B_ROT90, B_BRM, B_BRP, B_SLEEP, B_WAKEC, B_Q, B_QFM, B_QFP, B_QTM, B_QTP, B_QD, B_QR, B_QN,
  B_KEY = 800, B_KDOT = 810, B_KBS, B_KOK, B_KESC, B_KPRIV,
  B_TX = 1000, B_TXSHIFT = 1200, B_TXBS, B_TXOK, B_TXESC, B_TXSPACE, B_YES, B_NO
};
#define N_TABS 5
enum { RG_TOP = 1, RG_MAIN = 2, RG_ALL = 3 };
enum { KP_NONE = 0, KP_CALLTG, KP_EDITTG, KP_ID, KP_FREQ };
enum { TX_NONE = 0, TX_CALL, TX_PASS, TX_HOST, TX_WIFI };

static uint8_t uiDirtyMask = RG_ALL;
static bool uiDirty = true;
static int  SCR_W = 1280, SCR_H = 720;
static bool uiPortrait = false;
static const int TOP_H = 56;
static int  uiMenu = -1, uiPage = 0;
static int  kpWhat = KP_NONE, kpSlot = 0; static String kpBuf; static bool kpPriv = false;
static int  txWhat = TX_NONE; static String txBuf; static uint8_t txShift = 0;   // tastiera a schermo: 0 minuscole, 1 maiuscole e simboli, 2 altri simboli
static bool tgEdit = false;
static bool radioHelp = false;              // pagina "come trasmettere" in IMPOST. > RADIO
static int  histTop = 0, histRows = 10;
static String uiNote;
static uint32_t uiLastTouch = 0; static bool uiAsleep = false;
static Snap S;                              // stato mostrato
static String wSsid, wIp; static int wRssi = 0; static bool wOk = false;   // WiFi, letti con calma (il WiFi e' su un altro chip)
struct WifiNow { char ssid[33] = "", ip[20] = ""; int rssi = 0; bool ok = false; };
static WifiNow wNow;                        // scritto dal task WiFi (dentro engMtx)
static void wifiInfo() { WifiNow w; { EngLock l; w = wNow; } wOk = w.ok; wSsid = w.ssid; wIp = w.ip; wRssi = w.rssi; }
static volatile int wfJob = 0;              // lavoro in corso nel task WiFi: 1 collega una rete, 2 cerca tra quelle note
static void wifiTry(const String &ssid, const String &pass, bool remember);  // nel file principale

static void cfgChanged() { cfgSave(); engPushCfg(); }

// ---------------------------------------------------------------- disegno: base di YaesuTab
static void pushBand(int y0, int h) {
  if (y0 + h > SCR_H) h = SCR_H - y0;
  if (h <= 0) return;
  uint16_t *buf = (uint16_t *)cv.getBuffer();
  if (!buf) { cv.pushSprite(0, 0); return; }
  M5.Display.pushImage(0, y0, SCR_W, h, (const lgfx::swap565_t *)(buf + (size_t)y0 * SCR_W));
}
struct UBtn { int16_t x, y, w, h; int id; uint8_t rg; uint16_t col; const lgfx::IFont *font; String label; };
#define MAX_BTN 90
static UBtn ubtn[MAX_BTN]; static int nub = 0; static uint8_t curRg = RG_MAIN;
static int focusId = 0;                     // tasto col riquadro giallo (tastiera), 0 = nessuno
static void btnClear(uint8_t rg) {
  int j = 0;
  for (int i = 0; i < nub; i++) if (ubtn[i].rg != rg) { if (j != i) ubtn[j] = ubtn[i]; j++; }
  nub = j;
}
static void text(int x, int y, const String &t, uint16_t col = C_TXT, const lgfx::IFont *f = F12, textdatum_t d = top_left, int maxW = 0) {
  cv.setFont(f); cv.setTextSize(1); cv.setTextColor(col); cv.setTextDatum(d);
  String s = t;
  if (maxW > 0 && cv.textWidth(s) > maxW) { while (s.length() > 1 && cv.textWidth(s + "..") > maxW) s.remove(s.length() - 1); s += ".."; }
  cv.drawString(s, x, y);
}
static void btnPaint(int x, int y, int w, int h, uint16_t col, const String &t, const lgfx::IFont *font, bool foc) {
  if (col != C_LABEL) cv.fillRoundRect(x + 3, y + 3, w - 6, h - 6, 10, col);
  if (foc) for (int k = 0; k < 3; k++) cv.drawRoundRect(x + 2 + k, y + 2 + k, w - 4 - 2 * k, h - 4 - 2 * k, 11 - k, C_YEL);
  int nl = t.indexOf('\n');
  if (nl < 0) text(x + w / 2, y + h / 2, t, C_TXT, font, middle_center, w - 14);
  else {
    bool big = h >= 100;                                  // tasti grandi: righe piu' distanti
    text(x + w / 2, y + h / 2 - (big ? 20 : 13), t.substring(0, nl), C_TXT, font, middle_center, w - 14);
    text(x + w / 2, y + h / 2 + (big ? 28 : 14), t.substring(nl + 1), C_YEL, big ? F18B : F12, middle_center, w - 14);
  }
}
static void btn(int x, int y, int w, int h, int id, const String &t, uint16_t col = C_BTN, const lgfx::IFont *font = F12B) {
  btnPaint(x, y, w, h, col, t, font, id && id == focusId);
  if (id && nub < MAX_BTN) ubtn[nub++] = {(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, id, curRg, col, font, t};
}
static int btnHitIdx(int px, int py) {
  for (int i = nub - 1; i >= 0; i--) if (px >= ubtn[i].x && px < ubtn[i].x + ubtn[i].w && py >= ubtn[i].y && py < ubtn[i].y + ubtn[i].h) return i;
  return -1;
}
static void btnFlash(int i) { const UBtn b = ubtn[i]; btnPaint(b.x, b.y, b.w, b.h, C_BTNHIT, b.label, b.font, false); pushBand(b.y, b.h); }
static String two(int v) { return String(v < 10 ? "0" : "") + String(v); }
static String hhmm(int m) { return two(m / 60) + ":" + two(m % 60); }
static String clockStr(time_t t, bool sec) {
  if (t < 1700000000) return "--:--";
  struct tm m; localtime_r(&t, &m);
  return two(m.tm_hour) + ":" + two(m.tm_min) + (sec ? ":" + two(m.tm_sec) : String());
}
static String durStr(uint32_t ms) { uint32_t s = (ms + 500) / 1000; return s < 60 ? String(s) + " s" : String(s / 60) + ":" + two(s % 60); }
static String freqStr(uint32_t f) { char b[16]; snprintf(b, sizeof(b), "%lu.%04lu", (unsigned long)(f / 1000000), (unsigned long)(f % 1000000 / 100)); return b; }

// ---------------------------------------------------------------- avvio
static uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return cv.color565(r, g, b); }
static int splW, splH, splY;
static void splashBase() {
  int W = cv.width(), H = cv.height();
  splW = W; splH = H;
  cv.fillScreen(rgb(16, 20, 24));
  if (W > H) { cv.drawJpg(kSplashJpg, kSplashJpgLen, 0, 0); splY = H - 74; }
  else { float k = (float)W / 1280.0f; cv.drawJpg(kSplashJpg, kSplashJpgLen, 0, 380, W, (int)(720 * k), 0, 0, k, 0.0f); splY = 380 + (int)(720 * k) + 60; }
  text(W / 2, splY, TR("Hotspot DMR con dashboard  -  IU1OLR", "DMR hotspot with dashboard  -  IU1OLR"), rgb(139, 147, 163), F12, middle_center);
  text(W > H ? W - 20 : W / 2, W > H ? H - 22 : splY + 44, FW_NAME " " FW_VERSION, rgb(255, 209, 102), F12B, W > H ? middle_right : middle_center);
}
static void splashStatus(const String &msg, int pct) {
  int W = splW, H = splH; bool land = W > H;
  int bw = land ? 420 : W - 80, bx = land ? 20 : 40, by = land ? H - 28 : splY + 100;
  cv.fillRect(bx - 4, by - 34, bw + 8, 48, rgb(16, 20, 24));
  cv.fillRoundRect(bx, by, bw, 8, 4, rgb(30, 40, 48));
  cv.fillRoundRect(bx, by, bw * constrain(pct, 0, 100) / 100, 8, 4, rgb(60, 235, 205));
  text(bx, by - 8, msg, rgb(111, 200, 255), F9, bottom_left);
  cv.pushSprite(0, 0);
}
static void splashShow() { splashBase(); splashStatus(TR("Avvio...", "Starting..."), 5); }

// ---------------------------------------------------------------- chi e': radioid, poi Talker Alias, poi il numero
static void whoIs(const CallInfo &c, String &call, String &name) {
  User u; call = ""; name = "";
  if (cfg.id && c.src == cfg.id) call = cfg.call;
  if (userGet(c.src, u)) { call = u.call; name = u.name; if (u.city[0]) name += String(name.length() ? ", " : "") + u.city; }
  if (!call.length() && c.alias[0]) {
    String a = c.alias; a.trim(); int sp = a.indexOf(' ');
    call = sp > 0 ? a.substring(0, sp) : a;
    if (sp > 0) { name = a.substring(sp + 1); name.trim(); }
    if (call.length() > 9) { name = a; call = ""; }
  }
  if (!call.length()) call = String(c.src);
  call.toUpperCase();
}
static String tgLabel(uint32_t dst, bool priv) {
  String n = tgName(dst);
  return String(priv ? TR("Privata ", "Private ") : "TG ") + String(dst) + (n.length() ? "  " + n : String());
}

// ---------------------------------------------------------------- barra alta
static const char *pageName(int i) { return i == 0 ? "DASHBOARD" : i == 1 ? TR("ASCOLTATI", "LAST HEARD") : "TALKGROUP"; }
static uint16_t netCol() { return S.net == NT_RUN ? C_OK : (S.net == NT_SLEEP) ? C_DIM : (S.net == NT_NOWIFI || S.net == NT_WAIT || S.net == NT_NOCFG) ? C_BAD : C_YEL; }
static uint16_t mdCol()  { return S.modem != MD_READY ? (S.modem == MD_NOUSB ? C_BAD : C_YEL) : S.cool ? C_ORANGE : C_OK; }
static void uiTop() {
  cv.fillRect(0, 0, SCR_W, TOP_H, C_BAR);
  text(12, TOP_H / 2, "DV", C_YEL, F18B, middle_left);
  int x = 12 + cv.textWidth("DV");
  text(x, TOP_H / 2, "Tab", C_CYAN, F18B, middle_left);
  x += cv.textWidth("Tab") + 16;
  if (S.call == CS_NET || S.call == CS_RF) {
    cv.fillRoundRect(x, 12, uiPortrait ? 42 : 60, TOP_H - 24, 8, S.call == CS_RF ? C_TXRED : C_CYAN);
    text(x + (uiPortrait ? 21 : 30), TOP_H / 2, S.call == CS_RF ? "RF" : TR("NET", "NET"), S.call == CS_RF ? TFT_WHITE : TFT_BLACK, F9B, middle_center);
    x += uiPortrait ? 46 : 70;
  } else { cv.fillCircle(x + 8, TOP_H / 2, 8, netCol()); cv.fillCircle(x + 30, TOP_H / 2, 8, mdCol()); x += 46; }
  int setW = uiPortrait ? 108 : 150, tabW = uiPortrait ? (SCR_W - setW - x - 4) / 3 : 190, tabX = SCR_W - setW - 3 * tabW - 4;
  if (!uiPortrait) text(x + 6, TOP_H / 2, clockStr(time(nullptr), true), C_TXT, F18B, middle_left);
  curRg = RG_TOP;
  const lgfx::IFont *tf = uiPortrait ? F9B : F12B;
  for (int i = 0; i < 3; i++) btn(tabX + i * tabW, 2, tabW, TOP_H - 4, B_PAGE + i, pageName(i), (uiMenu < 0 && uiPage == i) ? C_BTNON : C_BTN, tf);
  btn(SCR_W - setW - 2, 2, setW, TOP_H - 4, uiMenu >= 0 ? B_CLOSE : B_MENU, uiMenu >= 0 ? TR("CHIUDI", "CLOSE") : TR("IMPOST.", "SETUP"), uiMenu >= 0 ? 0x8000 : 0x4208, tf);
  curRg = RG_MAIN;
}

// ---------------------------------------------------------------- testi di stato
static String netText(String &sub) {
  sub = cfg.host.length() ? cfg.host : String(SERVERS[cfg.server].name);
  switch (S.net) {
    case NT_RUN:    if (S.rtt) sub += "  " + String((long)S.rtt) + " ms"; return TR("Collegato", "Connected");
    case NT_NOWIFI: sub = TR("IMPOST. > WIFI", "SETUP > WIFI"); return TR("Manca il WiFi", "No WiFi");
    case NT_NOCFG:  sub = TR("IMPOST. > HOTSPOT", "SETUP > HOTSPOT"); return TR("Dati mancanti", "Setup needed");
    case NT_SLEEP:  sub = TR("fino alle ", "until ") + hhmm(cfg.qTo); return TR("A riposo", "Resting");
    case NT_WAIT: {
      String r = TR("riprovo tra ", "retry in ") + String(S.retryIn) + " s";
      switch (S.netErr) {
        case NE_PASS:   sub = r; return TR("Password errata", "Wrong password");
        case NE_ID:     sub = r; return TR("ID rifiutato", "ID rejected");
        case NE_CONFIG: sub = r; return TR("Dati rifiutati", "Setup rejected");
        case NE_DNS:    sub = r; return TR("Server non trovato", "Server not found");
        case NE_TIMEOUT:sub = r; return TR("Non risponde", "No reply");
        default:        sub = r; return TR("Chiuso dal server", "Closed by server");
      }
    }
    default: return TR("Collegamento...", "Connecting...");
  }
}
static String radioText(String &sub) {
  if (S.modem == MD_NOUSB)   { sub = TR("collega il DM32 alla USB-A", "plug the DM32 into USB-A"); return TR("Radio assente", "No radio"); }
  if (S.modem == MD_NOREPLY) { sub = "DM32: Cable = Hotspot"; return TR("Non risponde", "No reply"); }
  if (S.modem == MD_SETUP)   { sub = S.modemNak == 4 ? TR("frequenza rifiutata", "frequency rejected") : ""; return TR("Preparazione...", "Setting up..."); }
  sub = TR("in aria ", "on air ") + String(S.air) + TR("% (10 min)", "% (10 min)");
  if (S.quiet && cfg.qRadio) { sub = TR("fino alle ", "until ") + hhmm(cfg.qTo); return TR("A riposo", "Resting"); }
  if (!S.rfTx) { sub = TR("TX spenta: tocca qui", "TX off: tap here"); return TR("Solo monitor", "Monitor only"); }
  if (S.cool)  return TR("In pausa: scalda", "Cooling pause");
  return TR("Pronta", "Ready");
}

// ---------------------------------------------------------------- DASHBOARD
static void card(int x, int y, int w, int h, const char *title, const String &val, const String &sub, uint16_t dot, int id) {
  cv.fillRoundRect(x + 3, y + 3, w - 6, h - 6, 12, C_CARD);
  cv.fillRoundRect(x + 3, y + 12, 6, h - 24, 3, dot);
  text(x + 22, y + 11, title, C_DIM, F9B);
  if (h >= 78) { text(x + 22, y + h / 2 + 2, val, C_TXT, F12B, middle_left, w - 36); text(x + 22, y + h - 11, sub, C_DIM, F9, bottom_left, w - 36); }
  else { text(x + w - 16, y + 10, sub, C_DIM, F9, top_right, w - 120); text(x + 22, y + h - 9, val, C_TXT, F12B, bottom_left, w - 36); }
  btn(x, y, w, h, id, "", C_LABEL);
}
static void drawAir(int x, int y, int w, int h) {
  bool live = S.call != CS_IDLE; CallInfo c; bool have = live;
  if (live) c = S.cur; else have = engHist(0, c);
  uint16_t col = S.call == CS_NET ? C_CYAN : S.call == CS_RF ? C_TXRED : S.call == CS_LINK ? C_YEL : S.call == CS_BLOCKED ? C_ORANGE : 0x2945;
  cv.fillRoundRect(x + 3, y + 3, w - 6, h - 6, 16, C_PANEL);
  for (int k = 0; k < (live ? 4 : 2); k++) cv.drawRoundRect(x + 3 + k, y + 3 + k, w - 6 - 2 * k, h - 6 - 2 * k, 16 - k, col);
  const char *st = S.call == CS_NET ? TR("DALLA RETE", "FROM NETWORK") : S.call == CS_RF ? TR("DALLA RADIO", "FROM RADIO") :
                   S.call == CS_LINK ? TR("ATTIVO IL TALKGROUP", "LINKING TALKGROUP") : S.call == CS_BLOCKED ? TR("ID NON AUTORIZZATO", "ID NOT ALLOWED") : TR("IN ASCOLTO", "LISTENING");
  cv.setFont(F12B); int cw = cv.textWidth(st) + 32;
  cv.fillRoundRect(x + 22, y + 20, cw, 36, 18, col);
  text(x + 22 + cw / 2, y + 38, st, (S.call == CS_NET || S.call == CS_LINK || S.call == CS_BLOCKED) ? TFT_BLACK : TFT_WHITE, F12B, middle_center);
  // a destra: TG attivo, oppure durata della chiamata
  if (S.call == CS_NET || S.call == CS_RF) text(x + w - 24, y + 38, durStr(c.ms), C_TXT, F18B, middle_right);
  else if (S.linkTg) text(x + w - 24, y + 38, tgLabel(S.linkTg, false), C_CYAN, F12B, middle_right, w - cw - 80);
  int by = y + h - 64;                                          // riga bassa
  if (!have) {
    text(x + w / 2, y + h / 2 + 6, TR("Nessuna chiamata ancora", "No calls yet"), C_DIM, F18B, middle_center);
    text(x + w / 2, by + 22, S.net == NT_RUN ? TR("Attiva un talkgroup qui sotto", "Activate a talkgroup below") : TR("Prima serve il collegamento alla rete", "The network link comes first"), C_DIM, F12, middle_center, w - 40);
    return;
  }
  if (S.call == CS_LINK) {
    cv.setFont(&FBig); cv.setTextSize(1);
    String t = (c.priv ? "" : "TG ") + String(c.dst);
    float sz = min(1.0f, (float)(w - 60) / max(1, (int)cv.textWidth(t)));
    cv.setTextSize(sz); cv.setTextColor(C_YEL); cv.setTextDatum(middle_center); cv.drawString(t, x + w / 2, y + h / 2 + 10); cv.setTextSize(1);
    text(x + w / 2, by + 26, tgName(c.dst), C_TXT, F18B, middle_center);
    return;
  }
  String call, name; whoIs(c, call, name);
  cv.setFont(&FBig); cv.setTextSize(1);
  float sz = min(1.0f, (float)(w - 60) / max(1, (int)cv.textWidth(call)));
  sz = min(sz, (float)(h - 190) / 112.0f);
  cv.setTextSize(sz); cv.setTextColor(live ? C_YEL : 0x7BCF); cv.setTextDatum(middle_center);
  int cy = y + 62 + (by - y - 62 - 34) / 2;
  cv.drawString(call, x + w / 2, cy); cv.setTextSize(1);
  String sub = name; String cn = countryOf(c.src);
  if (cn.length()) sub += String(sub.length() ? "  -  " : "") + cn;
  text(x + w / 2, by - 16, sub, live ? C_TXT : C_DIM, F18B, middle_center, w - 50);
  cv.drawFastHLine(x + 24, by + 6, w - 48, 0x2945);
  if (S.call == CS_BLOCKED) { text(x + 24, by + 34, TR("Dalla radio passa solo il tuo ID (IMPOST. > HOTSPOT)", "Only your own ID may use the radio (SETUP > HOTSPOT)"), C_ORANGE, F12, middle_left, w - 48); return; }
  text(x + 24, by + 34, tgLabel(c.dst, c.priv), live ? C_CYAN : C_DIM, F18B, middle_left, w * 6 / 10);
  String r;
  if (live) { r = "ID " + String(c.src); if (c.loss) r += TR("   persi ", "   loss ") + String(c.loss) + "%"; }
  else r = TR("ultimo: ", "last: ") + clockStr(c.when, false) + "   " + durStr(c.ms);
  text(x + w - 24, by + 34, r, live ? C_TXT : C_DIM, F12, middle_right, w * 4 / 10 - 20);
}
static void histRow(int x, int y, int w, int h, const CallInfo &c, bool odd, bool head) {
  if (odd) cv.fillRect(x, y, w, h, 0x0841);
  int m = y + h / 2, x1 = x + 14, x2 = x1 + (uiPortrait ? 74 : 86), x3 = x2 + (uiPortrait ? 120 : 140), xe = x + w - 14;
  int xt = uiPortrait ? x + w - 236 : x + w - 470, xd = uiPortrait ? xe - 48 : xe - 110;
  if (head) {
    text(x1, m, TR("ORA", "TIME"), C_DIM, F9B, middle_left); text(x2, m, TR("CHI", "WHO"), C_DIM, F9B, middle_left);
    text(x3, m, TR("NOME", "NAME"), C_DIM, F9B, middle_left); text(xt, m, uiPortrait ? "TG" : "TALKGROUP", C_DIM, F9B, middle_left);
    text(xd, m, TR("DURATA", "TIME"), C_DIM, F9B, middle_right); if (!uiPortrait) text(xe, m, TR("PERSI", "LOSS"), C_DIM, F9B, middle_right);
    else text(xe, m, "%", C_DIM, F9B, middle_right);
    return;
  }
  String call, name; whoIs(c, call, name);
  String cn = countryOf(c.src); if (cn.length() && !uiPortrait) name += String(name.length() ? "  -  " : "") + cn;
  text(x1, m, clockStr(c.when, false), C_DIM, F12, middle_left);
  text(x2, m, call, c.rf ? C_ORANGE : C_YEL, F12B, middle_left, x3 - x2 - 8);
  text(x3, m, name, C_TXT, F12, middle_left, xt - x3 - 12);
  text(xt, m, uiPortrait ? String(c.dst) : tgLabel(c.dst, c.priv), C_CYAN, F12, middle_left, uiPortrait ? 100 : 250);
  text(xd, m, durStr(c.ms), C_TXT, F12, middle_right);
  text(xe, m, c.rf ? String("RF") : String(c.loss) + (uiPortrait ? "" : "%"), c.rf ? C_ORANGE : c.loss > 5 ? C_BAD : C_DIM, F12, middle_right);
}
static void drawHist(int x, int y, int w, int h, int top, int rh) {
  CallInfo c; histRow(x, y, w, 26, c, false, true); y += 28; h -= 28;
  int n = h / rh; histRows = max(1, n);
  if (!S.nHist) { text(x + w / 2, y + h / 2, TR("Qui compariranno gli ultimi ascoltati", "Recent calls will show up here"), C_DIM, F12, middle_center); return; }
  for (int i = 0; i < n && engHist(top + i, c); i++) histRow(x, y + i * rh, w, rh, c, i & 1, false);
}
static void tgButton(int x, int y, int w, int h, int i, int id, const lgfx::IFont *f) {
  uint32_t t = cfg.tg[i]; bool priv = t & TG_PRIV; uint32_t n = t & ~TG_PRIV;
  const char *nm = tgName(n);
  String l = !n ? String("-") : String(nm[0] ? nm : priv ? TR("Privata", "Private") : "TG") + "\n" + (n == 4000 ? String("4000") : String(priv ? "P " : "TG ") + String(n));
  btn(x, y, w, h, n || id >= B_TGE ? id : 0, l, tgEdit && id >= B_TGE ? 0x8200 : (n && n == S.linkTg && !priv) ? C_BTNON : C_BTN, f);
}
static void drawDash() {
  String sN, sR, vN = netText(sN), vR = radioText(sR);
  String vF = freqStr(cfg.freq) + " MHz", sF = "DMR  CC " + String(cfg.cc) + "  Slot 2";
  String vW = wOk ? wSsid : String(TR("Non collegato", "Not connected")), sW = wOk ? wIp + "  " + String(wRssi) + " dBm" : String(TR("IMPOST. > WIFI", "SETUP > WIFI"));
  uint16_t cW = !wOk ? C_BAD : wRssi < -78 ? C_YEL : C_OK;
  const char *tN = TR("RETE", "NETWORK"), *tF = TR("FREQUENZA", "FREQUENCY");
  if (!uiPortrait) {
    int y = TOP_H + 4, AW = 868, AH = 348;
    drawAir(0, y, AW, AH);
    int ch = AH / 4, cx = AW, cw = SCR_W - AW;
    card(cx, y, cw, ch, tN, vN, sN, netCol(), B_CARDN); card(cx, y + ch, cw, ch, "RADIO", vR, sR, mdCol(), B_CARDR);
    card(cx, y + 2 * ch, cw, ch, tF, vF, sF, C_CYAN, B_CARDF); card(cx, y + 3 * ch, cw, ch, "WIFI", vW, sW, cW, B_CARDW);
    y += AH + 4;
    int w = SCR_W / (N_TG + 1);
    for (int i = 0; i < N_TG; i++) tgButton(i * w, y, w, 70, i, B_TGQ + i, F12B);
    btn(N_TG * w, y, SCR_W - N_TG * w, 70, B_TGMAN, TR("ALTRO\ndigita TG", "OTHER\ntype a TG"), C_MENU);
    y += 76;
    drawHist(0, y, SCR_W, SCR_H - y, 0, 33);
  } else {
    int W = SCR_W, y = TOP_H + 4;
    drawAir(0, y, W, 350); y += 354;
    int w = W / 2;
    card(0, y, w, 84, tN, vN, sN, netCol(), B_CARDN); card(w, y, w, 84, "RADIO", vR, sR, mdCol(), B_CARDR); y += 84;
    card(0, y, w, 84, tF, vF, sF, C_CYAN, B_CARDF); card(w, y, w, 84, "WIFI", vW, sW, cW, B_CARDW); y += 88;
    int w4 = W / 4;
    for (int i = 0; i < N_TG; i++) tgButton((i % 4) * w4, y + (i / 4) * 70, w4, 70, i, B_TGQ + i, F12B);
    y += 140;
    btn(0, y, W, 58, B_TGMAN, TR("ALTRO TALKGROUP", "OTHER TALKGROUP"), C_MENU); y += 64;
    drawHist(0, y, W, SCR_H - y, 0, 36);
  }
}
static void drawHeard() {
  int y = TOP_H + 8, bh = 64;
  drawHist(0, y, SCR_W, SCR_H - y - bh - 4, histTop, 40);
  y = SCR_H - bh; int w = SCR_W / 3;
  btn(0, y, w, bh, B_UP, TR("PIU' RECENTI", "NEWER"), histTop ? C_BTN : C_MENU);
  text(w + w / 2, y + bh / 2, S.nHist ? String(histTop + 1) + " - " + String(min(S.nHist, histTop + histRows)) + TR(" di ", " of ") + String(S.nHist) : String("0"), C_DIM, F12, middle_center);
  btn(2 * w, y, SCR_W - 2 * w, bh, B_DN, TR("PIU' VECCHI", "OLDER"), histTop + histRows < S.nHist ? C_BTN : C_MENU);
}
static void drawTgPage() {
  int y = TOP_H + 14;
  text(16, y, S.linkTg ? TR("Talkgroup attivo: ", "Active talkgroup: ") + tgLabel(S.linkTg, false) : String(TR("Nessun talkgroup attivato da qui", "No talkgroup activated from here")), S.linkTg ? C_CYAN : C_DIM, F18B, top_left, SCR_W - 32);
  y += 44;
  text(16, y, tgEdit ? TR("Tocca il tasto da cambiare", "Tap the button to change") : TR("Un tocco manda una breve chiamata muta che attiva il TG", "A tap sends a short silent call that activates the TG"), tgEdit ? C_ORANGE : C_DIM, F12, top_left, SCR_W - 32);
  y += 36;
  int cols = uiPortrait ? 2 : 4, rows = N_TG / cols, bh = 76, gh = (SCR_H - y - bh - 8) / rows; if (gh > 200) gh = 200;
  int w = SCR_W / cols;
  for (int i = 0; i < N_TG; i++) tgButton((i % cols) * w, y + (i / cols) * gh, w, gh, i, (tgEdit ? B_TGE : B_TGQ) + i, F24B);
  y += rows * gh + 4;
  int w3 = SCR_W / 3;
  btn(0, y, w3, bh, B_TGMAN, TR("DIGITA UN TG", "TYPE A TG"), C_BTNOK);
  btn(w3, y, w3, bh, B_TGOFF, TR("SCOLLEGA\nTG 4000", "UNLINK\nTG 4000"));
  btn(2 * w3, y, SCR_W - 2 * w3, bh, B_TGEDIT, tgEdit ? TR("FATTO", "DONE") : TR("CAMBIA I TASTI", "EDIT BUTTONS"), tgEdit ? C_BTNON : C_BTN);
}

// ---------------------------------------------------------------- tastierino numerico
static void drawKeypad() {
  int w0 = uiPortrait ? SCR_W - 40 : 640, h0 = uiPortrait ? 660 : SCR_H - TOP_H - 40, x0 = (SCR_W - w0) / 2, y0 = TOP_H + 20;
  cv.fillRoundRect(x0, y0, w0, h0, 16, C_MENU); cv.drawRoundRect(x0, y0, w0, h0, 16, C_CYAN);
  const char *t = kpWhat == KP_CALLTG ? TR("Talkgroup da attivare", "Talkgroup to activate") : kpWhat == KP_EDITTG ? TR("Numero del tasto (vuoto = nessuno)", "Button number (empty = none)") :
                  kpWhat == KP_ID ? TR("Il tuo DMR ID (7 cifre)", "Your DMR ID (7 digits)") : TR("Frequenza in MHz, es. 433.000", "Frequency in MHz, e.g. 433.000");
  text(x0 + 20, y0 + 14, t, C_DIM, F12);
  cv.fillRoundRect(x0 + 16, y0 + 46, w0 - 32, 70, 10, C_BG);
  text(x0 + 34, y0 + 81, (kpPriv ? "P " : "") + kpBuf + "_", C_YEL, F24B, middle_left);
  uint32_t n = strtoul(kpBuf.c_str(), nullptr, 10);
  if ((kpWhat == KP_CALLTG || kpWhat == KP_EDITTG) && n) text(x0 + w0 - 34, y0 + 81, tgName(n), C_CYAN, F12B, middle_right);
  static const char *rows[3][4] = {{"7", "8", "9", "<"}, {"4", "5", "6", "."}, {"1", "2", "3", "0"}};
  int y = y0 + 128, w = (w0 - 32) / 4, h = (y0 + h0 - 16 - y) / 4;
  bool tg = kpWhat == KP_CALLTG || kpWhat == KP_EDITTG;
  for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) {
    const char *k = rows[r][c]; bool dot = k[0] == '.';
    int id = isdigit((unsigned char)k[0]) ? B_KEY + (k[0] - '0') : dot ? (tg ? B_KPRIV : kpWhat == KP_FREQ ? B_KDOT : 0) : B_KBS;
    btn(x0 + 16 + c * w, y + r * h, w, h, id, dot && tg ? String(TR("Privata", "Private")) : dot && kpWhat != KP_FREQ ? String("") : String(k), dot && tg && kpPriv ? C_BTNON : C_BTN, dot && tg ? F12B : F18B);
  }
  btn(x0 + 16, y + 3 * h, w * 2, h, B_KESC, TR("ANNULLA", "CANCEL"), C_BTN, F18B);
  btn(x0 + 16 + 2 * w, y + 3 * h, w * 2, h, B_KOK, "OK", C_BTNOK, F18B);
}

// ---------------------------------------------------------------- impostazioni
static int MX, MY, MW, MH;
static void mText(int &y, const String &t, uint16_t col = C_TXT, const lgfx::IFont *f = F12) {      // va a capo da solo
  cv.setFont(f); cv.setTextSize(1);
  int lh = cv.fontHeight(), p = 0, n = t.length();
  while (p < n) {
    int e = n;
    while (cv.textWidth(t.substring(p, e)) > MW - 40) { int k = e - 1; while (k > p && t[k] != ' ') k--; if (k <= p) { e--; if (e <= p + 1) break; } else e = k; }
    text(MX + 20, y, t.substring(p, e), col, f); y += lh + 4;
    p = e; while (p < n && t[p] == ' ') p++;
  }
  y += 4;
}
static int mRow(int y, int n, const int *ids, const String *labels, const uint16_t *cols, int h = 66) {
  int tot = 0, a = 0;                                     // le scritte tra "-" e "+" prendono piu' spazio
  auto wt = [&](int i) { return ids[i] == 0 ? 22 : labels[i].length() == 1 ? 8 : 20; };
  for (int i = 0; i < n; i++) tot += wt(i);
  for (int i = 0; i < n; i++) { int x0 = MX + 12 + (MW - 24) * a / tot; a += wt(i); int x1 = MX + 12 + (MW - 24) * a / tot; btn(x0, y, x1 - x0, h, ids[i], labels[i], cols ? cols[i] : C_BTN, labels[i].length() == 1 ? F18B : F12B); }
  return y + h + 4;
}
static const char *tabName(int i) { switch (i) { case 0: return "WIFI"; case 1: return "HOTSPOT"; case 2: return "RADIO"; case 3: return TR("SCHERMO", "SCREEN"); default: return "INFO"; } }

struct Net { String ssid; int rssi; bool open; };
static Net nets[10]; static int nNets = 0; static bool scanning = false; static String wTarget;
static int scanTry = 0;
static void scanGo() {
  if (WiFi.status() != WL_CONNECTED) WiFi.disconnect();   // mentre insiste su una rete il WiFi rifiuta la ricerca
  WiFi.scanDelete(); WiFi.scanNetworks(true); scanning = true;
}
static void scanStart() {
  if (wfJob) { uiNote = TR("WiFi occupato: riprova tra qualche secondo", "WiFi busy: try again in a few seconds"); return; }
  nNets = 0; scanTry = 0; scanGo();
}
static void scanPoll() {
  if (!scanning) return;
  int n = WiFi.scanComplete();
  if (n == -1) return;                                  // in corso
  if (n < 0 && scanTry < 3) {                           // rifiutata: si riprova dopo un secondo
    static uint32_t t = 0;
    if (!t) { t = millis(); return; }
    if (millis() - t < 1000) return;
    t = 0; scanTry++; scanGo(); return;
  }
  scanning = false;
  if (n <= 0) uiNote = n ? TR("Ricerca non riuscita: riprova", "Search failed: try again") : TR("Nessuna rete trovata", "No networks found");
  for (int i = 0; i < n && nNets < 10; i++) {
    String s = WiFi.SSID(i); if (!s.length()) continue;
    bool dup = false; for (int k = 0; k < nNets; k++) if (nets[k].ssid == s) dup = true;
    if (!dup) { nets[nNets].ssid = s; nets[nNets].rssi = WiFi.RSSI(i); nets[nNets].open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN; nNets++; }
  }
  WiFi.scanDelete(); uiDirtyMask |= RG_MAIN;
}
static void menuWifi() {
  int y = MY + 10;
  mText(y, wOk ? TR("Collegato a ", "Connected to ") + wSsid + "   " + wIp + "   " + String(wRssi) + " dBm" : String(TR("Non collegato: cerca le reti e toccane una", "Not connected: search and tap a network")), wOk ? C_OK : C_YEL, F12B);
  btn(MX + 12, y, MW - 24, 62, B_WSCAN, scanning ? TR("Ricerca in corso...", "Searching...") : TR("CERCA LE RETI", "SEARCH NETWORKS"), scanning ? C_MENU : C_BTNOK); y += 70;
  int cols = uiPortrait ? 1 : 2, w = (MW - 24) / cols;
  for (int i = 0; i < nNets; i++) {
    String p; bool known = wifiPassFor(nets[i].ssid, p);
    btn(MX + 12 + (i % cols) * w, y + (i / cols) * 70, w, 68, B_WNET + i, nets[i].ssid + "\n" + String(nets[i].rssi) + " dBm" + (nets[i].open ? TR("  aperta", "  open") : "") + (known ? TR("  gia' salvata", "  saved") : ""),
        known ? C_BTNON : C_BTN);
  }
  if (nNets) y += ((nNets + cols - 1) / cols) * 70;
  y += 8;
  bool any = false; for (int i = 0; i < N_WIFI; i++) any |= cfg.wifi[i].ssid.length() > 0;
  if (any && y + 100 < MY + MH) {
    mText(y, TR("Reti salvate (tocca per dimenticare):", "Saved networks (tap to forget):"), C_DIM, F12);
    int w4 = (MW - 24) / N_WIFI;
    for (int i = 0; i < N_WIFI; i++) if (cfg.wifi[i].ssid.length()) btn(MX + 12 + i * w4, y, w4, 58, B_WSAVED + i, cfg.wifi[i].ssid, C_BTN, F9B);
  }
}
static void menuHotspot() {
  int y = MY + 8;
  mText(y, TR("I tuoi dati", "Your details"), C_DIM, F12);
  { int ids[] = {B_CALL, B_ID}; String l[] = {TR("Nominativo\n", "Callsign\n") + (cfg.call.length() ? cfg.call : String("-")), String("DMR ID\n") + (cfg.id ? String(cfg.id) : String("-"))};
    y = mRow(y, 2, ids, l, nullptr, 72); }
  { int ids[] = {B_SUFM, 0, B_SUFP};
    String l[] = {"-", TR("Suffisso hotspot\n", "Hotspot suffix\n") + (cfg.suffix ? two(cfg.suffix) + "   (" + String(hotspotId()) + ")" : String(TR("nessuno", "none"))), "+"}; uint16_t c[] = {C_BTN, C_MENU, C_BTN};
    y = mRow(y, 3, ids, l, c, 72); }
  y += 4; mText(y, "BrandMeister", C_DIM, F12);
  { int ids[] = {B_PASS}; String l[] = {TR("Password hotspot (SelfCare > Hotspot Security)\n", "Hotspot password (SelfCare > Hotspot Security)\n") + (cfg.pass.length() ? String("********") : String(TR("da inserire", "missing")))};
    uint16_t c[] = {(uint16_t)(cfg.pass.length() ? C_BTN : 0x8000)}; y = mRow(y, 1, ids, l, c, 72); }
  { int ids[] = {B_SRVM, 0, B_SRVP}; String l[] = {"<", String(cfg.host.length() ? cfg.host.c_str() : SERVERS[cfg.server].name), ">"}; uint16_t c[] = {C_BTN, C_MENU, C_BTN}; y = mRow(y, 3, ids, l, c); }
  { int ids[] = {B_HOST, B_SELF}; String l[] = {TR("Server a mano...", "Custom server..."), cfg.selfOnly ? TR("Dalla radio: solo il mio ID", "From radio: my ID only") : TR("Dalla radio: tutti gli ID", "From radio: any ID")};
    uint16_t c[] = {C_BTN, (uint16_t)(cfg.selfOnly ? C_BTNON : 0x8200)}; y = mRow(y, 2, ids, l, c); }
  String sub, v = netText(sub); y += 4;
  mText(y, TR("Stato: ", "Status: ") + v + "   " + sub, netCol(), F12B);
  mText(y, TR("Suffisso: usa un numero diverso per ogni hotspot acceso con lo stesso ID.", "Suffix: use a different number for each hotspot running on the same ID."), C_DIM, F12);
}
// istruzioni passo passo: pallino verde = DVTab vede che il passo e' fatto, grigio = da controllare a mano sulla radio
static void helpStep(int &y, int n, int state, const String &t) {
  int y0 = y, x = MX, w = MW; uint16_t c = state > 0 ? C_BTNOK : state < 0 ? 0x8000 : 0x4208;
  MX += 44; MW -= 44; mText(y, t, C_TXT, F12); MX = x; MW = w;
  cv.fillCircle(MX + 34, y0 + 12, 15, c); text(MX + 34, y0 + 12, String(n), TFT_WHITE, F12B, middle_center);
  y += 5;
}
static void menuRadioHelp() {
  int y = MY + 10;
  mText(y, TR("Come trasmettere", "How to transmit"), C_YEL, F18B);
  mText(y, TR("Sul DM32, con il cavo STACCATO", "On the DM32, with the cable UNPLUGGED"), C_CYAN, F12B);
  helpStep(y, 1, 0, TR("Collega l'antenna e accendi la radio.", "Connect the antenna and switch the radio on."));
  helpStep(y, 2, 0, TR("Potenza al minimo: Settings > Channel > TX power = Low. Vale quella impostata sulla radio.", "Lowest power: Settings > Channel > TX power = Low. The radio's own setting is used."));
  helpStep(y, 3, 0, TR("Settings > Lock & power: Auto off e Sleep timer spenti, o la radio si spegne da sola.", "Settings > Lock & power: Auto off and Sleep timer off, or the radio switches itself off."));
  helpStep(y, 4, S.modem >= MD_SETUP, TR("Settings > Scan & more > Cable = Hotspot, poi collega il cavo alla USB-A del Tab5.", "Settings > Scan & more > Cable = Hotspot, then plug the cable into the Tab5's USB-A."));
  y += 4; mText(y, TR("Sul Tab5", "On the Tab5"), C_CYAN, F12B);
  helpStep(y, 5, S.modem == MD_READY && S.net == NT_RUN ? 1 : -1, TR("RETE e RADIO devono essere collegate.", "NETWORK and RADIO must both be connected."));
  helpStep(y, 6, cfg.rfTx, TR("Accendi la Trasmissione col tasto qui sotto, poi scegli un talkgroup: il DM32 trasmette quando parla qualcuno.", "Turn Transmit on with the button below, then pick a talkgroup: the DM32 transmits when someone talks."));
  y += 4; mText(y, TR("Per parlare: la seconda radio DMR", "To talk: the second DMR radio"), C_CYAN, F12B);
  helpStep(y, 7, 0, freqStr(cfg.freq) + " MHz, colour code " + String(cfg.cc) + TR(", slot 2, contatto = il talkgroup. Premi il PTT di questa, non del DM32.", ", slot 2, contact = the talkgroup. Press this radio's PTT, not the DM32's."));
  int ids[] = {B_HELP, B_RFTX}; String l[] = {TR("INDIETRO", "BACK"), cfg.rfTx ? TR("Trasmissione: ACCESA", "Transmit: ON") : TR("ACCENDI\nla trasmissione", "TURN ON\nthe transmitter")};
  uint16_t c[] = {C_BTN, (uint16_t)(cfg.rfTx ? 0x8000 : C_BTNOK)}; mRow(MY + MH - 74, 2, ids, l, c, 66);
}
static void menuRadio() {
  if (radioHelp) { menuRadioHelp(); return; }
  int y = MY + 8;
  mText(y, TR("Frequenza (la stessa in ricezione e trasmissione)", "Frequency (same for receive and transmit)"), C_DIM, F12);
  { int ids[] = {B_FREQ, B_CCM, 0, B_CCP}; String l[] = {freqStr(cfg.freq) + " MHz", "-", "Colour code " + String(cfg.cc), "+"}; uint16_t c[] = {C_BTN, C_BTN, C_MENU, C_BTN}; y = mRow(y, 4, ids, l, c, 72); }
  y += 4; mText(y, TR("Il DM32 ritrasmette le chiamate della rete", "The DM32 re-transmits network calls"), C_DIM, F12);
  { int ids[] = {B_RFTX, B_DUTY}; String l[] = {cfg.rfTx ? TR("Trasmissione: ACCESA", "Transmit: ON") : TR("Trasmissione: SPENTA\nsolo monitor", "Transmit: OFF\nmonitor only"),
      cfg.duty >= 100 ? String(TR("Limite: nessuno", "Limit: none")) : TR("Limite: ", "Limit: ") + String(cfg.duty) + TR("% in 10 minuti\npoi pausa", "% in 10 minutes\nthen pause")};
    uint16_t c[] = {(uint16_t)(cfg.rfTx ? 0x8000 : C_BTN), C_BTN}; y = mRow(y, 2, ids, l, c, 76); }
  y += 4; String sub, v = radioText(sub);
  mText(y, TR("Stato: ", "Status: ") + v + "   " + sub, mdCol(), F12B);
  if (S.modemDesc[0] && S.modem >= MD_SETUP) mText(y, S.modemDesc, C_DIM, F12);
  y += 4;
  { int ids[] = {B_HELP, B_MODEM}; String l[] = {TR("COME TRASMETTERE", "HOW TO TRANSMIT"), TR("RICOLLEGA LA RADIO", "RESTART THE RADIO LINK")}; uint16_t c[] = {C_BTNOK, C_BTN}; y = mRow(y, 2, ids, l, c); }
  y += 4;
  mText(y, TR("Sul DM32 (WaveX): Settings > Scan & more > Cable = Hotspot.", "On the DM32 (WaveX): Settings > Scan & more > Cable = Hotspot."), C_TXT, F12);
  mText(y, TR("Accendi la radio prima di collegare il cavo. Potenza al minimo e radio all'aria.", "Switch the radio on before plugging the cable. Lowest power, keep it ventilated."), C_TXT, F12);
  mText(y, TR("Per parlare serve una seconda radio DMR: stessa frequenza, stesso colour code, slot 2.", "To talk you need a second DMR radio: same frequency and colour code, slot 2."), C_DIM, F12);
}
static void menuScreen() {
  int y = MY + 8;
  mText(y, TR("Schermo e lingua", "Screen and language"), C_DIM, F12);
  { int ids[] = {B_LANG, B_AUTOROT, B_ROT90}; String l[] = {langEn ? "Language: English" : "Lingua: Italiano", cfg.autoRot ? TR("Rotazione: auto", "Rotation: auto") : TR("Rotazione: fissa", "Rotation: fixed"), TR("Ruota 90 gradi", "Rotate 90 degrees")};
    uint16_t c[] = {C_BTN, (uint16_t)(cfg.autoRot ? C_BTNON : C_BTN), C_BTN}; y = mRow(y, 3, ids, l, c); }
  { int ids[] = {B_BRM, 0, B_BRP}; String l[] = {"-", TR("Luminosita' ", "Brightness ") + String(cfg.bright * 100 / 255) + "%", "+"}; uint16_t c[] = {C_BTN, C_MENU, C_BTN}; y = mRow(y, 3, ids, l, c); }
  { int ids[] = {B_SLEEP, B_WAKEC}; String l[] = {cfg.sleepMin ? TR("Spegni display dopo ", "Display off after ") + String(cfg.sleepMin) + " min" : String(TR("Display sempre acceso", "Display always on")),
      cfg.wakeCall ? TR("Si riaccende con le chiamate", "Wakes up on calls") : TR("Si riaccende solo al tocco", "Wakes up on touch only")};
    uint16_t c[] = {C_BTN, (uint16_t)(cfg.wakeCall ? C_BTNON : C_BTN)}; y = mRow(y, 2, ids, l, c); }
  y += 8;
  mText(y, TR("Fascia di riposo (ogni giorno)", "Rest time (every day)"), C_DIM, F12);
  { int ids[] = {B_Q}; String l[] = {cfg.qOn ? TR("Riposo: dalle ", "Rest: from ") + hhmm(cfg.qFrom) + TR(" alle ", " to ") + hhmm(cfg.qTo) : String(TR("Riposo: spento", "Rest: off"))}; uint16_t c[] = {(uint16_t)(cfg.qOn ? C_BTNON : C_BTN)}; y = mRow(y, 1, ids, l, c); }
  if (cfg.qOn) {
    { int ids[] = {B_QFM, 0, B_QFP, B_QTM, 0, B_QTP}; String l[] = {"-", TR("dalle\n", "from\n") + hhmm(cfg.qFrom), "+", "-", TR("alle\n", "to\n") + hhmm(cfg.qTo), "+"}; uint16_t c[] = {C_BTN, C_MENU, C_BTN, C_BTN, C_MENU, C_BTN}; y = mRow(y, 6, ids, l, c); }
    { int ids[] = {B_QD, B_QR, B_QN}; String l[] = {cfg.qDisp ? TR("Display: spento", "Display: off") : TR("Display: acceso", "Display: on"), cfg.qRadio ? TR("Radio: non trasmette", "Radio: silent") : TR("Radio: normale", "Radio: normal"), cfg.qNet ? TR("Rete: scollegata", "Network: off") : TR("Rete: collegata", "Network: on")};
      uint16_t c[] = {(uint16_t)(cfg.qDisp ? C_BTNON : C_BTN), (uint16_t)(cfg.qRadio ? C_BTNON : C_BTN), (uint16_t)(cfg.qNet ? C_BTNON : C_BTN)}; y = mRow(y, 3, ids, l, c); }
    mText(y, TR("Un tocco riaccende il display; il PTT della tua radio o un TG scelto qui svegliano tutto per 10 minuti.", "A tap turns the display on; your radio's PTT or a TG picked here wakes everything for 10 minutes."), C_DIM, F12);
    if (time(nullptr) < 1700000000) mText(y, TR("L'ora non e' ancora nota: serve il WiFi.", "The time is not known yet: WiFi is needed."), C_ORANGE, F9);
  }
}
static bool kbdPresent();
static void menuInfo() {
  int y = MY + 10; char b[96];
  mText(y, FW_NAME " " FW_VERSION "  -  IU1OLR  -  " + String(__DATE__), C_YEL, F12B);
  mText(y, TR("Hotspot DMR per M5Stack Tab5 + Baofeng DM-32 con firmware WaveX", "DMR hotspot for M5Stack Tab5 + Baofeng DM-32 running WaveX"));
  mText(y, "Modem: " + String(S.modemDesc[0] ? S.modemDesc : "-"));
  snprintf(b, sizeof(b), TR("Burst: %lu verso la radio, %lu verso la rete, coda radio %d", "Bursts: %lu to the radio, %lu to the network, radio queue %d"), (unsigned long)S.downFrames, (unsigned long)S.upFrames, S.space); mText(y, b);
  if (S.net == NT_RUN) mText(y, TR("Collegato da ", "Connected for ") + String((long)((millis() - S.netUpAt) / 60000)) + " min, ping " + String((long)S.rtt) + " ms");
  mText(y, TR("Tastiera: ", "Keyboard: ") + String(kbdPresent() ? TR("collegata", "connected") : TR("assente (facoltativa)", "absent (optional)")) + "    SD: " + (sdOk ? "OK" : TR("assente", "absent")) + "    RAM: " + String((long)(ESP.getFreeHeap() / 1024)) + " kB");
  y += 4; mText(y, TR("Dispositivi USB visti:", "USB devices seen:"), C_DIM, F12);
  if (!nSeen) mText(y, TR("  nessuno", "  none"), C_DIM);
  for (int i = 0; i < nSeen; i++) { snprintf(b, sizeof(b), "  %04X:%04X   %s%s%s", uSeen[i].vid, uSeen[i].pid, chipName(uSeen[i].chip), linkErr[0] ? "   " : "", linkErr); mText(y, b, uSeen[i].chip ? C_OK : C_TXT); }
  y += 4;
  mText(y, TR("Tastiera Tab5: frecce + INVIO, ESC, TAB, F1-F4, cifre = chiama un TG", "Tab5 Keyboard: arrows + ENTER, ESC, TAB, F1-F4, digits = type a TG"), C_DIM, F12);
  mText(y, TR("Nominativi: radioid.net e Talker Alias.  Orologio: NTP.", "Callsigns: radioid.net and Talker Alias.  Clock: NTP."), C_DIM, F12);
  mText(y, TR("Solo per radioamatori. Non affiliato a Baofeng, WaveX o BrandMeister.", "For licensed amateurs only. Not affiliated with Baofeng, WaveX or BrandMeister."), C_DIM, F12);
}
static void txDraw() {
  int y = MY + 10; bool pw = txWhat == TX_PASS || txWhat == TX_WIFI;
  mText(y, txWhat == TX_CALL ? String(TR("Nominativo", "Callsign")) : txWhat == TX_PASS ? String(TR("Password hotspot di BrandMeister", "BrandMeister hotspot password")) :
           txWhat == TX_HOST ? String(TR("Indirizzo del server (vuoto = elenco)", "Server address (empty = list)")) : TR("Password della rete ", "Password for ") + wTarget, C_DIM);
  cv.fillRoundRect(MX + 12, y, MW - 24, 60, 10, C_BG);
  text(MX + 30, y + 30, txBuf + "_", C_YEL, F18B, middle_left); (void)pw; y += 68;
  static const char *lo[4] = {"1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm_.@"}, *up[4] = {"!\"#$%&/()=", "QWERTYUIOP", "ASDFGHJKL+", "ZXCVBNM*:?"},
                    *sy[4] = {"1234567890", "[]{}<>\\^~|", "',;`-_+*?!", "@#$%&=/.:\""};
  int w = (MW - 24) / 10, h = min(uiPortrait ? 92 : 84, (MY + MH - y) / 5);
  for (int r = 0; r < 4; r++) for (int c = 0; c < 10; c++) { char ch = (txShift == 1 ? up : txShift ? sy : lo)[r][c]; if (txWhat == TX_CALL) ch = toupper(ch); char t[2] = {ch, 0}; btn(MX + 12 + c * w, y + r * h, w, h, B_TX + ch, t); }
  int yy = y + 4 * h, w5 = (MW - 24) / 5;
  btn(MX + 12, yy, w5, h, B_TXSHIFT, txShift == 0 ? "ABC !#" : txShift == 1 ? "[ ] , '" : "abc", txShift ? C_BTNON : C_BTN); btn(MX + 12 + w5, yy, w5, h, B_TXSPACE, TR("spazio", "space"));
  btn(MX + 12 + 2 * w5, yy, w5, h, B_TXBS, "<-"); btn(MX + 12 + 3 * w5, yy, w5, h, B_TXESC, TR("ANNULLA", "CANCEL")); btn(MX + 12 + 4 * w5, yy, w5, h, B_TXOK, "OK", C_BTNOK);
}
static void uiMenuDraw() {
  cv.fillRect(0, TOP_H, SCR_W, SCR_H - TOP_H, C_MENU);
  int tw = SCR_W / N_TABS;
  for (int i = 0; i < N_TABS; i++) btn(i * tw, TOP_H + 4, tw, 60, B_TAB + i, tabName(i), uiMenu == i ? C_BTNON : C_BTN);
  MX = 0; MY = TOP_H + 66; MW = SCR_W; MH = SCR_H - MY - (uiNote.length() ? 34 : 0);
  if (txWhat) { txDraw(); return; }
  switch (uiMenu) { case 0: menuWifi(); break; case 1: menuHotspot(); break; case 2: menuRadio(); break; case 3: menuScreen(); break; default: menuInfo(); }
}
static void drawTop() { btnClear(RG_TOP); uiTop(); pushBand(0, TOP_H); }
static void drawMain() {
  btnClear(RG_MAIN); curRg = RG_MAIN;
  cv.fillRect(0, TOP_H, SCR_W, SCR_H - TOP_H, C_BG);
  if (uiMenu >= 0) uiMenuDraw();
  else if (uiPage == 1) drawHeard();
  else if (uiPage == 2) drawTgPage();
  else drawDash();
  if (kpWhat) { btnClear(RG_MAIN); drawKeypad(); }
  if (uiNote.length()) { cv.fillRect(0, SCR_H - 34, SCR_W, 34, 0x18E3); text(SCR_W / 2, SCR_H - 17, uiNote, C_YEL, F12, middle_center, SCR_W - 20); }
  pushBand(TOP_H, SCR_H - TOP_H);
}

// ---------------------------------------------------------------- rotazione
static volatile float imuAx = 0, imuAy = 0, imuAz = 1; static volatile bool imuOk = false;
static void uiLayout() { SCR_W = M5.Display.width(); SCR_H = M5.Display.height(); uiPortrait = SCR_H > SCR_W; }
static void uiApplyRotation(int r) {
  cfg.rot = r & 3; M5.Display.setRotation(cfg.rot); cv.deleteSprite(); uiLayout(); cv.createSprite(SCR_W, SCR_H);
  btnClear(RG_MAIN); btnClear(RG_TOP); histTop = 0; uiDirty = true;
}
static void uiRotationLoop() {
  static uint32_t tLast = 0, since = 0; static int cand = -1;
  if (!cfg.autoRot || !imuOk || uiAsleep || millis() - tLast < 200) return;
  tLast = millis();
  float ax = imuAx, ay = imuAy;
  int want = -1;
  if (fabsf(imuAz) <= 0.8f) { if (fabsf(ax) > fabsf(ay) + 0.25f) want = ax > 0 ? 3 : 1; else if (fabsf(ay) > fabsf(ax) + 0.25f) want = ay > 0 ? 0 : 2; }
  if (want < 0 || want == cfg.rot) { cand = -1; return; }
  if (want != cand) { cand = want; since = millis(); return; }
  if (millis() - since > 700) { cand = -1; uiApplyRotation(want); }
}

// ---------------------------------------------------------------- azioni
static void askTg(uint32_t t) {
  if (!(t & ~TG_PRIV)) return;
  if (S.net != NT_RUN && S.net != NT_SLEEP) { uiNote = TR("La rete non e' collegata", "The network is not connected"); return; }
  if (S.call == CS_RF) { uiNote = TR("La radio sta trasmettendo", "The radio is transmitting"); return; }
  engLinkTg(t);
}
static void kpAsk(int what, const String &v = "", bool priv = false) { kpWhat = what; kpBuf = v; kpPriv = priv; focusId = 0; }
static void txAsk(int what, const String &v) { txWhat = what; txBuf = v; txShift = 0; uiNote = ""; focusId = 0; }
static void kpOkNow() {
  int w = kpWhat; uint32_t n = strtoul(kpBuf.c_str(), nullptr, 10); kpWhat = KP_NONE; focusId = 0;
  if (w == KP_CALLTG) { if (n && n < 16777216UL) askTg(n | (kpPriv ? TG_PRIV : 0)); }
  else if (w == KP_EDITTG) { if (n < 16777216UL) { cfg.tg[kpSlot] = n ? n | (kpPriv ? TG_PRIV : 0) : 0; cfgChanged(); } }
  else if (w == KP_ID) {
    if (n < 1000000UL || n > 9999999UL) { uiNote = TR("Il DMR ID ha 7 cifre", "A DMR ID has 7 digits"); return; }
    cfg.id = n; cfgChanged(); engReconnect();
  } else if (w == KP_FREQ) {
    uint32_t f = (uint32_t)(atof(kpBuf.c_str()) * 1e6 + 0.5); f = (f + 50) / 100 * 100;
    if (!freqOk(f)) { uiNote = TR("Solo bande radioamatoriali: 144-146 e 430-440 MHz", "Amateur bands only: 144-146 and 430-440 MHz"); return; }
    cfg.freq = f; cfgChanged(); engModemRestart(); engReconnect();
    if (f >= 435000000UL && f <= 438000000UL) uiNote = TR("Attenzione: 435-438 MHz e' il segmento dei satelliti", "Warning: 435-438 MHz is the satellite segment");
    else if (f > 434000000UL) uiNote = TR("Attenzione: in Italia 434-435 e 438-440 MHz non sono dei radioamatori", "Warning: 434-435 and 438-440 MHz are not amateur bands in every country");
  }
}
static void txOkNow() {
  String t = txBuf; int w = txWhat;
  if (w != TX_WIFI) t.trim();
  if (w == TX_CALL) { if (t.length() < 3 || t.length() > 8) { uiNote = TR("Nominativo: da 3 a 8 caratteri", "Callsign: 3 to 8 characters"); return; } t.toUpperCase(); cfg.call = t; }
  else if (w == TX_PASS) cfg.pass = t;
  else if (w == TX_HOST) cfg.host = t;
  else if (w == TX_WIFI) { if (t.length() < 8) { uiNote = TR("La password WiFi ha almeno 8 caratteri", "WiFi passwords have at least 8 characters"); return; } txWhat = TX_NONE; focusId = 0; wifiTry(wTarget, t, true); return; }
  txWhat = TX_NONE; focusId = 0; cfgChanged(); engReconnect();
}
static void uiHandle(int id) {
  uiDirty = true;
  if (id >= B_PAGE && id < B_PAGE + 3) { uiMenu = -1; radioHelp = false; txWhat = TX_NONE; kpWhat = KP_NONE; uiPage = id - B_PAGE; histTop = 0; tgEdit = false; focusId = 0; return; }
  if (id >= B_TAB && id < B_TAB + N_TABS) { uiMenu = id - B_TAB; txWhat = TX_NONE; kpWhat = KP_NONE; uiNote = ""; radioHelp = false; focusId = 0; if (!uiMenu && !nNets && !wOk) scanStart(); return; }
  if (id >= B_TGQ && id < B_TGQ + N_TG) { askTg(cfg.tg[id - B_TGQ]); return; }
  if (id >= B_TGE && id < B_TGE + N_TG) { kpSlot = id - B_TGE; uint32_t t = cfg.tg[kpSlot]; kpAsk(KP_EDITTG, t ? String(t & ~TG_PRIV) : String(), t & TG_PRIV); return; }
  if (id >= B_WNET && id < B_WNET + 10) {
    int i = id - B_WNET; String p; wTarget = nets[i].ssid;
    if (nets[i].open) wifiTry(wTarget, "", true); else if (wifiPassFor(wTarget, p) && !(uiNote.length())) wifiTry(wTarget, p, true); else txAsk(TX_WIFI, "");
    return;
  }
  if (id >= B_WSAVED && id < B_WSAVED + N_WIFI) { for (int i = id - B_WSAVED; i < N_WIFI - 1; i++) cfg.wifi[i] = cfg.wifi[i + 1]; cfg.wifi[N_WIFI - 1] = WifiCred(); cfgChanged(); return; }
  if (id >= B_KEY && id < B_KEY + 10) { if (kpBuf.length() < 10) kpBuf += (char)('0' + id - B_KEY); return; }
  if (id >= B_TX && id < B_TX + 128) { if (txBuf.length() < (txWhat == TX_CALL ? 8u : 63u)) txBuf += (char)(txWhat == TX_CALL ? toupper(id - B_TX) : id - B_TX); return; }
  switch (id) {
    case B_MENU:  uiMenu = !cfg.wifi[0].ssid.length() && !wOk ? 0 : 1; kpWhat = KP_NONE; txWhat = TX_NONE; uiNote = ""; focusId = 0; if (!uiMenu && !nNets) scanStart(); return;
    case B_CLOSE: uiMenu = -1; radioHelp = false; txWhat = TX_NONE; kpWhat = KP_NONE; uiNote = ""; focusId = 0; return;
    case B_TGMAN: kpAsk(KP_CALLTG); return;
    case B_TGOFF: askTg(4000); return;
    case B_TGEDIT: tgEdit = !tgEdit; return;
    case B_UP: histTop = max(0, histTop - histRows); return;
    case B_DN: if (histTop + histRows < S.nHist) histTop += histRows; return;
    case B_WSCAN: if (!scanning) scanStart(); return;
    case B_CALL: txAsk(TX_CALL, cfg.call); return;
    case B_ID: kpAsk(KP_ID, cfg.id ? String(cfg.id) : String()); return;
    case B_SUFM: case B_SUFP: cfg.suffix = (cfg.suffix + (id == B_SUFP ? 1 : 99)) % 100; cfgChanged(); engReconnect(); return;
    case B_PASS: txAsk(TX_PASS, ""); return;
    case B_HOST: txAsk(TX_HOST, cfg.host); return;
    case B_SRVM: case B_SRVP: cfg.host = ""; cfg.server = (cfg.server + (id == B_SRVP ? 1 : N_SERVERS - 1)) % N_SERVERS; cfgChanged(); engReconnect(); return;
    case B_SELF: cfg.selfOnly = !cfg.selfOnly; cfgChanged(); return;
    case B_FREQ: kpAsk(KP_FREQ); return;
    case B_CCM: case B_CCP: cfg.cc = (cfg.cc + (id == B_CCP ? 1 : 15)) & 15; cfgChanged(); engModemRestart(); return;
    case B_RFTX: cfg.rfTx = !cfg.rfTx; cfgChanged(); if (cfg.rfTx) uiNote = TR("Il DM32 ora trasmette: antenna collegata e potenza minima!", "The DM32 now transmits: antenna on, lowest power!"); return;
    case B_DUTY: cfg.duty = cfg.duty < 25 ? 25 : cfg.duty < 50 ? 50 : cfg.duty < 75 ? 75 : cfg.duty < 100 ? 100 : 15; cfgChanged(); return;
    case B_MODEM: engModemRestart(); return;
    case B_HELP: radioHelp = !radioHelp; focusId = 0; return;
    case B_CARDN: uiHandle(B_TAB + 1); return;
    case B_CARDR: case B_CARDF: uiHandle(B_TAB + 2); return;
    case B_CARDW: uiHandle(B_TAB); return;
    case B_LANG: langEn = !langEn; cfgChanged(); return;
    case B_AUTOROT: cfg.autoRot = !cfg.autoRot; cfgChanged(); return;
    case B_ROT90: cfg.autoRot = false; uiApplyRotation(cfg.rot + 1); cfgChanged(); return;
    case B_BRM: case B_BRP: cfg.bright = constrain((int)cfg.bright + (id == B_BRP ? 25 : -25), 30, 255); M5.Display.setBrightness(cfg.bright); cfgChanged(); return;
    case B_SLEEP: cfg.sleepMin = cfg.sleepMin == 0 ? 1 : cfg.sleepMin == 1 ? 5 : cfg.sleepMin == 5 ? 10 : cfg.sleepMin == 10 ? 30 : 0; cfgChanged(); return;
    case B_WAKEC: cfg.wakeCall = !cfg.wakeCall; cfgChanged(); return;
    case B_Q: cfg.qOn = !cfg.qOn; cfgChanged(); return;
    case B_QFM: case B_QFP: cfg.qFrom = (cfg.qFrom + (id == B_QFP ? 30 : 1410)) % 1440; cfgChanged(); return;
    case B_QTM: case B_QTP: cfg.qTo = (cfg.qTo + (id == B_QTP ? 30 : 1410)) % 1440; cfgChanged(); return;
    case B_QD: cfg.qDisp = !cfg.qDisp; cfgChanged(); return;
    case B_QR: cfg.qRadio = !cfg.qRadio; cfgChanged(); return;
    case B_QN: cfg.qNet = !cfg.qNet; cfgChanged(); return;
    case B_KDOT: if (kpBuf.indexOf('.') < 0) kpBuf += '.'; return;
    case B_KPRIV: kpPriv = !kpPriv; return;
    case B_KBS: if (kpBuf.length()) kpBuf.remove(kpBuf.length() - 1); return;
    case B_KESC: kpWhat = KP_NONE; focusId = 0; return;
    case B_KOK: kpOkNow(); return;
    case B_TXSHIFT: txShift = (txShift + 1) % (txWhat == TX_CALL ? 1 : 3); return;
    case B_TXSPACE: if (txBuf.length() < 63 && txWhat != TX_CALL) txBuf += ' '; return;
    case B_TXBS: if (txBuf.length()) txBuf.remove(txBuf.length() - 1); return;
    case B_TXESC: txWhat = TX_NONE; focusId = 0; return;
    case B_TXOK: txOkNow(); return;
  }
}

// ---------------------------------------------------------------- frecce della tastiera: riquadro tra i tasti
static void focusMove(int dx, int dy) {
  int cur = -1;
  for (int i = 0; i < nub; i++) if (ubtn[i].id == focusId) cur = i;
  uiDirty = true;
  if (cur < 0) { for (int i = 0; i < nub; i++) if (ubtn[i].rg == RG_MAIN) { focusId = ubtn[i].id; return; } if (nub) focusId = ubtn[0].id; return; }
  int cx = ubtn[cur].x + ubtn[cur].w / 2, cy = ubtn[cur].y + ubtn[cur].h / 2, best = -1; long bd = 0;
  for (int i = 0; i < nub; i++) {
    if (i == cur) continue;
    int ex = ubtn[i].x + ubtn[i].w / 2 - cx, ey = ubtn[i].y + ubtn[i].h / 2 - cy;
    if (dy) ex = max(0, max(ubtn[i].x - cx, cx - (ubtn[i].x + ubtn[i].w)));          // in verticale conta la colonna coperta dal tasto
    int along = dx ? ex * dx : ey * dy, side = abs(dx ? ey : ex);
    if (along <= 6 || (dx && side > ubtn[cur].h / 2 + ubtn[i].h / 2 - 8)) continue;
    long d = dy ? 4L * along + side : along + 3L * side;        // su/giu': la riga piu' vicina; destra/sinistra: stessa riga
    if (best < 0 || d < bd) { best = i; bd = d; }
  }
  if (best >= 0) focusId = ubtn[best].id;
}
static void focusEnter() { for (int i = 0; i < nub; i++) if (ubtn[i].id == focusId) { btnFlash(i); uiHandle(ubtn[i].id); return; } }

// ---------------------------------------------------------------- standby del display
static bool uiWake() {                      // true se il display era spento (il tocco serve solo ad accenderlo)
  uiLastTouch = millis();
  if (!uiAsleep) return false;
  uiAsleep = false; M5.Display.setBrightness(cfg.bright); uiDirty = true;
  return true;
}
static void uiSleepLoop() {
  bool q = cfg.qOn && cfg.qDisp && inWindow(cfg.qFrom, cfg.qTo);
  uint32_t idle = millis() - uiLastTouch;
  static int lastCall = CS_IDLE;
  if (S.call != lastCall) { if (S.call == CS_RF || (S.call == CS_NET && cfg.wakeCall && !q)) { if (uiAsleep) uiWake(); else uiLastTouch = millis(); } lastCall = S.call; }
  uint32_t lim = q ? 60000UL : cfg.sleepMin ? cfg.sleepMin * 60000UL : 0;
  bool busy = kpWhat || txWhat || uiMenu >= 0;
  if (!uiAsleep && lim && idle > (busy ? max(lim, (uint32_t)300000UL) : lim)) { uiAsleep = true; M5.Display.setBrightness(0); }     // solo retroilluminazione: il touch e' nello stesso chip del pannello e deve restare sveglio
  else if (uiAsleep && !lim) uiWake();      // fine della fascia di riposo
}

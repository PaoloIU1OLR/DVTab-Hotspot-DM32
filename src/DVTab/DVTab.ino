/*
  DVTab v0.1.2  -  IU1OLR
  Hotspot DMR con dashboard per M5Stack Tab5: il Tab5 fa la parte del Raspberry
  Pi con Pi-Star, il Baofeng DM-32 (firmware WaveX 1.4 o successivo) quella
  della scheda MMDVM, collegato col suo cavo USB alla porta USB-A.

  Cosa fa
   - accesso a BrandMeister (protocollo Homebrew / MMDVM) col proprio DMR ID
   - passa la voce DMR rete <-> radio (simplex, slot 2), senza decodificarla
   - dashboard: chi parla (nominativo gigante, nome, paese), talkgroup, durata,
     stato di rete / radio / WiFi, talkgroup rapidi, ultimi ascoltati
   - protezioni della radio: trasmissione spenta all'inizio ("solo monitor"),
     limite di trasmissione in 10 minuti, fascia oraria di riposo
   - standby del display, rotazione automatica, italiano / inglese
   - tastiera "Tab5 Keyboard" facoltativa (vedi kbd.h)

  Sul DM-32:  Settings > Scan & more > Cable = Hotspot. Accendere la radio
  PRIMA di collegare il cavo, potenza al minimo. Per parlare serve una seconda
  radio DMR sulla stessa frequenza, stesso colour code, slot 2.

  File
    DVTab.ino      avvio, WiFi, ora
    app.h          configurazione (NVS + /dvtab.txt sulla SD), nomi TG, paesi
    dmr.h          codifica DMR (Link Control, burst, Talker Alias)
    usbser.h       USB host + chip seriale del cavo (CH340, CP210x, CDC)
    engine.h       modem, rete e ponte: il motore, in un task suo
    lookup.h       da DMR ID a nominativo (radioid.net)
    ui.h input.h   grafica e touch            kbd.h   tastiera
    splash_image.h font_big.h   GENERATI da tools/

  Arduino IDE: scheda "M5Tab5" (core M5Stack 3.3.x), Flash 16 MB, PSRAM enabled,
  partizione "Huge APP" (come YaesuTab), USB Mode "Hardware CDC".
  Librerie: M5Unified, M5GFX (facoltativa M5Unit-KEYBOARD).

  Le radio trasmettono solo se lo si accende in IMPOST. > RADIO. Uso riservato
  a radioamatori, nel rispetto delle norme sulle stazioni non presidiate.
  Licenza PolyForm Noncommercial 1.0.0.
*/
#include <M5Unified.h>
#include "app.h"
#include "usbser.h"
#include "engine.h"
#include "lookup.h"
#include "ui.h"
#include "input.h"
#include "kbd.h"

// pin SDIO del modulo WiFi ESP32-C6 del Tab5
#define SDIO2_CLK GPIO_NUM_12
#define SDIO2_CMD GPIO_NUM_13
#define SDIO2_D0  GPIO_NUM_11
#define SDIO2_D1  GPIO_NUM_10
#define SDIO2_D2  GPIO_NUM_9
#define SDIO2_D3  GPIO_NUM_8
#define SDIO2_RST GPIO_NUM_15

static String wfSsid, wfPass; static bool wfRemember = false;
static volatile int  wfResult = 0;                 // 1 riuscito, 2 fallito

static bool wifiWait(uint32_t ms) { uint32_t t0 = millis(); while (WiFi.status() != WL_CONNECTED && millis() - t0 < ms) vTaskDelay(pdMS_TO_TICKS(100)); return WiFi.status() == WL_CONNECTED; }
static bool wifiKnownNets() {                      // la rete nota col segnale migliore
  WiFi.disconnect();                               // mentre insiste su una rete rifiuta la ricerca
  int n = WiFi.scanNetworks();
  bool ok = false;
  String tried;
  for (int k = 0; k < 4 && !ok; k++) {
    int b = -1; String pass, p;
    for (int i = 0; i < n; i++) if (tried.indexOf(("|" + WiFi.SSID(i) + "|").c_str()) < 0 && wifiPassFor(WiFi.SSID(i), p) && (b < 0 || WiFi.RSSI(i) > WiFi.RSSI(b))) { b = i; pass = p; }
    if (b < 0) break;
    String s = WiFi.SSID(b); tried += "|" + s + "|";
    WiFi.begin(s.c_str(), pass.c_str());
    ok = wifiWait(10000);
  }
  WiFi.scanDelete();
  return ok;
}
// il WiFi si collega in un task: schermo e hotspot non si fermano mai
static void wifiTask(void *) {
  uint32_t lostAt = 0, tInfo = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(200));
    int job = wfJob;
    if (job == 1) {
      WiFi.disconnect(); vTaskDelay(pdMS_TO_TICKS(200));
      WiFi.begin(wfSsid.c_str(), wfPass.length() ? wfPass.c_str() : nullptr);
      wfResult = wifiWait(15000) ? 1 : 2;
      wfJob = 0; lostAt = 0;
    } else if (job == 2) { wifiKnownNets(); wfJob = 0; lostAt = millis(); }
    if (WiFi.status() == WL_CONNECTED) {
      lostAt = 0;
      if (millis() - tInfo > 4000 || !wNow.ok) {          // ogni lettura e' una richiesta all'altro chip: con calma
        tInfo = millis(); String s = WiFi.SSID(), ip = WiFi.localIP().toString(); int r = WiFi.RSSI();
        EngLock l; strlcpy(wNow.ssid, s.c_str(), sizeof(wNow.ssid)); strlcpy(wNow.ip, ip.c_str(), sizeof(wNow.ip)); wNow.rssi = r; wNow.ok = true;
      }
    } else {
      { EngLock l; wNow.ok = false; }
      if (!lostAt) lostAt = millis();
      else if (millis() - lostAt > 20000 && uiMenu != 0) { wfJob = 2; }
    }
  }
}
static void wifiTry(const String &ssid, const String &pass, bool remember) {
  if (wfJob) { uiNote = TR("Un momento, collegamento in corso...", "Please wait, already connecting..."); return; }
  wfSsid = ssid; wfPass = pass; wfRemember = remember; wfResult = 0; wfJob = 1;
  uiNote = TR("Collegamento a ", "Connecting to ") + ssid + " ...";
}
static void wifiLoop() {
  int r = wfResult; if (!r) return;
  wfResult = 0; uiDirty = true;
  if (r == 1) { if (wfRemember) { wifiRemember(wfSsid, wfPass); cfgChanged(); } uiNote = TR("Collegato a ", "Connected to ") + wfSsid; }
  else uiNote = TR("Non riesco a collegarmi a ", "Cannot connect to ") + wfSsid + TR(": password giusta?", ": is the password right?");
}

void setup() {
  auto mc = M5.config();
  M5.begin(mc);
  Serial.begin(115200);
  cfgLoad();
  M5.Display.setBrightness(cfg.bright);
  uiBegin();
  splashShow();
  if (sdOk) parseCfg(readFile("/dvtab_tg.txt"), tgKV);
  M5.Power.setExtOutput(true);                     // 5 V sulle uscite, USB-A compresa
  splashStatus(TR("Avvio WiFi...", "Starting WiFi..."), 25);
  WiFi.setPins(SDIO2_CLK, SDIO2_CMD, SDIO2_D0, SDIO2_D1, SDIO2_D2, SDIO2_D3, SDIO2_RST);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
  splashStatus(TR("Avvio USB e hotspot...", "Starting USB and hotspot..."), 55);
  if (!engBegin()) uiNote = TR("Errore avvio USB host", "USB host start error");
  lookupBegin();
  splashStatus(TR("Tastiera...", "Keyboard..."), 80);
  kbdBegin();
  splashStatus(TR("Pronto", "Ready"), 100);
  wfJob = 2;
  xTaskCreatePinnedToCore(wifiTask, "wifi", 6144, nullptr, 2, nullptr, 1);
  delay(1300);
  uiStartInput();
  if (!cfgReady()) uiNote = TR("Benvenuto! Inserisci i tuoi dati in IMPOST. > HOTSPOT", "Welcome! Enter your details in SETUP > HOTSPOT");
  uiDirty = true;
}
void loop() {
  kbdLoop();
  wifiLoop();
  uiLoop();
  delay(4);
}

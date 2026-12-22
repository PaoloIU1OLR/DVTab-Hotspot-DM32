// ============================================================================
//  app.h  -  DVTab  -  IU1OLR
//  Versione, lingua, configurazione.
//  La configurazione sta in due copie uguali: nella memoria interna (NVS) e
//  nel file /dvtab.txt della SD, cosi' resta anche dopo un aggiornamento fatto
//  dal Launcher col .bin completo. Le reti WiFi della OLR Suite
//  (/suite_config.txt) vengono lette e usate, mai modificate.
// ============================================================================
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <SD.h>
#include <SPI.h>
#include <WiFi.h>
#include <time.h>

#define FW_NAME    "DVTab"
#define FW_VERSION "v0.1.1"
#define FW_DATE    "20261222"            // AAAAMMGG: BrandMeister rifiuta l'hotspot se la versione inviata non comincia con una data
#define CFG_PATH   "/dvtab.txt"
#define SUITE_PATH "/suite_config.txt"

static bool langEn = false;
#define TR(it, en) (langEn ? (en) : (it))

// ---------------------------------------------------------------- server DMR (protocollo Homebrew)
struct DmrServer { const char *name, *host; uint16_t port; };
static const DmrServer SERVERS[] = {
  {"BrandMeister IT 2222", "2222.master.brandmeister.network", 62031},
  {"BrandMeister DE 2621", "2621.master.brandmeister.network", 62031},
  {"BrandMeister FR 2082", "2082.master.brandmeister.network", 62031},
  {"BrandMeister UK 2341", "2341.master.brandmeister.network", 62031},
  {"BrandMeister US 3102", "3102.master.brandmeister.network", 62031},
};
#define N_SERVERS ((int)(sizeof(SERVERS) / sizeof(SERVERS[0])))

#define N_TG    8
#define N_WIFI  4
#define TG_PRIV 0x80000000UL               // chiamata privata (es. Echo 9990)

struct WifiCred { String ssid, pass; };
struct Config {
  String call, pass, host;                 // nominativo, password hotspot, server a mano (vuoto = elenco)
  uint32_t id = 0;                         // DMR ID (7 cifre)
  int suffix = 1;                          // 01..99, 0 = nessuno
  int server = 0;
  uint32_t freq = 433000000UL;
  int cc = 1;
  bool selfOnly = true;                    // dalla radio passa solo il proprio DMR ID
  bool rfTx = false;                       // la radio ritrasmette le chiamate della rete
  int duty = 50;                           // % massima di trasmissione negli ultimi 10 minuti (100 = nessun limite)
  bool qOn = false;                        // fascia di riposo (minuti dalla mezzanotte)
  int qFrom = 23 * 60, qTo = 7 * 60;
  bool qDisp = true, qRadio = true, qNet = false;   // cosa si riposa: display, radio (non trasmette), rete (scollegata)
  bool wakeCall = false;                   // il display si riaccende quando arriva una chiamata
  uint32_t tg[N_TG] = {222, 22211, 22212, 2235, 91, 92, 9990 | TG_PRIV, 4000};
  uint8_t bright = 200;
  int sleepMin = 0;                        // spegni display dopo n minuti (0 = mai)
  bool autoRot = true;
  int rot = 3;
  WifiCred wifi[N_WIFI];                   // reti salvate da DVTab, la piu' recente per prima
};
static Config cfg;
static WifiCred suiteWifi[N_WIFI];         // reti della OLR Suite (sola lettura)
static bool sdOk = false;
static Preferences prefs;

static String cfgText() {
  String s = "# " FW_NAME " " FW_VERSION "\n";
  s += "LANG=" + String(langEn ? "EN" : "IT") + "\nCALL=" + cfg.call + "\nDMRID=" + String(cfg.id) + "\nSUFFIX=" + String(cfg.suffix) + "\n";
  s += "HSPASS=" + cfg.pass + "\nSERVER=" + String(cfg.server) + "\nHOST=" + cfg.host + "\n";
  s += "FREQ=" + String(cfg.freq) + "\nCC=" + String(cfg.cc) + "\nSELFONLY=" + String(cfg.selfOnly ? 1 : 0) + "\nRFTX=" + String(cfg.rfTx ? 1 : 0) + "\nDUTY=" + String(cfg.duty) + "\n";
  s += "QUIET=" + String(cfg.qOn ? 1 : 0) + "\nQFROM=" + String(cfg.qFrom) + "\nQTO=" + String(cfg.qTo) + "\nQDISP=" + String(cfg.qDisp ? 1 : 0) +
       "\nQRADIO=" + String(cfg.qRadio ? 1 : 0) + "\nQNET=" + String(cfg.qNet ? 1 : 0) + "\nWAKECALL=" + String(cfg.wakeCall ? 1 : 0) + "\n";
  for (int i = 0; i < N_TG; i++) s += "TG" + String(i + 1) + "=" + String(cfg.tg[i] & TG_PRIV ? "P" : "") + String(cfg.tg[i] & ~TG_PRIV) + "\n";
  s += "BRIGHT=" + String(cfg.bright) + "\nSLEEP=" + String(cfg.sleepMin) + "\nAUTOROT=" + String(cfg.autoRot ? 1 : 0) + "\nROT=" + String(cfg.rot) + "\n";
  for (int i = 0; i < N_WIFI; i++) s += "WIFI" + String(i + 1) + "_SSID=" + cfg.wifi[i].ssid + "\nWIFI" + String(i + 1) + "_PASS=" + cfg.wifi[i].pass + "\n";
  return s;
}
static void cfgKV(const String &k, const String &v) {
  if (k == "LANG") langEn = v == "EN" || v == "en";
  else if (k == "CALL") { cfg.call = v; cfg.call.toUpperCase(); }
  else if (k == "DMRID") cfg.id = strtoul(v.c_str(), nullptr, 10);
  else if (k == "SUFFIX") cfg.suffix = constrain((int)v.toInt(), 0, 99);
  else if (k == "HSPASS") cfg.pass = v;
  else if (k == "SERVER") cfg.server = constrain((int)v.toInt(), 0, N_SERVERS - 1);
  else if (k == "HOST") cfg.host = v;
  else if (k == "FREQ") { uint32_t f = strtoul(v.c_str(), nullptr, 10); if (f >= 144000000UL && f <= 440000000UL) cfg.freq = f; }
  else if (k == "CC") cfg.cc = constrain((int)v.toInt(), 0, 15);
  else if (k == "SELFONLY") cfg.selfOnly = v.toInt() != 0;
  else if (k == "RFTX") cfg.rfTx = v.toInt() != 0;
  else if (k == "DUTY") cfg.duty = constrain((int)v.toInt(), 10, 100);
  else if (k == "QUIET") cfg.qOn = v.toInt() != 0;
  else if (k == "QFROM") cfg.qFrom = constrain((int)v.toInt(), 0, 1439);
  else if (k == "QTO") cfg.qTo = constrain((int)v.toInt(), 0, 1439);
  else if (k == "QDISP") cfg.qDisp = v.toInt() != 0;
  else if (k == "QRADIO") cfg.qRadio = v.toInt() != 0;
  else if (k == "QNET") cfg.qNet = v.toInt() != 0;
  else if (k == "WAKECALL") cfg.wakeCall = v.toInt() != 0;
  else if (k == "BRIGHT") cfg.bright = constrain((int)v.toInt(), 30, 255);
  else if (k == "SLEEP") cfg.sleepMin = constrain((int)v.toInt(), 0, 60);
  else if (k == "AUTOROT") cfg.autoRot = v.toInt() != 0;
  else if (k == "ROT") cfg.rot = v.toInt() & 3;
  else if (k.startsWith("TG") && k.length() == 3) {
    int i = k[2] - '1';
    if (i >= 0 && i < N_TG) { bool p = v.startsWith("P"); cfg.tg[i] = strtoul(v.c_str() + (p ? 1 : 0), nullptr, 10) | (p ? TG_PRIV : 0); }
  }
  for (int i = 0; i < N_WIFI; i++) {
    if (k == "WIFI" + String(i + 1) + "_SSID") cfg.wifi[i].ssid = v;
    if (k == "WIFI" + String(i + 1) + "_PASS") cfg.wifi[i].pass = v;
  }
}
static void suiteKV(const String &k, const String &v) {
  if (k == "CALL" && !cfg.call.length()) { cfg.call = v; cfg.call.toUpperCase(); }
  for (int i = 0; i < N_WIFI; i++) {
    if (k == "WIFI" + String(i + 1) + "_SSID") suiteWifi[i].ssid = v;
    if (k == "WIFI" + String(i + 1) + "_PASS") suiteWifi[i].pass = v;
  }
}
static void parseCfg(const String &t, void (*kv)(const String &, const String &)) {
  int p = 0;
  while (p < (int)t.length()) {
    int e = t.indexOf('\n', p); if (e < 0) e = t.length();
    String l = t.substring(p, e); p = e + 1;
    while (l.length() && l[l.length() - 1] == '\r') l.remove(l.length() - 1);
    int q = l.indexOf('=');
    if (q <= 0 || l[0] == '#') continue;
    String k = l.substring(0, q), v = l.substring(q + 1);
    k.trim();
    kv(k, v);
  }
}
static String readFile(const char *path) {
  String s;
  File f = SD.open(path, FILE_READ);
  if (!f) return s;
  while (f.available() && s.length() < 8000) s += (char)f.read();
  f.close();
  return s;
}
static void cfgSave() {
  String t = cfgText();
  prefs.begin("dvtab", false); prefs.putString("cfg", t); prefs.end();
  if (!sdOk) return;
  SD.remove("/dvtab.tmp");
  File f = SD.open("/dvtab.tmp", FILE_WRITE);
  if (!f) return;
  size_t n = f.print(t);
  f.close();
  if (n == t.length()) { SD.remove(CFG_PATH); SD.rename("/dvtab.tmp", CFG_PATH); }
}
static bool sdBegin() {                              // lettore SD del Tab5: pin espliciti, uguali con qualsiasi versione del core
  SPI.begin(43, 39, 44, 42);                         // SCK, MISO, MOSI, CS
  return SD.begin(42, SPI, 20000000);
}
static void cfgLoad() {
  prefs.begin("dvtab", true); String t = prefs.getString("cfg", ""); prefs.end();
  sdOk = sdBegin();
  bool nvs = t.length() > 0;
  if (!nvs && sdOk) t = readFile(CFG_PATH);          // primo avvio dopo un aggiornamento completo: vale la SD
  parseCfg(t, cfgKV);
  if (sdOk) parseCfg(readFile(SUITE_PATH), suiteKV);
  if (!nvs && t.length()) cfgSave();
}
static bool wifiPassFor(const String &ssid, String &pass) {
  for (int i = 0; i < N_WIFI; i++) if (cfg.wifi[i].ssid.length() && cfg.wifi[i].ssid == ssid) { pass = cfg.wifi[i].pass; return true; }
  for (int i = 0; i < N_WIFI; i++) if (suiteWifi[i].ssid.length() && suiteWifi[i].ssid == ssid) { pass = suiteWifi[i].pass; return true; }
  return false;
}
static void wifiRemember(const String &ssid, const String &pass) {
  int f = N_WIFI - 1;
  for (int i = 0; i < N_WIFI; i++) if (cfg.wifi[i].ssid == ssid) { f = i; break; }
  for (int i = f; i > 0; i--) cfg.wifi[i] = cfg.wifi[i - 1];
  cfg.wifi[0].ssid = ssid; cfg.wifi[0].pass = pass;
}
// siamo nella fascia di riposo? (solo con l'ora giusta; la fascia puo' passare la mezzanotte)
static bool inWindow(int from, int to) {
  time_t t = time(nullptr);
  if (t < 1700000000 || from == to) return false;
  struct tm m; localtime_r(&t, &m);
  int now = m.tm_hour * 60 + m.tm_min;
  return from < to ? (now >= from && now < to) : (now >= from || now < to);
}
static uint32_t hotspotId() { return cfg.suffix ? cfg.id * 100UL + cfg.suffix : cfg.id; }
static bool cfgReady() { return cfg.call.length() >= 3 && cfg.id >= 1000000UL && cfg.id <= 9999999UL && cfg.pass.length() > 0; }
static bool freqOk(uint32_t f) { return (f >= 144000000UL && f <= 146000000UL) || (f >= 430000000UL && f <= 440000000UL); }

// ---------------------------------------------------------------- nomi dei talkgroup
//  Quelli di base; altri si aggiungono nel file /dvtab_tg.txt della SD: "numero=nome", uno per riga.
struct TgName { uint32_t tg; char name[18]; };
static TgName tgNames[80] = {
  {222, "Italia"}, {22211, "Liguria"}, {22212, "Piemonte"}, {22215, "D2ALP"}, {2235, "YOTA"},
  {91, "Mondiale"}, {92, "Europa"}, {93, "Nord America"}, {9, "Locale"}, {4000, "Scollega"}, {9990, "Echo"},
  {22202, "Sardegna"}, {22241, "Emilia-Romagna"}, {22291, "Sicilia"},
};
static int nTgNames = 14;
static void tgKV(const String &k, const String &v) {
  uint32_t n = strtoul(k.c_str(), nullptr, 10);
  if (!n || !v.length()) return;
  int i = 0; while (i < nTgNames && tgNames[i].tg != n) i++;
  if (i >= 80) return;
  if (i == nTgNames) nTgNames++;
  tgNames[i].tg = n; strlcpy(tgNames[i].name, v.c_str(), sizeof(tgNames[i].name));
}
static const char *tgName(uint32_t tg) {
  tg &= ~TG_PRIV;
  if (langEn) switch (tg) { case 222: return "Italy"; case 91: return "Worldwide"; case 92: return "Europe"; case 93: return "North America"; case 9: return "Local"; case 4000: return "Unlink"; }
  for (int i = 0; i < nTgNames; i++) if (tgNames[i].tg == tg) return tgNames[i].name;
  return "";
}

// ---------------------------------------------------------------- paese dal DMR ID (prime tre cifre)
static const char *countryOf(uint32_t id) {
  while (id > 9999999UL) id /= 100;
  if (id < 1000000UL) return "";
  struct C { uint16_t m; const char *it, *en; };
  static const C T[] = {{222, "Italia", "Italy"}, {202, "Grecia", "Greece"}, {204, "Olanda", "Netherlands"}, {206, "Belgio", "Belgium"}, {208, "Francia", "France"},
    {213, "Andorra", "Andorra"}, {214, "Spagna", "Spain"}, {216, "Ungheria", "Hungary"}, {218, "Bosnia", "Bosnia"}, {219, "Croazia", "Croatia"}, {220, "Serbia", "Serbia"},
    {226, "Romania", "Romania"}, {228, "Svizzera", "Switzerland"}, {230, "Cechia", "Czechia"}, {231, "Slovacchia", "Slovakia"}, {232, "Austria", "Austria"},
    {234, "Regno Unito", "UK"}, {235, "Regno Unito", "UK"}, {238, "Danimarca", "Denmark"}, {240, "Svezia", "Sweden"}, {242, "Norvegia", "Norway"}, {244, "Finlandia", "Finland"},
    {246, "Lituania", "Lithuania"}, {247, "Lettonia", "Latvia"}, {248, "Estonia", "Estonia"}, {250, "Russia", "Russia"}, {255, "Ucraina", "Ukraine"}, {260, "Polonia", "Poland"},
    {262, "Germania", "Germany"}, {263, "Germania", "Germany"}, {264, "Germania", "Germany"}, {268, "Portogallo", "Portugal"}, {270, "Lussemburgo", "Luxembourg"},
    {272, "Irlanda", "Ireland"}, {274, "Islanda", "Iceland"}, {278, "Malta", "Malta"}, {280, "Cipro", "Cyprus"}, {284, "Bulgaria", "Bulgaria"}, {286, "Turchia", "Turkey"},
    {292, "San Marino", "San Marino"}, {293, "Slovenia", "Slovenia"}, {294, "Macedonia N.", "N. Macedonia"}, {302, "Canada", "Canada"}, {334, "Messico", "Mexico"},
    {425, "Israele", "Israel"}, {440, "Giappone", "Japan"}, {441, "Giappone", "Japan"}, {450, "Corea", "Korea"}, {460, "Cina", "China"}, {466, "Taiwan", "Taiwan"},
    {505, "Australia", "Australia"}, {510, "Indonesia", "Indonesia"}, {515, "Filippine", "Philippines"}, {520, "Tailandia", "Thailand"}, {530, "Nuova Zelanda", "New Zealand"},
    {655, "Sudafrica", "South Africa"}, {722, "Argentina", "Argentina"}, {724, "Brasile", "Brazil"}, {730, "Cile", "Chile"}};
  uint32_t m = id / 10000;
  if (m >= 310 && m <= 316) return "USA";
  for (auto &c : T) if (c.m == m) return langEn ? c.en : c.it;
  return "";
}

// ============================================================================
//  lookup.h  -  DVTab  -  IU1OLR
//  Da DMR ID a nominativo e nome: elenco radioid.net, un ID alla volta, in un
//  task a bassa priorita'. Gli ultimi 200 restano in memoria. Se internet non
//  risponde si usa il nominativo contenuto nella voce (Talker Alias).
// ============================================================================
#pragma once
#ifndef DV_SIM
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#endif

struct User { uint32_t id = 0; char call[12] = "", name[24] = "", city[24] = ""; uint8_t st = 0; uint32_t used = 0; };   // st: 1 in coda, 2 trovato, 3 non trovato
#define N_USERS 200
static User users[N_USERS];
static SemaphoreHandle_t usMtx;
static volatile uint32_t usGen = 0;

static bool userGet(uint32_t id, User &u) {           // false finche' non si sa nulla; intanto mette in coda la ricerca
  if (id < 1000000UL || id > 9999999UL) return false;
  xSemaphoreTake(usMtx, portMAX_DELAY);
  int free = 0; bool ok = false, seen = false;
  for (int i = 0; i < N_USERS; i++) {
    if (users[i].id == id) { users[i].used = millis(); u = users[i]; ok = users[i].st == 2; seen = true; break; }
    if (users[i].used < users[free].used) free = i;
  }
  if (!seen) { users[free] = User(); users[free].id = id; users[free].st = 1; users[free].used = millis(); }
  xSemaphoreGive(usMtx);
  return ok;
}
static String jsonStr(const String &o, const char *k) {
  int i = o.indexOf((String("\"") + k + "\"").c_str()); if (i < 0) return "";
  i = o.indexOf(':', i); if (i < 0) return "";
  i++;
  while (i < (int)o.length() && o[i] == ' ') i++;
  if (i >= (int)o.length() || o[i] != '"') return "";
  String r; i++;
  while (i < (int)o.length() && o[i] != '"') {
    if (o[i] == '\\' && i + 1 < (int)o.length()) {
      i++;
      if (o[i] == 'u') { r += '?'; i += 5; continue; }
    }
    uint8_t c = o[i++];
    if (c >= 0xC0) {                                  // lettere accentate: i caratteri del Tab5 sono ASCII
      uint8_t d = i < (int)o.length() ? (uint8_t)o[i] : 0;
      static const char *L = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
      if (c == 0xC3 && d >= 0x80) r += L[d - 0x80]; else r += '?';
      while (i < (int)o.length() && ((uint8_t)o[i] & 0xC0) == 0x80) i++;
    } else r += (char)c;
  }
  return r;
}
static void userStore(uint32_t id, const String &body, bool answered) {
  String call = jsonStr(body, "callsign"), fn = jsonStr(body, "fname"), city = jsonStr(body, "city");
  xSemaphoreTake(usMtx, portMAX_DELAY);
  for (int i = 0; i < N_USERS; i++) if (users[i].id == id) {
    if (call.length()) {
      strlcpy(users[i].call, call.c_str(), sizeof(users[i].call));
      strlcpy(users[i].name, fn.c_str(), sizeof(users[i].name));
      strlcpy(users[i].city, city.c_str(), sizeof(users[i].city));
      users[i].st = 2;
    } else if (answered) users[i].st = 3;
    break;
  }
  xSemaphoreGive(usMtx);
  usGen = usGen + 1;
}
#ifndef DV_SIM
static void lookupTask(void *) {
  uint32_t pauseUntil = 0; int fails = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(300));
    if (WiFi.status() != WL_CONNECTED || (int32_t)(millis() - pauseUntil) < 0) continue;
    uint32_t id = 0, best = 0;
    xSemaphoreTake(usMtx, portMAX_DELAY);
    for (int i = 0; i < N_USERS; i++) if (users[i].st == 1 && users[i].used >= best) { best = users[i].used; id = users[i].id; }
    xSemaphoreGive(usMtx);
    if (!id) continue;
    int code = 0; String body;
    {
      WiFiClientSecure cs; cs.setInsecure();          // dati pubblici: nessuna password passa da qui
      HTTPClient h; h.setTimeout(6000); h.setConnectTimeout(6000); h.setUserAgent(FW_NAME "/" FW_VERSION " (IU1OLR)");
      if (h.begin(cs, "https://radioid.net/api/dmr/user/?id=" + String(id))) { code = h.GET(); if (code == 200 || code == 406 || code == 404) body = h.getString(); h.end(); }
    }
    if (code == 200 || code == 404 || code == 406) { userStore(id, body, true); fails = 0; }
    else { if (++fails > 3) fails = 3; pauseUntil = millis() + 5000UL * (1 << (2 * fails)); }     // server occupato: si riprova con calma
    vTaskDelay(pdMS_TO_TICKS(400));
  }
}
#endif
static void lookupBegin() {
  usMtx = xSemaphoreCreateMutex();
#ifndef DV_SIM
  xTaskCreatePinnedToCore(lookupTask, "lookup", 12288, nullptr, 1, nullptr, 1);
#endif
}

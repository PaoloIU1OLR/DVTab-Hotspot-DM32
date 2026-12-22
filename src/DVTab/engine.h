// ============================================================================
//  engine.h  -  DVTab  -  IU1OLR
//  Il "Raspberry" dell'hotspot, in un task suo (la grafica non lo rallenta):
//   MODEM   protocollo MMDVM sul cavo USB verso il DM32 (WaveX, Cable = Hotspot)
//   RETE    accesso a BrandMeister (protocollo Homebrew / MMDVM, UDP)
//   PONTE   voce rete -> radio e radio -> rete, solo DMR simplex, slot 2,
//           con memoria tampone e silenzio al posto dei pacchetti persi
//  La grafica legge lo stato con engSnap() e manda richieste con eng...().
// ============================================================================
#pragma once
#include <WiFiUdp.h>
#include "mbedtls/sha256.h"
#include "dmr.h"

enum { MD_NOUSB = 0, MD_NOREPLY, MD_SETUP, MD_READY };
enum { NT_OFF = 0, NT_NOWIFI, NT_NOCFG, NT_DNS, NT_LOGIN, NT_AUTH, NT_CONFIG, NT_RUN, NT_WAIT, NT_SLEEP };
enum { NE_NONE = 0, NE_DNS, NE_TIMEOUT, NE_ID, NE_PASS, NE_CONFIG, NE_CLOSED };
enum { CS_IDLE = 0, CS_NET, CS_RF, CS_LINK, CS_BLOCKED };

struct CallInfo {                          // una chiamata (in corso o nell'elenco ascoltati)
  uint32_t src = 0, dst = 0; bool priv = false, rf = false;
  time_t when = 0; uint32_t ms = 0; uint8_t loss = 0; char alias[32] = "";
};
#define N_HIST 60
struct Snap {
  int modem = 0, net = 0, netErr = 0, call = 0;
  char modemDesc[56] = ""; uint8_t modemNak = 0; int space = 0;
  uint32_t rtt = 0, netUpAt = 0, linkTg = 0; int retryIn = 0;
  uint32_t upFrames = 0, downFrames = 0; int air = 0; bool rfTx = false, cool = false, quiet = false;   // air = % in trasmissione negli ultimi 10 minuti
  CallInfo cur; int nHist = 0; uint32_t gen = 0;
};
static SemaphoreHandle_t engMtx;
static Snap es;                            // stato condiviso (sempre dentro engMtx)
static CallInfo hist[N_HIST];              // 0 = la piu' recente
struct EngLock { EngLock() { xSemaphoreTake(engMtx, portMAX_DELAY); } ~EngLock() { xSemaphoreGive(engMtx); } };
static void engSnap(Snap &s) { EngLock l; s = es; }
static bool engHist(int i, CallInfo &c) { EngLock l; if (i < 0 || i >= es.nHist) return false; c = hist[i]; return true; }

static volatile bool rqReconnect = false, rqModem = false;   // richieste dalla grafica
static volatile uint32_t rqLink = 0;
static void engReconnect()        { rqReconnect = true; }    // dopo un cambio di impostazioni di rete
static void engModemRestart()     { rqModem = true; }        // dopo un cambio di frequenza / colour code
static void engLinkTg(uint32_t t) { rqLink = t; }            // breve chiamata muta: attiva il talkgroup

// copia delle impostazioni usata dal task (la grafica puo' cambiarle in qualsiasi momento)
struct EngCfg { char call[12], pass[64], host[64]; uint32_t id, hsId, freq; uint16_t port; int cc; bool selfOnly, ready, rfTx; int duty; bool qRadio, qNet; int qFrom, qTo; };
static EngCfg ec, ecNew; static volatile bool ecPending = false;
static void engPushCfg() {                 // da chiamare dalla grafica dopo ogni modifica
  EngLock l;
  strlcpy(ecNew.call, cfg.call.c_str(), sizeof(ecNew.call)); strlcpy(ecNew.pass, cfg.pass.c_str(), sizeof(ecNew.pass));
  const DmrServer &sv = SERVERS[cfg.server];
  strlcpy(ecNew.host, cfg.host.length() ? cfg.host.c_str() : sv.host, sizeof(ecNew.host));
  ecNew.port = cfg.host.length() ? 62031 : sv.port;
  ecNew.id = cfg.id; ecNew.hsId = hotspotId(); ecNew.freq = cfg.freq; ecNew.cc = cfg.cc; ecNew.selfOnly = cfg.selfOnly; ecNew.rfTx = cfg.rfTx; ecNew.duty = cfg.duty;
  ecNew.qRadio = cfg.qOn && cfg.qRadio; ecNew.qNet = cfg.qOn && cfg.qNet; ecNew.qFrom = cfg.qFrom; ecNew.qTo = cfg.qTo; ecNew.ready = cfgReady();
  ecPending = true;
}

// ============================================================================
//  MODEM: trame E0 len cmd dati
// ============================================================================
static int mdState = MD_NOUSB, mdStep = 0, mdSpace = 0, mdSinceReq = 0;
static uint8_t mdNak = 0, mdBuf[260]; static int mdN = 0;
static uint32_t mdSent = 0, mdHeard = 0, mdReq = 0;
static bool mdReqOpen = false;
static void bridgeRf(uint8_t ctl, const uint8_t *burst);
static void bridgeRfLost();

static bool mdSend(uint8_t cmd, const uint8_t *p = nullptr, int n = 0) {
  uint8_t o[64];
  if (n > 60) return false;
  o[0] = 0xE0; o[1] = (uint8_t)(n + 3); o[2] = cmd;
  if (n) memcpy(o + 3, p, n);
  return linkWrite(o, n + 3);
}
static void mdSetupStep() {                // versione -> frequenza -> configurazione -> modo DMR
  mdSent = millis();
  switch (mdStep) {
    case 0: mdSend(0x00); break;
    case 1: {
      uint8_t p[14] = {0}; uint32_t f = ec.freq;
      for (int k = 0; k < 4; k++) p[1 + k] = p[5 + k] = (uint8_t)(f >> (8 * k));
      p[9] = 255;
      for (int k = 0; k < 4; k++) p[10 + k] = (uint8_t)(f >> (8 * k));
      mdSend(0x04, p, 14); break;
    }
    case 2: {
      uint8_t p[21] = {0x80, 0x02, 10, 0x02, 128, 128, (uint8_t)ec.cc, 0, 128, 128, 128, 128, 128, 128, 128, 128, 4, 128, 128, 128, 0};
      mdSend(0x02, p, 21); break;
    }
    case 3: { uint8_t m = 0x02; mdSend(0x03, &m, 1); break; }
  }
}
static void mdFrame(const uint8_t *b, int len) {
  uint8_t cmd = b[2]; const uint8_t *p = b + 3; int n = len - 3;
  mdHeard = millis();
  switch (cmd) {
    case 0x00: {                           // versione
      EngLock l;
      int k = min(n - 1, (int)sizeof(es.modemDesc) - 1);
      if (k > 0) { memcpy(es.modemDesc, p + 1, k); es.modemDesc[k] = 0; }
      if (mdState == MD_NOREPLY) { mdState = MD_SETUP; mdStep = 1; mdNak = 0; }
      break;
    }
    case 0x01:                             // stato: posto libero nella coda della radio
      if (n >= 6) { mdSpace = (int)p[5] - mdSinceReq; if (mdSpace < 0) mdSpace = 0; }
      mdReqOpen = false;
      break;
    case 0x70:                             // accettato
      if (mdState == MD_SETUP && n >= 1) {
        static const uint8_t want[4] = {0x00, 0x04, 0x02, 0x03};
        if (p[0] == want[mdStep]) { if (++mdStep > 3) { mdState = MD_READY; mdReq = 0; mdReqOpen = false; mdSpace = 0; } mdSent = 0; }
      }
      break;
    case 0x7F: if (n >= 1 && mdState == MD_SETUP) mdNak = p[0]; break;
    case 0x1A: if (n >= 34 && mdState == MD_READY) bridgeRf(p[0], p + 1); break;
    case 0x1B: if (mdState == MD_READY) bridgeRfLost(); break;
  }
}
static void mdTick() {
  uint32_t now = millis();
  linkTick();
  if (!linkUp()) { mdState = MD_NOUSB; mdN = 0; return; }
  uint8_t r[128]; int n;
  while ((n = linkRead(r, sizeof(r))) > 0)
    for (int i = 0; i < n; i++) {
      if (mdN == 0 && r[i] != 0xE0) continue;
      mdBuf[mdN++] = r[i];
      if (mdN >= 2 && mdBuf[1] < 3) { mdN = 0; continue; }
      if (mdN >= 2 && mdN == mdBuf[1]) { mdFrame(mdBuf, mdN); mdN = 0; }
    }
  if (mdState == MD_NOUSB) { mdState = MD_NOREPLY; mdSent = 0; mdStep = 0; }
  if (rqModem) { rqModem = false; if (mdState >= MD_SETUP) { mdState = MD_SETUP; mdStep = 1; mdSent = 0; mdNak = 0; mdHeard = now; } }
  if (mdState == MD_NOREPLY) { mdStep = 0; if (now - mdSent > 800) mdSetupStep(); return; }
  if (now - mdHeard > 3000) { mdState = MD_NOREPLY; mdN = 0; return; }
  if (mdState == MD_SETUP) { if (!mdSent || now - mdSent > 700) mdSetupStep(); return; }
  uint32_t every = 200;
  if ((!mdReqOpen && now - mdReq > every) || (mdReqOpen && now - mdReq > 600)) { mdReq = now; mdReqOpen = true; mdSinceReq = 0; mdSend(0x01); }
}

// ============================================================================
//  RETE: accesso al server e pacchetti DMRD
// ============================================================================
static WiFiUDP udp;
static IPAddress ntIp;
static int ntState = NT_OFF, ntErr = NE_NONE;
static uint32_t ntT = 0, ntPing = 0, ntPong = 0, ntRtt = 0, ntRetryAt = 0, ntUpAt = 0;
static void bridgeNet(const uint8_t *p, int n);

static bool ntSend(const uint8_t *p, int n) { return udp.beginPacket(ntIp, ec.port) && udp.write(p, n) == (size_t)n && udp.endPacket(); }
static void putId(uint8_t *o, uint32_t v) { o[0] = v >> 24; o[1] = v >> 16; o[2] = v >> 8; o[3] = v; }
static void ntRetry(int err, uint32_t ms) { ntErr = err; ntState = NT_WAIT; ntRetryAt = millis() + ms; }
// riposo: si interrompe da solo per 10 minuti se si usa la radio o si chiama un TG dal Tab5
#define AWAKE_MS 600000UL
static bool quietNow = false; static uint32_t awakeAt = 0;
static void ntClose() {
  if (ntState == NT_RUN) { uint8_t o[9]; memcpy(o, "RPTCL", 5); putId(o + 5, ec.hsId); ntSend(o, 9); }
  udp.stop();
}
static void ntConfig() {
  char c[320]; float mhz = ec.freq / 1e6f;
  memset(c, 0, sizeof(c));
  memcpy(c, "RPTC", 4); putId((uint8_t *)c + 4, ec.hsId);
  char desc[24]; snprintf(desc, sizeof(desc), "%.4f MHz", mhz);
  snprintf(c + 8, sizeof(c) - 8, "%-8.8s%09lu%09lu%02u%02u%8.8s%9.9s%03d%-20.20s%-19.19s%c%-124.124s%-40.40s%-40.40s",
           ec.call, (unsigned long)ec.freq, (unsigned long)ec.freq, 1u, (unsigned)ec.cc, "0.000000", "00.000000", 0, "", desc, '4', "",
           FW_DATE "_" FW_NAME "_" FW_VERSION, "MMDVM_" FW_NAME);
  ntSend((uint8_t *)c, 302);
}
static void ntPacket(const uint8_t *b, int n) {
  uint8_t o[40]; uint32_t now = millis();
  if (n >= 53 && !memcmp(b, "DMRD", 4)) { if (ntState == NT_RUN) { ntPong = now; bridgeNet(b, n); } return; }
  if (n >= 7 && !memcmp(b, "MSTPONG", 7)) { ntPong = now; ntRtt = now - ntPing; return; }
  if (n >= 6 && !memcmp(b, "MSTNAK", 6)) {                    // rifiuto: con password sbagliata non si insiste troppo
    int e = ntState == NT_AUTH ? NE_PASS : ntState == NT_LOGIN ? NE_ID : ntState == NT_CONFIG ? NE_CONFIG : NE_CLOSED;
    udp.stop(); ntRetry(e, e == NE_CLOSED ? 5000 : 30000);
    return;
  }
  if (n >= 5 && !memcmp(b, "MSTCL", 5)) { udp.stop(); ntRetry(NE_CLOSED, 10000); return; }
  if (n >= 6 && !memcmp(b, "RPTACK", 6)) {
    if (ntState == NT_LOGIN && n >= 10) {
      uint8_t h[4 + 64]; int pl = strlen(ec.pass);
      memcpy(h, b + 6, 4); memcpy(h + 4, ec.pass, pl);
      memcpy(o, "RPTK", 4); putId(o + 4, ec.hsId);
      mbedtls_sha256(h, 4 + pl, o + 8, 0);
      ntSend(o, 40); ntState = NT_AUTH; ntT = now;
    } else if (ntState == NT_AUTH) { ntConfig(); ntState = NT_CONFIG; ntT = now; }
    else if (ntState == NT_CONFIG) { ntState = NT_RUN; ntErr = NE_NONE; ntPong = ntUpAt = now; ntPing = 0; }
  }
}
static void ntTick() {
  uint32_t now = millis();
  bool wifi = WiFi.status() == WL_CONNECTED;
  if (rqReconnect) { rqReconnect = false; ntClose(); ntErr = NE_NONE; ntState = NT_OFF; }
  if (!wifi) { if (ntState != NT_NOWIFI) { udp.stop(); ntState = NT_NOWIFI; } return; }
  if (quietNow && ec.qNet) { if (ntState != NT_SLEEP) { ntClose(); ntState = NT_SLEEP; ntErr = NE_NONE; } return; }
  if (ntState == NT_SLEEP) ntState = NT_OFF;
  if (!ec.ready) { ntState = NT_NOCFG; return; }
  switch (ntState) {
    case NT_OFF: case NT_NOWIFI: case NT_NOCFG: ntState = NT_DNS; return;       // al giro dopo: cosi' lo stato si vede
    case NT_WAIT: if ((int32_t)(now - ntRetryAt) >= 0) ntState = NT_DNS; return;
    case NT_DNS: {
      if (!WiFi.hostByName(ec.host, ntIp)) { ntRetry(NE_DNS, 10000); return; }
      udp.stop(); udp.begin(62032);
      uint8_t o[8]; memcpy(o, "RPTL", 4); putId(o + 4, ec.hsId);
      ntSend(o, 8); ntState = NT_LOGIN; ntT = millis();
      return;
    }
  }
  uint8_t b[600]; int n, g = 0;
  while (g++ < 12 && (n = udp.parsePacket()) > 0) {
    n = udp.read(b, sizeof(b));
    if (n > 0 && udp.remoteIP() == ntIp) ntPacket(b, n);
    if (ntState < NT_LOGIN || ntState == NT_WAIT) return;
  }
  now = millis();
  if (ntState == NT_RUN) {
    if (!ntPing || now - ntPing > 10000) { uint8_t o[11]; memcpy(o, "RPTPING", 7); putId(o + 7, ec.hsId); ntPing = now; ntSend(o, 11); }
    if (now - ntPong > 45000) { udp.stop(); ntRetry(NE_TIMEOUT, 3000); }
  } else if (now - ntT > 8000) { udp.stop(); ntRetry(NE_TIMEOUT, 10000); }
}

// ============================================================================
//  PONTE
// ============================================================================
#define BQ_N 64
struct BFrame { uint8_t ctl, d[33]; };
static BFrame bq[BQ_N]; static int bqH = 0, bqT = 0;           // rete -> radio
static int  bqCount() { return (bqT - bqH + BQ_N) % BQ_N; }
static void bqPush(uint8_t ctl, const uint8_t *d) {
  int nx = (bqT + 1) % BQ_N;
  if (nx == bqH) bqH = (bqH + 1) % BQ_N;                         // piena (modem assente): si perde la piu' vecchia
  bq[bqT].ctl = ctl; memcpy(bq[bqT].d, d, 33); bqT = nx;
}
#define PREBUF   5                          // burst voce da raccogliere prima di partire (5 x 60 ms)
#define NET_LOST 2000                       // ms senza pacchetti = chiamata finita
#define HANG_MS  4000                       // dopo una chiamata si resta su quel TG
static struct {
  int st = CS_IDLE; DmrLc lc; uint32_t stream = 0, t0 = 0, last = 0, playEnd = 0;
  int vi = 5, voice = 0, lost = 0; uint8_t seq = 0; bool started = false, ended = false;
  time_t when = 0; TalkerAlias ta; uint8_t frag[4][4];
} cl;
static uint32_t hangDst = 0, hangAt = 0, curTg = 0;
static uint8_t  txSeq = 0; static uint32_t txStream = 0;
static uint32_t blockAt = 0, blockSrc = 0, upN = 0, dnN = 0, stGen = 0;
static struct { bool on = false; int k = 0; uint32_t next = 0; DmrLc lc; uint8_t frag[4][4]; } lk;

static void clFill(CallInfo &c) {
  c.src = cl.lc.src; c.dst = cl.lc.dst; c.priv = cl.lc.priv; c.rf = cl.st == CS_RF; c.when = cl.when;
  c.ms = millis() - cl.t0; int tot = cl.voice + cl.lost; c.loss = tot ? cl.lost * 100 / tot : 0;
  strlcpy(c.alias, cl.ta.text, sizeof(c.alias));
}
static void clStart(int st, const DmrLc &lc, uint32_t stream) {
  cl.st = st; cl.lc = lc; cl.stream = stream; cl.t0 = cl.last = millis(); cl.when = time(nullptr);
  cl.vi = 5; cl.voice = cl.lost = 0; cl.started = cl.ended = false; cl.ta.reset();
  uint8_t raw[9]; lcBytes(lc, raw); embEncode(raw, cl.frag);
  stGen++;
}
static void clEnd() {
  if (cl.st == CS_IDLE) return;
  CallInfo c; clFill(c); c.ms = cl.last > cl.t0 ? cl.last - cl.t0 : 0;
  if (cl.voice) c.ms = max(c.ms, (uint32_t)((cl.voice + cl.lost) * 60));
  { EngLock l;
    // la stessa persona sullo stesso TG entro pochi secondi: una riga sola, aggiornata
    bool same = es.nHist && hist[0].src == c.src && hist[0].dst == c.dst && hist[0].rf == c.rf && c.when - hist[0].when < 20;
    if (!same) { for (int i = min(es.nHist, N_HIST - 1); i > 0; i--) hist[i] = hist[i - 1]; if (es.nHist < N_HIST) es.nHist++; }
    hist[0] = c; }
  if (!cl.lc.priv) curTg = cl.lc.dst;
  hangDst = cl.lc.dst; hangAt = millis();
  cl.st = CS_IDLE; stGen++;
}

// ---------------------------------------------------------------- rete -> radio
static void bridgeNet(const uint8_t *p, int n) {
  DmrLc lc;
  lc.src = ((uint32_t)p[5] << 16) | ((uint32_t)p[6] << 8) | p[7];
  lc.dst = ((uint32_t)p[8] << 16) | ((uint32_t)p[9] << 8) | p[10];
  lc.priv = p[15] & 0x40;
  int kind = (p[15] >> 4) & 3, low = p[15] & 0x0F;               // 0 voce, 1 voce con sync, 2 dati
  uint32_t stream; memcpy(&stream, p + 16, 4);
  uint8_t seq = p[4]; const uint8_t *d = p + 20;
  if (kind == 2 && low != DT_LC_HEADER && low != DT_TERMINATOR) return;   // SMS e dati: non in questa versione
  uint32_t now = millis(); uint8_t b[33];
  if (cl.st == CS_RF || lk.on) return;                            // la radio ha la precedenza
  if (cl.st == CS_NET && cl.stream != stream) {
    if (!cl.ended && now - cl.last < 400) return;                 // un'altra chiamata sopra quella in corso
    if (!cl.ended) { lcBurst(cl.lc, DT_TERMINATOR, ec.cc, b); bqPush(0x40 | DT_TERMINATOR, b); }
    clEnd();
  }
  if (cl.st == CS_IDLE) {
    if (kind == 2 && low == DT_TERMINATOR) return;
    static uint32_t lastEnded = 0;
    if (hangDst && lc.dst != hangDst && !lc.priv && now - hangAt < HANG_MS) { lastEnded = stream; return; }
    if (stream == lastEnded && now - hangAt < HANG_MS) return;
    clStart(CS_NET, lc, stream);
    lcBurst(lc, DT_LC_HEADER, ec.cc, b); bqPush(0x40 | DT_LC_HEADER, b);
    cl.seq = kind == 2 ? (uint8_t)(seq + 1) : seq;
    if (kind == 2) return;
  }
  if (cl.ended) return;
  cl.last = now;
  if (kind == 2) {
    if (low == DT_LC_HEADER) { if (!cl.voice) cl.seq = seq + 1; return; }
    lcBurst(cl.lc, DT_TERMINATOR, ec.cc, b); bqPush(0x40 | DT_TERMINATOR, b);
    cl.ended = true;
    return;
  }
  int8_t diff = (int8_t)(seq - cl.seq);
  if (diff < 0 && diff > -20) return;                             // arrivato tardi: gia' coperto col silenzio
  if (diff > 0 && diff <= 12) for (int i = 0; i < diff; i++) {    // buco: silenzio
    cl.vi = (cl.vi + 1) % 6; silenceBurst(cl.vi, ec.cc, cl.frag, b);
    bqPush(cl.vi ? cl.vi : 0x20, b); cl.lost++;
  }
  cl.seq = seq + 1;
  cl.vi = kind == 1 ? 0 : (low >= 1 && low <= 5) ? low : (cl.vi + 1) % 6;
  cl.voice++;
  if (cl.ta.feed(cl.vi, d)) stGen++;
  bqPush(cl.vi ? cl.vi : 0x20, d);
}
// protezione della radio: tempo in trasmissione, a caselle di 1 minuto
static uint32_t airMs[10]; static int airI = 0; static uint32_t airMin = 0; static bool airCool = false;
static int airPct() { uint32_t s = 0; for (int i = 0; i < 10; i++) s += airMs[i]; return (int)(s / 6000); }
static void airTick() {
  uint32_t now = millis();
  static uint32_t tQ = 0;
  if (now - tQ > 1000) {
    tQ = now;
    bool q = (ec.qRadio || ec.qNet) && inWindow(ec.qFrom, ec.qTo) && !(awakeAt && now - awakeAt < AWAKE_MS);
    if (q != quietNow) { quietNow = q; stGen++; }
  }
  if (now - airMin >= 60000) { airMin = now; airI = (airI + 1) % 10; airMs[airI] = 0; }
  int p = airPct();
  if (ec.duty >= 100) airCool = false;
  else if (!airCool && p >= ec.duty) { airCool = true; stGen++; }
  else if (airCool && p < ec.duty * 7 / 10) { airCool = false; stGen++; }     // riparte quando e' scesa del 30%
}
static void bridgeDown() {
  uint32_t now = millis(); uint8_t b[33];
  airTick();
  if (cl.st == CS_NET && !cl.ended && now - cl.last > NET_LOST) {
    lcBurst(cl.lc, DT_TERMINATOR, ec.cc, b); bqPush(0x40 | DT_TERMINATOR, b); cl.ended = true;
  }
  if (mdState != MD_READY || !ec.rfTx || airCool || (quietNow && ec.qRadio)) {   // radio assente, solo monitor, in pausa o a riposo: si vede comunque chi parla
    if (cl.st == CS_NET && cl.started && mdState == MD_READY) {    // chiamata in aria: si chiude in ordine
      uint8_t f[34]; f[0] = 0x40 | DT_TERMINATOR; lcBurst(cl.lc, DT_TERMINATOR, ec.cc, f + 1);
      mdSend(0x1A, f, 34); cl.started = false;
    }
    bqH = bqT;
    if (cl.st == CS_NET && cl.ended) clEnd();
    return;
  }
  if (cl.st == CS_NET && !cl.started) {
    if (bqCount() <= PREBUF && !cl.ended && now - cl.t0 < 500) return;
    cl.started = true; cl.playEnd = now;
  }
  // coda quasi vuota e pacchetti in ritardo: si tiene viva la trasmissione col silenzio
  if (cl.st == CS_NET && cl.started && !cl.ended && bqH == bqT && (int32_t)(cl.playEnd - now) < 120) {
    cl.vi = (cl.vi + 1) % 6; silenceBurst(cl.vi, ec.cc, cl.frag, b);
    bqPush(cl.vi ? cl.vi : 0x20, b); cl.lost++; cl.seq++;
  }
  while (bqH != bqT && mdSpace > 2) {
    if (!mdSend(0x1A, &bq[bqH].ctl, 34)) break;
    bool voice = !(bq[bqH].ctl & 0x40);
    bqH = (bqH + 1) % BQ_N; mdSpace--; mdSinceReq++; dnN++; airMs[airI] += 60;
    if (voice) cl.playEnd = max((int32_t)(cl.playEnd - now), (int32_t)0) + now + 60;
  }
  if (cl.st == CS_NET && cl.ended && bqH == bqT) clEnd();
}

// ---------------------------------------------------------------- radio -> rete
static void netVoice(uint8_t flags, const uint8_t *burst, const DmrLc &lc) {
  uint8_t o[55] = {0};
  memcpy(o, "DMRD", 4); o[4] = txSeq++;
  o[5] = lc.src >> 16; o[6] = lc.src >> 8; o[7] = lc.src;
  o[8] = lc.dst >> 16; o[9] = lc.dst >> 8; o[10] = lc.dst;
  putId(o + 11, ec.hsId);
  o[15] = 0x80 | (lc.priv ? 0x40 : 0) | flags;                    // slot 2
  memcpy(o + 16, &txStream, 4);
  memcpy(o + 20, burst, 33);
  if (ntState == NT_RUN) ntSend(o, 55);
  upN++;
}
static void rfEnd() {
  uint8_t b[33]; lcBurst(cl.lc, DT_TERMINATOR, ec.cc, b);
  netVoice(0x20 | DT_TERMINATOR, b, cl.lc);
  clEnd();
}
static void bridgeRf(uint8_t ctl, const uint8_t *burst) {
  uint32_t now = millis();
  if (ctl & 0x40) {
    int dt = ctl & 0x0F; DmrLc lc;
    if (dt == DT_LC_HEADER) {
      if (!lcParse(burst, dt, lc)) return;
      if (cl.st == CS_RF) { cl.last = now; return; }
      if (cl.st == CS_NET) { if (!cl.ended) return; clEnd(); }
      if (lk.on) return;
      if (ec.selfOnly && lc.src != ec.id) { if (!blockAt) stGen++; blockAt = now; blockSrc = lc.src; return; }
      blockAt = 0; bqH = bqT; awakeAt = now; quietNow = false;
      txStream = esp_random() | 1; txSeq = 0;
      clStart(CS_RF, lc, txStream);
      netVoice(0x20 | DT_LC_HEADER, burst, lc);
    } else if (dt == DT_TERMINATOR && cl.st == CS_RF) { cl.last = now; rfEnd(); }
    return;
  }
  if (cl.st != CS_RF) return;
  int n = (ctl & 0x20) ? 0 : (ctl & 0x0F);
  cl.last = now; cl.voice++; cl.vi = n;
  if (cl.ta.feed(n, burst)) stGen++;
  netVoice(n ? n : 0x10, burst, cl.lc);
}
static void bridgeRfLost() { if (cl.st == CS_RF) rfEnd(); }

// ---------------------------------------------------------------- attivazione di un talkgroup dal Tab5
static void linkTickTg() {
  uint32_t now = millis();
  if (rqLink && !lk.on) {
    if (quietNow) { awakeAt = now; quietNow = false; }            // sveglia: il TG si attiva appena la rete e' pronta
    if (awakeAt && now - awakeAt < 8000 && ntState != NT_RUN) return;
    uint32_t t = rqLink; rqLink = 0;
    if (ntState != NT_RUN || cl.st == CS_RF || !ec.id) return;
    if (cl.st == CS_NET) { uint8_t b[33]; if (!cl.ended) { lcBurst(cl.lc, DT_TERMINATOR, ec.cc, b); bqPush(0x40 | DT_TERMINATOR, b); cl.ended = true; } }
    lk.on = true; lk.k = 0; lk.next = now; lk.lc.src = ec.id; lk.lc.dst = t & ~TG_PRIV; lk.lc.priv = (t & TG_PRIV) != 0;
    uint8_t raw[9]; lcBytes(lk.lc, raw); embEncode(raw, lk.frag);
    txStream = esp_random() | 1; txSeq = 0; stGen++;
  }
  if (!lk.on || (int32_t)(now - lk.next) < 0) return;
  uint8_t b[33];
  if (lk.k == 0) { lcBurst(lk.lc, DT_LC_HEADER, ec.cc, b); netVoice(0x20 | DT_LC_HEADER, b, lk.lc); }
  else if (lk.k <= 12) { int n = (lk.k - 1) % 6; silenceBurst(n, ec.cc, lk.frag, b); netVoice(n ? n : 0x10, b, lk.lc); }
  else {
    lcBurst(lk.lc, DT_TERMINATOR, ec.cc, b); netVoice(0x20 | DT_TERMINATOR, b, lk.lc);
    lk.on = false; stGen++;
    if (!lk.lc.priv) curTg = lk.lc.dst == 4000 ? 0 : lk.lc.dst;
    hangDst = 0;
    return;
  }
  lk.k++; lk.next += 60;
}

// ============================================================================
static void engStep() {                    // un giro del motore (ogni 4 ms circa)
  if (ecPending) { EngLock l; ec = ecNew; ecPending = false; }
  mdTick(); ntTick(); linkTickTg(); bridgeDown();
  uint32_t now = millis();
  if (cl.st == CS_RF && now - cl.last > 1000) rfEnd();
  if (blockAt && now - blockAt > 3000) { blockAt = 0; stGen++; }
  static uint32_t tPub = 0, gPub = ~0u; static int mPub = -1, nPub = -1;
  if (stGen != gPub || mdState != mPub || ntState != nPub || now - tPub > 200) {
    tPub = now; gPub = stGen; mPub = mdState; nPub = ntState;
    EngLock l;
    es.modem = mdState; es.modemNak = mdNak; es.space = mdSpace;
    es.net = ntState; es.netErr = ntErr; es.rtt = ntRtt; es.netUpAt = ntUpAt; es.linkTg = curTg;
    es.retryIn = ntState == NT_WAIT ? max(0, (int)((int32_t)(ntRetryAt - now) / 1000)) : 0;
    es.air = airPct(); es.rfTx = ec.rfTx; es.cool = airCool; es.quiet = quietNow; es.upFrames = upN; es.downFrames = dnN;
    es.call = lk.on ? CS_LINK : cl.st != CS_IDLE ? cl.st : blockAt ? CS_BLOCKED : CS_IDLE;
    if (cl.st != CS_IDLE) clFill(es.cur);
    else if (lk.on) { es.cur = CallInfo(); es.cur.src = lk.lc.src; es.cur.dst = lk.lc.dst; es.cur.priv = lk.lc.priv; }
    else if (blockAt) { es.cur = CallInfo(); es.cur.src = blockSrc; }
    es.gen = stGen;
  }
}
static void engTask(void *) { for (;;) { engStep(); vTaskDelay(pdMS_TO_TICKS(4)); } }
static bool engBegin() {
  engMtx = xSemaphoreCreateMutex();
  engPushCfg();
  bool ok = linkBegin();
  xTaskCreatePinnedToCore(engTask, "hotspot", 12288, nullptr, 5, nullptr, 0);
  return ok;
}

// ============================================================================
//  dmr.h  -  DVTab  -  IU1OLR
//  Il minimo di codifica DMR (ETSI TS 102 361-1) che serve a un hotspot:
//   - Link Control completo (chi parla / su quale TG) in un burst da 33 byte:
//     Reed-Solomon (12,9) + BPTC (196,96) + slot type (Golay 20,8) + sync
//   - EMB e LC "embedded" nei burst voce, Talker Alias in lettura
//   - burst di silenzio per coprire i pacchetti persi
//  La voce (AMBE+2) non viene mai decodificata: passa cosi' com'e'.
//  File senza dipendenze da Arduino: si prova anche sul PC.
// ============================================================================
#pragma once
#include <stdint.h>
#include <string.h>

#define DT_LC_HEADER  1
#define DT_TERMINATOR 2

static inline bool bGet(const uint8_t *p, int i) { return (p[i >> 3] >> (7 - (i & 7))) & 1; }
static inline void bSet(uint8_t *p, int i, bool v) { uint8_t m = 0x80 >> (i & 7); if (v) p[i >> 3] |= m; else p[i >> 3] &= ~m; }

// ---------------------------------------------------------------- Reed-Solomon (12,9) su GF(256), polinomio 0x11D
static uint8_t gfMul(uint8_t a, uint8_t b) {
  uint8_t r = 0;
  while (b) { if (b & 1) r ^= a; a = (a << 1) ^ ((a & 0x80) ? 0x1D : 0); b >>= 1; }
  return r;
}
static void rs129(const uint8_t *msg, uint8_t par[3]) {
  static const uint8_t g[3] = {0x40, 0x38, 0x0E};
  par[0] = par[1] = par[2] = 0;
  for (int i = 0; i < 9; i++) {
    uint8_t fb = msg[i] ^ par[2];
    par[2] = par[1] ^ gfMul(g[2], fb);
    par[1] = par[0] ^ gfMul(g[1], fb);
    par[0] = gfMul(g[0], fb);
  }
}

// ---------------------------------------------------------------- BPTC (196,96)
static const uint8_t BPTC_FIRST[9] = {4, 16, 31, 46, 61, 76, 91, 106, 121};   // primo bit utile di ogni riga
static inline int burstBit(int raw) { return raw < 98 ? raw : raw + 68; }       // 196 bit ai lati del blocco centrale
static void bptcEncode(const uint8_t info[12], uint8_t burst[33]) {
  bool d[196] = {false};
  int k = 0;
  for (int r = 0; r < 9; r++) for (int i = BPTC_FIRST[r], e = 12 + r * 15; i < e; i++) d[i] = bGet(info, k++);
  for (int r = 0; r < 9; r++) {                       // righe: Hamming (15,11)
    bool *p = d + 1 + r * 15;
    p[11] = p[0] ^ p[1] ^ p[2] ^ p[3] ^ p[5] ^ p[7] ^ p[8];
    p[12] = p[1] ^ p[2] ^ p[3] ^ p[4] ^ p[6] ^ p[8] ^ p[9];
    p[13] = p[2] ^ p[3] ^ p[4] ^ p[5] ^ p[7] ^ p[9] ^ p[10];
    p[14] = p[0] ^ p[1] ^ p[2] ^ p[4] ^ p[6] ^ p[7] ^ p[10];
  }
  for (int c = 0; c < 15; c++) {                      // colonne: Hamming (13,9)
    bool v[9]; for (int r = 0; r < 9; r++) v[r] = d[1 + c + r * 15];
    d[1 + c + 9 * 15]  = v[0] ^ v[1] ^ v[3] ^ v[5] ^ v[6];
    d[1 + c + 10 * 15] = v[0] ^ v[1] ^ v[2] ^ v[4] ^ v[6] ^ v[7];
    d[1 + c + 11 * 15] = v[0] ^ v[1] ^ v[2] ^ v[3] ^ v[5] ^ v[7] ^ v[8];
    d[1 + c + 12 * 15] = v[0] ^ v[2] ^ v[4] ^ v[5] ^ v[8];
  }
  for (int i = 0; i < 196; i++) bSet(burst, burstBit((i * 181) % 196), d[i]);
}
static void bptcDecode(const uint8_t burst[33], uint8_t info[12]) {   // senza correzione: la fa gia' il modem / la rete
  bool d[196];
  for (int i = 0; i < 196; i++) d[i] = bGet(burst, burstBit((i * 181) % 196));
  int k = 0;
  for (int r = 0; r < 9; r++) for (int i = BPTC_FIRST[r], e = 12 + r * 15; i < e; i++) bSet(info, k++, d[i]);
}

// ---------------------------------------------------------------- codici a blocco corti (forma sistematica)
static uint32_t polyRem(uint32_t data, int k, int r, uint32_t gen) {   // resto della divisione binaria
  uint32_t v = data << r;
  for (int i = k + r - 1; i >= r; i--) if (v & (1UL << i)) v ^= gen << (i - r);
  return v & ((1UL << r) - 1);
}
static uint32_t golay208(uint8_t d) {                 // slot type: 8 dati + 11 Golay + 1 parita'
  uint32_t w = ((uint32_t)d << 11) | polyRem(d, 8, 11, 0xC75);
  return (w << 1) | (uint32_t)(__builtin_popcount(w) & 1);
}
static uint16_t qr167(uint8_t d) {                    // EMB: 7 dati + 8 residui quadratici + 1 parita'
  uint32_t w = ((uint32_t)d << 8) | polyRem(d, 7, 8, 0x139);
  return (uint16_t)((w << 1) | (uint32_t)(__builtin_popcount(w) & 1));
}

// ---------------------------------------------------------------- burst
static const uint8_t SYNC_DATA[6]  = {0xD5, 0xD7, 0xF7, 0x7F, 0xD7, 0x57};     // stazione mobile, dati
static const uint8_t SYNC_VOICE[6] = {0x7F, 0x7D, 0x5D, 0xD5, 0x7D, 0xFD};     // stazione mobile, voce
static void putMid(uint8_t b[33], const uint8_t mid[6]) {                      // 48 bit centrali (108..155)
  for (int i = 0; i < 48; i++) bSet(b, 108 + i, bGet(mid, i));
}
struct DmrLc { uint32_t src = 0, dst = 0; bool priv = false; };
static void lcBytes(const DmrLc &lc, uint8_t o[9]) {
  o[0] = lc.priv ? 3 : 0; o[1] = 0; o[2] = 0;
  o[3] = lc.dst >> 16; o[4] = lc.dst >> 8; o[5] = lc.dst;
  o[6] = lc.src >> 16; o[7] = lc.src >> 8; o[8] = lc.src;
}
// burst intestazione (dt 1) o fine chiamata (dt 2)
static void lcBurst(const DmrLc &lc, int dt, int cc, uint8_t b[33]) {
  uint8_t in[12], par[3];
  memset(b, 0, 33);
  lcBytes(lc, in);
  rs129(in, par);
  uint8_t mask = dt == DT_LC_HEADER ? 0x96 : 0x99;
  in[9] = par[2] ^ mask; in[10] = par[1] ^ mask; in[11] = par[0] ^ mask;
  bptcEncode(in, b);
  uint32_t st = golay208((uint8_t)((cc << 4) | dt));
  for (int i = 0; i < 10; i++) { bSet(b, 98 + i, (st >> (19 - i)) & 1); bSet(b, 156 + i, (st >> (9 - i)) & 1); }
  putMid(b, SYNC_DATA);
}
// legge chi / dove da un burst di intestazione; false se il controllo non torna
static bool lcParse(const uint8_t b[33], int dt, DmrLc &lc) {
  uint8_t in[12], par[3];
  bptcDecode(b, in);
  rs129(in, par);
  uint8_t mask = dt == DT_LC_HEADER ? 0x96 : 0x99;
  if (in[9] != (par[2] ^ mask) || in[10] != (par[1] ^ mask) || in[11] != (par[0] ^ mask)) return false;
  uint8_t flco = in[0] & 0x3F;
  if (flco != 0 && flco != 3) return false;
  lc.priv = flco == 3;
  lc.dst = ((uint32_t)in[3] << 16) | ((uint32_t)in[4] << 8) | in[5];
  lc.src = ((uint32_t)in[6] << 16) | ((uint32_t)in[7] << 8) | in[8];
  return true;
}

// ---------------------------------------------------------------- LC embedded: 72 bit + CRC5 in 4 frammenti da 32 bit
static const uint8_t EMB_LEN[7]  = {11, 11, 10, 10, 10, 10, 10};
static const uint8_t EMB_CRC[5]  = {42, 58, 74, 90, 106};
static uint8_t embCrc5(const uint8_t lc[9]) { uint16_t s = 0; for (int i = 0; i < 9; i++) s += lc[i]; return s % 31; }
static void embEncode(const uint8_t lc[9], uint8_t frag[4][4]) {
  bool d[128] = {false};
  int k = 0;
  for (int r = 0; r < 7; r++) for (int i = 0; i < EMB_LEN[r]; i++) d[r * 16 + i] = bGet(lc, k++);
  uint8_t crc = embCrc5(lc);
  for (int i = 0; i < 5; i++) d[EMB_CRC[i]] = (crc >> (4 - i)) & 1;
  for (int r = 0; r < 7; r++) {                       // Hamming (16,11,4)
    bool *p = d + r * 16;
    p[11] = p[0] ^ p[1] ^ p[2] ^ p[3] ^ p[5] ^ p[7] ^ p[8];
    p[12] = p[1] ^ p[2] ^ p[3] ^ p[4] ^ p[6] ^ p[8] ^ p[9];
    p[13] = p[2] ^ p[3] ^ p[4] ^ p[5] ^ p[7] ^ p[9] ^ p[10];
    p[14] = p[0] ^ p[1] ^ p[2] ^ p[4] ^ p[6] ^ p[7] ^ p[10];
    p[15] = p[0] ^ p[2] ^ p[5] ^ p[6] ^ p[8] ^ p[9] ^ p[10];
  }
  for (int c = 0; c < 16; c++) { bool x = false; for (int r = 0; r < 7; r++) x ^= d[r * 16 + c]; d[112 + c] = x; }
  k = 0;
  for (int c = 0; c < 16; c++) for (int r = 0; r < 8; r++, k++) bSet(frag[k >> 5], k & 31, d[r * 16 + c]);
}
static bool embDecode(const uint8_t frag[4][4], uint8_t lc[9]) {
  bool d[128];
  int k = 0;
  for (int c = 0; c < 16; c++) for (int r = 0; r < 8; r++, k++) d[r * 16 + c] = bGet(frag[k >> 5], k & 31);
  k = 0; memset(lc, 0, 9);
  for (int r = 0; r < 7; r++) for (int i = 0; i < EMB_LEN[r]; i++) bSet(lc, k++, d[r * 16 + i]);
  uint8_t crc = 0;
  for (int i = 0; i < 5; i++) crc = (crc << 1) | (d[EMB_CRC[i]] ? 1 : 0);
  return crc == embCrc5(lc);
}

// ---------------------------------------------------------------- burst voce (n = 0..5 nel superframe A-F)
static const uint8_t AMBE_SILENCE[9] = {0xB9, 0xE8, 0x81, 0x52, 0x61, 0x73, 0x00, 0x2A, 0x6B};
static void silenceBurst(int n, int cc, const uint8_t frag[4][4], uint8_t b[33]) {
  memset(b, 0, 33);
  for (int i = 0; i < 216; i++) bSet(b, i < 108 ? i : i + 48, bGet(AMBE_SILENCE, i % 72));
  if (n == 0) { putMid(b, SYNC_VOICE); return; }
  int lcss = n == 1 ? 1 : (n == 2 || n == 3) ? 3 : n == 4 ? 2 : 0;
  uint16_t e = qr167((uint8_t)((cc << 3) | lcss));
  uint8_t mid[6] = {(uint8_t)(e >> 8), 0, 0, 0, 0, (uint8_t)e};
  if (n <= 4) memcpy(mid + 1, frag[n - 1], 4);
  putMid(b, mid);
}
static void embFragment(const uint8_t b[33], uint8_t f[4]) { for (int i = 0; i < 32; i++) bSet(f, i, bGet(b, 116 + i)); }

// ---------------------------------------------------------------- Talker Alias (nominativo / nome dentro la voce)
struct TalkerAlias {
  uint8_t frag[4][4]; uint8_t got = 0;
  uint8_t raw[4][7]; uint8_t have = 0;
  char text[32] = "";
  void reset() { got = have = 0; text[0] = 0; }
  // da chiamare per ogni burst voce; true quando il testo e' (di nuovo) disponibile
  bool feed(int n, const uint8_t b[33]) {
    if (n < 1 || n > 4) { if (n == 0) got = 0; return false; }
    embFragment(b, frag[n - 1]); got |= 1 << (n - 1);
    if (n != 4 || got != 0x0F) return false;
    got = 0;
    uint8_t lc[9];
    if (!embDecode(frag, lc)) return false;
    int f = (lc[0] & 0x3F) - 4;
    if (f < 0 || f > 3) return false;
    memcpy(raw[f], lc + 2, 7); have |= 1 << f;
    return build();
  }
  bool build() {
    if (!(have & 1)) return false;
    int fmt = raw[0][0] >> 6, len = (raw[0][0] >> 1) & 0x1F, n = 0;
    uint8_t all[28]; int bytes = 0;
    for (int i = 0; i < 4 && (have & (1 << i)); i++) { memcpy(all + i * 7, raw[i], 7); bytes = (i + 1) * 7; }
    if (fmt == 0) {                                   // 7 bit
      for (; n < len && n < 31; n++) {
        int p = 7 + n * 7; if (p + 7 > bytes * 8) break;
        uint8_t c = 0; for (int k = 0; k < 7; k++) c = (c << 1) | bGet(all, p + k);
        text[n] = c;
      }
    } else if (fmt == 3) {                            // UTF-16
      for (; n < len && n < 31 && 2 + n * 2 < bytes; n++) text[n] = all[1 + n * 2] ? '?' : all[2 + n * 2];
    } else {                                          // ISO 8859-1 / UTF-8
      for (; n < len && n < 31 && 1 + n < bytes; n++) text[n] = all[1 + n];
    }
    text[n] = 0;
    for (int i = 0; i < n; i++) if ((uint8_t)text[i] < 32 || (uint8_t)text[i] > 126) { if (!text[i]) break; text[i] = ' '; }
    return text[0] != 0;
  }
};

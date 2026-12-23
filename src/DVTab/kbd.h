// ============================================================================
//  kbd.h  -  DVTab  -  IU1OLR
//  Tastiera fisica M5Stack "Tab5 Keyboard" (I2C G0/G1), facoltativa: serve la
//  libreria M5Unit-KEYBOARD, altrimenti questa parte si esclude da sola.
//  Si puo' collegare anche a Tab5 acceso (ricontrollo ogni 5 s).
//
//  Frecce        spostano il riquadro giallo tra i tasti    INVIO  preme il tasto
//  TAB           pagina / scheda successiva                 ESC    chiude / torna indietro
//  F1 F2 F3      DASHBOARD, ASCOLTATI, TALKGROUP            F4     IMPOSTAZIONI
//  1..9          digita un talkgroup da attivare            PAG SU/GIU'  scorre gli ascoltati
//  R ruota   A rotazione automatica   L lingua
//  Quando c'e' un campo da scrivere (nominativo, password...) si scrive e basta.
// ============================================================================
#pragma once
#if __has_include(<M5UnitUnifiedKEYBOARD.h>) || defined(DV_SIM)
static bool kbOk = false;
static bool kbdPresent() { return kbOk; }
static void kbdKey(uint8_t kc, char ch) {
  if (uiWake()) return;                                  // a display spento il primo tasto lo accende e basta
  if (txWhat) {
    if (kc == 0x2A) uiHandle(B_TXBS); else if (kc == 0x28) uiHandle(B_TXOK); else if (kc == 0x29) uiHandle(B_TXESC);
    else if (ch == ' ') uiHandle(B_TXSPACE);
    else if (ch > 32 && ch < 127) uiHandle(B_TX + ch);
    return;
  }
  if (kpWhat) {
    if (ch >= '0' && ch <= '9') uiHandle(B_KEY + ch - '0');
    else if (ch == '.' || ch == ',') { if (kpWhat == KP_FREQ) uiHandle(B_KDOT); }
    else if ((ch == 'p' || ch == 'P') && (kpWhat == KP_CALLTG || kpWhat == KP_EDITTG)) uiHandle(B_KPRIV);
    else if (kc == 0x2A) uiHandle(B_KBS); else if (kc == 0x28) uiHandle(B_KOK); else if (kc == 0x29) uiHandle(B_KESC);
    return;
  }
  switch (kc) {
    case 0x3A: case 0x3B: case 0x3C: uiHandle(B_PAGE + kc - 0x3A); return;
    case 0x3D: uiHandle(uiMenu >= 0 ? B_CLOSE : B_MENU); return;
    case 0x2B: if (uiMenu >= 0) uiHandle(B_TAB + (uiMenu + 1) % N_TABS); else uiHandle(B_PAGE + (uiPage + 1) % 3); return;
    case 0x29:
      if (focusId) { focusId = 0; uiDirty = true; } else if (uiMenu == 2 && radioHelp) uiHandle(B_HELP); else if (uiMenu >= 0) uiHandle(B_CLOSE); else if (tgEdit) uiHandle(B_TGEDIT); else if (uiPage) uiHandle(B_PAGE);
      return;
    case 0x4F: focusMove(1, 0); return;
    case 0x50: focusMove(-1, 0); return;
    case 0x51: if (uiMenu < 0 && uiPage == 1) uiHandle(B_DN); else focusMove(0, 1); return;
    case 0x52: if (uiMenu < 0 && uiPage == 1) uiHandle(B_UP); else focusMove(0, -1); return;
    case 0x4B: if (uiPage == 1) uiHandle(B_UP); return;
    case 0x4E: if (uiPage == 1) uiHandle(B_DN); return;
    case 0x28: focusEnter(); return;
  }
  if (uiMenu < 0 && ch >= '1' && ch <= '9') { uiHandle(B_TGMAN); uiHandle(B_KEY + ch - '0'); return; }
  switch (ch) {
    case 'r': case 'R': uiHandle(B_ROT90); break;
    case 'a': case 'A': uiHandle(B_AUTOROT); uiNote = cfg.autoRot ? TR("Rotazione automatica", "Automatic rotation") : TR("Rotazione fissa", "Fixed rotation"); break;
    case 'l': case 'L': uiHandle(B_LANG); break;
  }
}
#ifndef DV_SIM
#include <M5UnitUnified.h>
#include <M5UnitUnifiedKEYBOARD.h>
static m5::unit::UnitUnified kbUnits;
static m5::unit::UnitTab5Keyboard kbUnit;
static bool kbAdded = false;
static uint8_t kbLastKey = 0;
static void kbdTry() {
  if (!kbAdded) { Wire.end(); Wire.begin(0, 1, kbUnit.component_config().clock); kbAdded = kbUnits.add(kbUnit, Wire); }   // add() una volta sola: poi si ripete solo begin()
  if (kbAdded && kbUnits.begin()) { kbUnit.writeMode(m5::unit::tab5_keyboard::Mode::HID); kbOk = true; }
}
static void kbdBegin() { kbdTry(); }
static void kbdLoop() {
  static uint32_t t = 0;
  if (!kbOk) { if (millis() - t > 5000 && S.call == CS_IDLE) { t = millis(); kbdTry(); } return; }
  kbUnits.update();
  while (!kbUnit.empty()) {
    const auto evt = kbUnit.oldest();
    if (evt.type == m5::unit::tab5_keyboard::EventType::Hid) {
      uint8_t kc = evt.hid.keycode;
      if (kc && kc != kbLastKey) kbdKey(kc, m5::unit::tab5_keyboard::hidUsageToChar(kc, evt.modifier));
      kbLastKey = kc;
    }
    kbUnit.discard();
  }
}
#endif
#else
static bool kbdPresent() { return false; }
static void kbdBegin() {}
static void kbdLoop() {}
#endif

// ============================================================================
//  input.h  -  DVTab  -  IU1OLR
//  Touch e giroscopio: task dedicato + coda (come YaesuTab), e il giro
//  principale della grafica.
// ============================================================================
#pragma once
struct TEv { uint8_t type; int16_t x, y; };           // 1 tocco, 2 trascinamento, 3 rilascio
static QueueHandle_t tq = nullptr;
static void inputTask(void *) {
  int16_t lx = -1, ly = -1; uint32_t tImu = 0;
  for (;;) {
    M5.update();
    auto d = M5.Touch.getDetail();
    if (d.wasPressed()) { TEv e = {1, (int16_t)d.x, (int16_t)d.y}; xQueueSend(tq, &e, 0); lx = d.x; ly = d.y; }
    else if (d.isPressed() && (d.x != lx || d.y != ly)) { TEv e = {2, (int16_t)d.x, (int16_t)d.y}; xQueueSend(tq, &e, 0); lx = d.x; ly = d.y; }
    if (d.wasReleased()) { TEv e = {3, (int16_t)d.x, (int16_t)d.y}; xQueueSend(tq, &e, 0); lx = ly = -1; }
    if (millis() - tImu > 200) {
      tImu = millis();
      if (M5.Imu.isEnabled()) { float a, b, c; M5.Imu.update(); if (M5.Imu.getAccel(&a, &b, &c)) { imuAx = a; imuAy = b; imuAz = c; imuOk = true; } }
    }
    vTaskDelay(pdMS_TO_TICKS(8));
  }
}
static void uiTouch() {
  static int dragY = -1, dragTop = 0;
  TEv e;
  while (xQueueReceive(tq, &e, 0) == pdTRUE) {
    if (e.type == 1) {
      if (uiWake()) { dragY = -1; continue; }
      if (focusId) { focusId = 0; uiDirty = true; }
      int bi = btnHitIdx(e.x, e.y);
      if (bi >= 0) { int id = ubtn[bi].id; btnFlash(bi); uiHandle(id); dragY = -1; continue; }
      if (uiMenu < 0 && uiPage == 1 && !kpWhat) { dragY = e.y; dragTop = histTop; }
    } else if (e.type == 2 && dragY >= 0) {              // trascinando si scorre l'elenco
      int t = constrain(dragTop + (dragY - e.y) / 40, 0, max(0, S.nHist - histRows));
      if (t != histTop) { histTop = t; uiDirtyMask |= RG_MAIN; }
    } else if (e.type == 3) dragY = -1;
  }
}
static void uiBegin() {
  M5.Display.setRotation(cfg.rot);
  cv.setColorDepth(16); cv.setPsram(true);
  uiLayout();
  cv.createSprite(SCR_W, SCR_H);
}
static void uiStartInput() {
  tq = xQueueCreate(64, sizeof(TEv));
  uiLastTouch = millis();
  xTaskCreatePinnedToCore(inputTask, "input", 4096, nullptr, 4, nullptr, 1);
}
static void uiLoop() {
  static uint32_t tSnap = 0, lastGen = ~0u, lastUs = 0; static int sig = -1; static uint32_t tMain = 0, tTop = 0;
  uiRotationLoop();
  uiTouch();
  uint32_t now = millis();
  if (now - tSnap > 60) {
    tSnap = now; engSnap(S); wifiInfo();
    int g = S.modem | S.net << 4 | S.call << 8 | S.netErr << 12 | (S.cool ? 1 << 16 : 0) | (S.quiet ? 1 << 17 : 0) | (wOk ? 1 << 18 : 0);
    if (g != sig || S.gen != lastGen || usGen != lastUs) { sig = g; lastGen = S.gen; lastUs = usGen; uiDirtyMask |= RG_ALL; }
  }
  uiSleepLoop();
  scanPoll();
  if (uiAsleep) return;                                   // display spento: non si disegna nulla
  if (uiDirty) { uiDirty = false; uiDirtyMask = RG_ALL; }
  if (now - tTop >= 1000) uiDirtyMask |= RG_TOP;           // orologio
  // durata, ping, contatori: una volta al secondo dove servono
  bool dyn = (uiMenu < 0 && uiPage == 0) || uiMenu == 4 || uiMenu == 1 || uiMenu == 2;
  if (dyn && !txWhat && !kpWhat && now - tMain >= 1000) uiDirtyMask |= RG_MAIN;
  static String lastNote; static uint32_t noteAt = 0;     // gli avvisi spariscono dopo 5 s
  if (uiNote != lastNote) { lastNote = uiNote; noteAt = now; }
  else if (uiNote.length() && now - noteAt > 5000) { uiNote = lastNote = ""; uiDirtyMask |= RG_MAIN; }
  uint8_t m = uiDirtyMask; uiDirtyMask = 0;
  if (m & RG_TOP)  { tTop = now; drawTop(); }
  if (m & RG_MAIN) { tMain = now; drawMain(); }
}

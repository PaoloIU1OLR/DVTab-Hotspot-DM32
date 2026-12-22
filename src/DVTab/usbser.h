// ============================================================================
//  usbser.h  -  DVTab  -  IU1OLR   (base USB host di YaesuTab / YaesuAdv)
//  Porta USB-A del Tab5 (host) verso il chip seriale del cavo del DM32:
//  CH340/CH341, CP210x oppure CDC-ACM. 115200 8N1.
//  API:  linkBegin()  linkTick()  linkUp()  linkWrite()  linkRead()
//  I callback riempiono solo rxStream; il resto gira nel task dell'hotspot.
// ============================================================================
#pragma once
#include "usb/usb_host.h"
#include "usb/usb_helpers.h"
#include "freertos/semphr.h"
#include "freertos/stream_buffer.h"

#define LINK_BAUD 115200UL
enum ChipKind : uint8_t { CHIP_NONE = 0, CHIP_CH34X, CHIP_CP210X, CHIP_CDC };
static const char *chipName(int k) { static const char *n[] = {"-", "CH340", "CP210x", "CDC"}; return n[k & 3]; }

static volatile bool uHostReady = false, uClientReady = false;
static usb_host_client_handle_t uClient = nullptr;
static volatile uint8_t uNewQ[8];
static volatile uint8_t uNewH = 0, uNewT = 0;
static volatile bool uGone = false;
static usb_device_handle_t volatile uGoneHdl = nullptr;
static usb_device_handle_t uDev = nullptr;
static uint8_t uChip = CHIP_NONE;
static bool uClaimed = false;
static int  uCurIntf = -1, uCtlIntf = 0;
static uint8_t uEpIn = 0, uEpOut = 0;
static uint16_t uMpsIn = 64;
static usb_transfer_t *uCtrl = nullptr, *uIn = nullptr, *uOut = nullptr;
static SemaphoreHandle_t uCtrlSem, uOutSem, uInStopSem;
static volatile usb_transfer_status_t uCtrlSt, uOutSt;
static volatile bool uInRun = false;
static StreamBufferHandle_t rxStream;
static const char *linkErr = "";                      // ultimo problema ("" = nessuno)

struct USeen { uint16_t vid, pid; uint8_t chip; };    // dispositivi visti (scheda INFO)
static USeen uSeen[6];
static volatile int nSeen = 0;
static void uSeenAdd(uint16_t v, uint16_t p, uint8_t c) {
  for (int i = 0; i < nSeen; i++) if (uSeen[i].vid == v && uSeen[i].pid == p) return;
  if (nSeen < 6) { uSeen[nSeen] = {v, p, c}; nSeen = nSeen + 1; }
}

static void uLibTask(void *) {
  usb_host_config_t c = {};
  c.skip_phy_setup = false;
  c.intr_flags = ESP_INTR_FLAG_LEVEL1;
  if (usb_host_install(&c) != ESP_OK) { linkErr = "USB host"; vTaskDelete(nullptr); return; }
  uHostReady = true;
  while (true) {
    uint32_t f = 0;
    usb_host_lib_handle_events(portMAX_DELAY, &f);
    if (f & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) usb_host_device_free_all();
  }
}
static void uClientCb(const usb_host_client_event_msg_t *m, void *) {
  if (m->event == USB_HOST_CLIENT_EVENT_NEW_DEV) {
    uint8_t nx = (uNewT + 1) % 8;
    if (nx != uNewH) { uNewQ[uNewT] = m->new_dev.address; uNewT = nx; }
  } else if (m->event == USB_HOST_CLIENT_EVENT_DEV_GONE) { uGoneHdl = m->dev_gone.dev_hdl; uGone = true; }
}
static void uClientTask(void *) {
  while (!uHostReady) vTaskDelay(pdMS_TO_TICKS(10));
  usb_host_client_config_t c = {};
  c.is_synchronous = false;
  c.max_num_event_msg = 8;
  c.async.client_event_callback = uClientCb;
  c.async.callback_arg = nullptr;
  if (usb_host_client_register(&c, &uClient) != ESP_OK) { linkErr = "USB client"; vTaskDelete(nullptr); return; }
  uClientReady = true;
  while (true) usb_host_client_handle_events(uClient, portMAX_DELAY);
}
static void uCtrlCb(usb_transfer_t *t) { uCtrlSt = t->status; xSemaphoreGive(uCtrlSem); }
static void uOutCb(usb_transfer_t *t)  { uOutSt = t->status;  xSemaphoreGive(uOutSem); }
static void uInCb(usb_transfer_t *t) {
  if (t->status == USB_TRANSFER_STATUS_COMPLETED && t->actual_num_bytes > 0)
    xStreamBufferSend(rxStream, t->data_buffer, t->actual_num_bytes, 0);
  if (uInRun && t->status == USB_TRANSFER_STATUS_COMPLETED && usb_host_transfer_submit(t) == ESP_OK) return;
  uInRun = false;
  xSemaphoreGive(uInStopSem);
}

static bool uControl(uint8_t type, uint8_t req, uint16_t value, uint16_t index, const uint8_t *data = nullptr, uint16_t len = 0) {
  usb_setup_packet_t *s = (usb_setup_packet_t *)uCtrl->data_buffer;
  s->bmRequestType = type; s->bRequest = req; s->wValue = value; s->wIndex = index; s->wLength = len;
  if (len && data && !(type & 0x80)) memcpy(uCtrl->data_buffer + sizeof(usb_setup_packet_t), data, len);
  uCtrl->num_bytes = sizeof(usb_setup_packet_t) + len;
  uCtrl->device_handle = uDev;
  uCtrl->bEndpointAddress = 0;
  uCtrl->callback = uCtrlCb;
  uCtrl->context = nullptr;
  uCtrl->timeout_ms = 1000;
  xSemaphoreTake(uCtrlSem, 0);
  if (usb_host_transfer_submit_control(uClient, uCtrl) != ESP_OK) return false;
  if (xSemaphoreTake(uCtrlSem, pdMS_TO_TICKS(1500)) != pdTRUE) return false;
  return uCtrlSt == USB_TRANSFER_STATUS_COMPLETED;
}
static bool uConfigure() {                            // 115200 8N1, DTR e RTS attivi come su un PC
  uint32_t b = LINK_BAUD;
  uint8_t bb[7] = {(uint8_t)b, (uint8_t)(b >> 8), (uint8_t)(b >> 16), (uint8_t)(b >> 24), 0, 0, 8};
  bool ok = true;
  switch (uChip) {
    case CHIP_CH34X:
      uControl(0xC0, 0x5F, 0, 0, nullptr, 2);         // lettura versione (facoltativa)
      ok &= uControl(0x40, 0xA1, 0, 0);               // avvio seriale
      ok &= uControl(0x40, 0x9A, 0x1312, 0xCC83);     // divisore per 115200
      ok &= uControl(0x40, 0x9A, 0x2518, 0x00C3);     // TX + RX accesi, 8 bit, nessuna parita', 1 stop
      ok &= uControl(0x40, 0xA4, 0xFF9F, 0);          // DTR + RTS (negati)
      return ok;
    case CHIP_CP210X:
      ok &= uControl(0x41, 0x00, 0x0001, uCurIntf);
      ok &= uControl(0x41, 0x1E, 0, uCurIntf, bb, 4);
      ok &= uControl(0x41, 0x03, 0x0800, uCurIntf);
      ok &= uControl(0x41, 0x07, 0x0303, uCurIntf);
      return ok;
    default:
      ok &= uControl(0x21, 0x20, 0, uCtlIntf, bb, 7);
      uControl(0x21, 0x22, 0x0003, uCtlIntf);         // non tutti i chip CDC la accettano
      return ok;
  }
}
static bool linkUp() { return uClaimed; }
static void uCloseDevice() {
  if (uInRun) {
    uInRun = false;
    usb_host_endpoint_halt(uDev, uEpIn);
    usb_host_endpoint_flush(uDev, uEpIn);
    xSemaphoreTake(uInStopSem, pdMS_TO_TICKS(500));
    usb_host_endpoint_clear(uDev, uEpIn);
  }
  if (uClaimed) usb_host_interface_release(uClient, uDev, uCurIntf);
  uClaimed = false; uCurIntf = -1;
  if (uDev) usb_host_device_close(uClient, uDev);
  uDev = nullptr; uChip = CHIP_NONE;
}
// cerca un'interfaccia con due endpoint bulk (IN + OUT)
static bool uFindBulk(const usb_config_desc_t *cd) {
  for (int n = 0; n < cd->bNumInterfaces; n++) {
    int off = 0;
    const usb_intf_desc_t *id = usb_parse_interface_descriptor(cd, n, 0, &off);
    if (!id) continue;
    if (id->bInterfaceClass == 0x02) uCtlIntf = n;
    uint8_t in = 0, out = 0; uint16_t mps = 64;
    for (int i = 0; i < id->bNumEndpoints; i++) {
      int eoff = off;
      const usb_ep_desc_t *ep = usb_parse_endpoint_descriptor_by_index(id, i, cd->wTotalLength, &eoff);
      if (!ep || (ep->bmAttributes & 0x03) != USB_BM_ATTRIBUTES_XFER_BULK) continue;
      if (ep->bEndpointAddress & 0x80) { in = ep->bEndpointAddress; mps = ep->wMaxPacketSize & 0x7FF; } else out = ep->bEndpointAddress;
    }
    if (in && out) { uCurIntf = n; uEpIn = in; uEpOut = out; uMpsIn = mps; return true; }
  }
  return false;
}
static void uOpenDevice(uint8_t addr) {
  if (uDev) return;
  usb_device_handle_t h;
  if (usb_host_device_open(uClient, addr, &h) != ESP_OK) return;
  const usb_device_desc_t *dd; const usb_config_desc_t *cd;
  uint8_t chip = CHIP_NONE;
  if (usb_host_get_device_descriptor(h, &dd) == ESP_OK && usb_host_get_active_config_descriptor(h, &cd) == ESP_OK) {
    if (dd->idVendor == 0x1A86 && (dd->idProduct == 0x7523 || dd->idProduct == 0x5523 || dd->idProduct == 0x7522)) chip = CHIP_CH34X;
    else if (dd->idVendor == 0x10C4) chip = CHIP_CP210X;
    else for (int n = 0; n < cd->bNumInterfaces; n++) {
      int off = 0;
      const usb_intf_desc_t *id = usb_parse_interface_descriptor(cd, n, 0, &off);
      if (id && id->bInterfaceClass == 0x0A) chip = CHIP_CDC;
    }
    uSeenAdd(dd->idVendor, dd->idProduct, chip);
  }
  if (chip == CHIP_NONE || !uFindBulk(cd)) { usb_host_device_close(uClient, h); if (chip == CHIP_NONE) linkErr = "chip?"; return; }
  uDev = h; uChip = chip;
  if (usb_host_interface_claim(uClient, uDev, uCurIntf, 0) != ESP_OK) { linkErr = "claim"; uCurIntf = -1; uCloseDevice(); return; }
  uClaimed = true;
  linkErr = uConfigure() ? "" : "seriale";
  xStreamBufferReset(rxStream);
  xSemaphoreTake(uInStopSem, 0);
  uIn->device_handle = uDev; uIn->bEndpointAddress = uEpIn; uIn->callback = uInCb; uIn->context = nullptr;
  uIn->num_bytes = uMpsIn; uIn->timeout_ms = 0;
  uInRun = true;
  if (usb_host_transfer_submit(uIn) != ESP_OK) { uInRun = false; linkErr = "RX"; }
}
static void linkTick() {
  if (uGone) { uGone = false; if (uDev && uGoneHdl == uDev) uCloseDevice(); }
  while (uNewH != uNewT) { uint8_t a = uNewQ[uNewH]; uNewH = (uNewH + 1) % 8; uOpenDevice(a); }
}
static bool linkWrite(const uint8_t *p, int n) {
  if (!uClaimed || n <= 0 || n > 64) return false;
  memcpy(uOut->data_buffer, p, n);
  uOut->num_bytes = n; uOut->device_handle = uDev; uOut->bEndpointAddress = uEpOut;
  uOut->callback = uOutCb; uOut->context = nullptr; uOut->timeout_ms = 1000;
  xSemaphoreTake(uOutSem, 0);
  if (usb_host_transfer_submit(uOut) != ESP_OK) return false;
  if (xSemaphoreTake(uOutSem, pdMS_TO_TICKS(300)) != pdTRUE) return false;
  return uOutSt == USB_TRANSFER_STATUS_COMPLETED;
}
static int linkRead(uint8_t *p, int max) { return (int)xStreamBufferReceive(rxStream, p, max, 0); }
static bool linkBegin() {
  uCtrlSem = xSemaphoreCreateBinary(); uOutSem = xSemaphoreCreateBinary(); uInStopSem = xSemaphoreCreateBinary();
  rxStream = xStreamBufferCreate(4096, 1);
  xTaskCreatePinnedToCore(uLibTask, "usbLib", 4096, nullptr, 6, nullptr, 0);
  xTaskCreatePinnedToCore(uClientTask, "usbCli", 4096, nullptr, 6, nullptr, 0);
  uint32_t t0 = millis();
  while (!uClientReady && millis() - t0 < 3000) delay(10);
  if (!uClientReady) return false;
  return usb_host_transfer_alloc(64 + sizeof(usb_setup_packet_t), 0, &uCtrl) == ESP_OK &&
         usb_host_transfer_alloc(512, 0, &uIn) == ESP_OK && usb_host_transfer_alloc(64, 0, &uOut) == ESP_OK;
}

# DVTab - DMR hotspot for M5Stack Tab5 + Baofeng DM-32

![DVTab](docs/cover.png)

🇮🇹 [Leggi in italiano](README.it.md)

**DVTab** turns an M5Stack **Tab5** into a DMR hotspot with a touch dashboard. The Tab5 does the
job of a Raspberry Pi running Pi-Star, and a **Baofeng DM-32** running the
[WaveX](https://github.com/uv32-wavex/wavex-dm32) firmware, connected with its USB cable, does the
job of the MMDVM board.

by **IU1OLR** - YouTube [@iu1olr](https://youtube.com/@iu1olr)

> ### ⚠️ BETA - testers wanted
> Tested on real hardware: Tab5 screen, touch and WiFi, BrandMeister login and last heard, DM-32
> recognised over USB. **Not yet tested: transmitting and receiving over the air with the DM-32.** That part
> has been checked on a PC simulation only, with WaveX's own hotspot code.
> Please send reports (working or not!) to **iu1oscarlimaradio@gmail.com** or open an
> [issue](https://github.com/PaoloIU1OLR/DVTab-Hotspot-DM32/issues), with a photo of **SETUP > INFO**.

![Dashboard](docs/dashboard.png)

*Screenshots come from the simulator; the callsigns, names and IDs of the stations heard are invented.*

## What you need

- M5Stack **Tab5** and a WiFi network
- **Baofeng DM-32** with WaveX, and its USB cable (to the Tab5 **USB-A** port)
- A DMR ID and a BrandMeister account with a *Hotspot Security* password
- **A second DMR radio to talk**: the DM-32 is busy being the modem

DMR only, simplex, slot 2: this is what WaveX provides over the cable.

## Features

- **Dashboard**: large callsign, name, city and country, talkgroup, duration, loss; network, radio,
  frequency and WiFi status; 8 quick talkgroups; last heard list
- Callsigns from radioid.net and from the Talker Alias
- Landscape and portrait with automatic rotation, Italian / English
- Optional Tab5 Keyboard: arrows + ENTER, ESC, TAB, F1-F4, digits = type a talkgroup
- Display standby and a daily **rest time**: display off, radio silent, network off if you like

**Protections for the radio**: transmit is **off** until you turn it on, a transmit limit over the
last 10 minutes (50% by default) followed by a pause, and only your own DMR ID is accepted from RF.

| | |
|---|---|
| ![Talkgroups](docs/talkgroups.png) | ![Last heard](docs/last_heard.png) |
| ![Hotspot setup](docs/setup_hotspot.png) | ![Radio setup](docs/setup_radio.png) |
| ![Screen and rest time](docs/setup_rest_time.png) | <img src="docs/dashboard_portrait.png" width="260" alt="Portrait dashboard"> |

## Install

Easiest way: the [IU1OLR web flasher](https://paoloiu1olr.github.io/iu1olr-firmware/).

| File in [`bin/`](bin) | Use |
|---|---|
| `DVTab_v0.1.2.bin` | app only - install with **M5Launcher** from the SD card |
| `DVTab_v0.1.2_merged.bin` | full image - write at address **0x0** (web flasher / esptool) |

## First start

1. BrandMeister SelfCare: set a password in *Hotspot Security*.
2. **SETUP > WIFI**: connect to your network.
3. **SETUP > HOTSPOT**: callsign, DMR ID, suffix and password. Use a different suffix for each
   hotspot running on the same ID. The NETWORK card must turn green.
4. DM-32, cable unplugged: antenna connected, radio on, then
   - `Settings > Channel > TX power = Low`
   - `Settings > Lock & power`: *Auto off* and *Sleep timer* off
   - `Settings > Scan & more > Cable = Hotspot`

   Only **then** plug the cable into the Tab5.
5. **SETUP > RADIO**: frequency and colour code are set here, not on the DM-32. When the RADIO card
   is green, turn **Transmit** on. **HOW TO TRANSMIT** on the same page shows every step.
6. Second radio: same frequency and colour code, slot 2.

![How to transmit](docs/how_to_transmit.png)

The configuration is also saved on the SD card in `/dvtab.txt`. **It contains your WiFi and
BrandMeister passwords in plain text.** [`dvtab_example.txt`](dvtab_example.txt) shows the format.

## Changes

- **v0.1.2** - "How to transmit" page with the steps on the DM-32, the Tab5 and the second radio. Dashboard
  cards open the matching setup page. Warning for frequencies that are not amateur bands everywhere.
- **v0.1.1** - BrandMeister refused the hotspot configuration ("Setup rejected"): fixed. On-screen
  keyboard: added the missing symbols. WiFi search: automatic retry and clear messages.
- **v0.1** - first version

## Build

Sources in [`src/DVTab`](src/DVTab). Arduino IDE, board **M5Tab5** (M5Stack core 3.3.x), PSRAM
**Enabled**, partition **Huge APP (3MB No OTA/1MB SPIFFS)**, USB Mode **Hardware CDC and JTAG**.
Libraries: M5Unified, M5GFX and, for the keyboard, M5Unit-KEYBOARD.

## Credits and notes

- Protocol references: the MMDVM projects by Jonathan Naylor G4KLX, and WaveX. No code was copied from them.
- Large callsign font: Poppins (SIL Open Font License 1.1).
- For licensed radio amateurs only: follow your country's rules on unattended stations.
- Not affiliated with Baofeng, WaveX, BrandMeister, Pi-Star or M5Stack.

## License

Non-commercial use only: [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0/)
with additional conditions - see [LICENSE](LICENSE).

If you like the project, a donation is welcome: [paypal.me/PaoloRendano](https://paypal.me/PaoloRendano)

73 de IU1OLR

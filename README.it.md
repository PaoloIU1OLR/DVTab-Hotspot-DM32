# DVTab - hotspot DMR per M5Stack Tab5 + Baofeng DM-32

![DVTab](docs/cover.png)

🇬🇧 [Read in English](README.md)

**DVTab** trasforma un M5Stack **Tab5** in un hotspot DMR con dashboard touch. Il Tab5 fa la parte del
Raspberry con Pi-Star; un **Baofeng DM-32** con firmware
[WaveX](https://github.com/uv32-wavex/wavex-dm32), collegato col suo cavo USB, fa quella della scheda MMDVM.

di **IU1OLR** - YouTube [@iu1olr](https://youtube.com/@iu1olr)

> ### ⚠️ BETA - si cercano collaudatori
> Provati su hardware vero: schermo, touch e WiFi del Tab5, accesso a BrandMeister e ultimi ascoltati,
> riconoscimento del DM-32 via USB. **Ancora da provare: trasmissione e ricezione in aria con il DM-32**, finora
> verificate solo in simulazione su PC con il codice hotspot di WaveX. Segnalazioni (anche se funziona!) a
> **iu1oscarlimaradio@gmail.com** o nelle
> [issue](https://github.com/PaoloIU1OLR/DVTab-Hotspot-DM32/issues), con una foto di **IMPOST. > INFO**.

![Dashboard](docs/dashboard.png)

*Schermate dal simulatore, in inglese; nominativi, nomi e ID delle stazioni ascoltate sono inventati.*

## Cosa serve

- M5Stack **Tab5** e una rete WiFi
- **Baofeng DM-32** con WaveX e il suo cavo USB (alla porta **USB-A** del Tab5)
- Un DMR ID e un account BrandMeister con password *Hotspot Security*
- **Una seconda radio DMR per parlare**: il DM-32 e' occupato a fare da modem

Solo DMR, simplex, slot 2: e' quello che WaveX offre sul cavo.

## Installazione

Il modo piu' semplice e' il [web flasher IU1OLR](https://paoloiu1olr.github.io/iu1olr-firmware/).
In alternativa, dalla cartella [`bin/`](bin): `DVTab_v0.1.2.bin` con **M5Launcher** dalla SD, oppure
`DVTab_v0.1.2_merged.bin` all'indirizzo **0x0** con esptool.

## Prima accensione

1. BrandMeister, SelfCare: imposta una password in *Hotspot Security*.
2. **IMPOST. > WIFI**: collega la tua rete.
3. **IMPOST. > HOTSPOT**: nominativo, DMR ID, suffisso e password. Il suffisso deve essere diverso per
   ogni hotspot acceso con lo stesso ID. La scheda RETE deve diventare verde.
4. DM-32, cavo staccato: antenna collegata, radio accesa, poi
   - `Settings > Channel > TX power = Low`
   - `Settings > Lock & power`: *Auto off* e *Sleep timer* spenti
   - `Settings > Scan & more > Cable = Hotspot`

   **Solo dopo** collega il cavo al Tab5.
5. **IMPOST. > RADIO**: frequenza e colour code si scelgono qui, non sul DM-32. Quando la scheda RADIO
   e' verde, accendi la **Trasmissione**. **COME TRASMETTERE**, nella stessa pagina, mostra tutti i passi.
6. Seconda radio: stessa frequenza, stesso colour code, slot 2.

La configurazione viene salvata anche sulla SD in `/dvtab.txt`: **contiene in chiaro le password WiFi e
BrandMeister**.

## Protezioni della radio

Trasmissione **spenta** finche' non la accendi, limite di trasmissione negli ultimi 10 minuti (50% di
serie) seguito da una pausa, dalla radio passa solo il tuo DMR ID, fascia oraria di riposo con display
spento e radio muta. La fascia di riposo non spegne il DM-32, che resta acceso e in ascolto.

## Novita'

- **v0.1.2** - pagina "Come trasmettere" con i passi su DM-32, Tab5 e seconda radio. Le schede della
  dashboard aprono la pagina giusta. Avviso per le frequenze non assegnate ai radioamatori in Italia.
- **v0.1.1** - BrandMeister rifiutava la configurazione dell'hotspot ("Dati rifiutati"): corretto. Tastiera a
  schermo: aggiunti i simboli mancanti. Ricerca WiFi: riprova da sola e spiega se non trova nulla.
- **v0.1** - prima versione

## Compilazione

Sorgenti in [`src/DVTab`](src/DVTab). Arduino IDE, scheda **M5Tab5** (core M5Stack 3.3.x), PSRAM
**Enabled**, partizione **Huge APP (3MB No OTA/1MB SPIFFS)**, USB Mode **Hardware CDC and JTAG**.
Librerie: M5Unified, M5GFX e, per la tastiera, M5Unit-KEYBOARD.

Riferimenti per i protocolli: i progetti MMDVM di Jonathan Naylor G4KLX e WaveX; nessun codice copiato.
Solo per radioamatori, nel rispetto delle norme sulle stazioni non presidiate. Progetto non affiliato a
Baofeng, WaveX, BrandMeister, Pi-Star o M5Stack.

## Licenza

Solo uso non commerciale: [PolyForm Noncommercial 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0/)
con condizioni aggiuntive, vedi [LICENSE](LICENSE).

73 de IU1OLR

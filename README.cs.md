# Meshcore Updater pro ESP32

[English documentation](README.md)

Samostatný updater pro zařízení s čipem nRF52 a bootloaderem Nordic Legacy DFU. Běží na ESP32, přes Wi-Fi zpřístupňuje webové rozhraní a přes Bluetooth LE přenáší firmware do vybraného zařízení. Ve webu lze nahrávat ZIPy, ukládat cíle a sledovat průběh aktualizace.

Projekt vychází z původního updateru pro XIAO nRF52. [Původní repozitář](https://github.com/recrof/xiao_nrf52_updater)

## Snímky webového rozhraní

| Updater | Targets |
| --- | --- |
| [![Průběh aktualizace, signál cíle a záznam relace](img/screenshots/updater.png)](img/screenshots/updater.png) | [![Uložené cíle a nastavení BLE](img/screenshots/targets.png)](img/screenshots/targets.png) |

| Firmware | Settings |
| --- | --- |
| [![Uložené balíčky firmwaru a využití úložiště](img/screenshots/firmware.png)](img/screenshots/firmware.png) | [![Uložené sítě Wi-Fi a přidání nové sítě](img/screenshots/settings.png)](img/screenshots/settings.png) |

## Desky a sestavení

| Deska updateru | Profil PlatformIO |
| --- | --- |
| ESP32-WROVER s alespoň 4 MB flash | `esp32_wrover` (výchozí) |
| AI-Thinker ESP32-CAM s alespoň 4 MB flash | `esp32_cam` |
| ESP32-S3 N16R8 s 16 MB flash a 8 MB PSRAM | `esp32_s3_n16r8` |

Pro ESP32-S3 použij binárku sestavenou profilem `esp32_s3_n16r8`. Sestavení tohoto profilu bylo ověřeno. Start a BLE aktualizace na fyzické desce zatím čekají na ověření. Updater ukládá ZIPy do interní flash a obejde se bez kamery, microSD i PSRAM. [ESP32-S3 N16R8 s konektorem OV5640](https://dratek.cz/arduino-platforma/232701-vyvojova-deska-esp32-s3-s-konektorem-pro-kameru-ov5640-wifi-bluetooth.html?cv=)

V kořeni projektu spusť příkazy PlatformIO. U ESP32-S3 připoj kabel do USB-C označeného **UART**. `COMx` nahraď portem desky z výpisu `pio device list`.

```sh
pio device list
pio run -e esp32_s3_n16r8
pio run -e esp32_s3_n16r8 -t upload --upload-port COMx
pio device monitor -e esp32_s3_n16r8 --port COMx
```

Pro ostatní desky dosaď příslušný profil z tabulky. Aplikační binárka je v `.pio/build/<profil>/firmware.bin` vedle bootloaderu a tabulky oddílů. Příkaz `-t upload` nahraje potřebné soubory na adresy daného čipu. Před nahráváním zavři sériový monitor. Pokud nahrávání nezačne, může být nutné při jeho zahájení podržet tlačítko **BOOT**.

**Nahrání updateru přepíše aplikaci a tabulku oddílů na ESP32.** Pokud jsou na desce uložená data nebo firmware, které chceš zachovat, nejdřív je zazálohuj.

### Volitelný displej pro ESP32-CAM

Profil `esp32_cam` podporuje displej SSD1306 128 × 64 přes I²C. Při vypnutém napájení připoj VCC na 3V3, GND na GND, SDA na GPIO13 a SCL na GPIO14. Použij modul s logikou 3,3 V a nech tyto piny volné pro displej. Firmware hledá adresy `0x3C` a `0x3D`. Displej zobrazuje název Wi-Fi a IP adresu updateru.

## První aktualizace

1. Po restartu otevři sériový monitor na 115200 baudů. Připoj se k Wi-Fi `NRF-Updater-xxxxxx` s heslem `meshcore` a otevři `http://192.168.4.1`. Tato síť je určená pro místní přístup k updateru.
2. Na prázdné desce ve webu zvol **Initialize Storage** a potvrď vytvoření LittleFS.
3. V **Target Configuration** nastav `ble_name` nebo `ble_mac` a konfiguraci ulož. Výslovný výběr cíle je podmínkou spuštění aktualizace.
4. Na kartě **Firmware** nahraj ZIP pro Nordic Legacy DFU. Na kartě **Updater** ho vyber v **Stored bundle**, stiskni **Start Update** a potvrď název souboru.
5. Počkej na výsledek ve webu a ověř, že cílové zařízení po restartu běží s požadovanou verzí. Během přenosu nech obě zařízení napájená.

## Konfigurace cíle

V `CONFIG.TXT` se zapisuje jeden parametr `klíč=hodnota` na řádek. Znaky `#` a `;` na začátku řádku označují komentář. Pro vynechané klíče se použijí výchozí hodnoty.

| Parametr | Význam |
| --- | --- |
| `ble_name` | Část názvu vysílaného přes BLE. Výraz `RAK4631 \| 4631_DFU` vyhledá zařízení pod názvem aplikace i bootloaderu. |
| `ble_mac` | Pevná adresa ve formátu `AA:BB:CC:DD:EE:FF`. Při vyhledávání DFU se použije, pokud je `ble_name` prázdné. Vyhledávání přijímá také MAC+1, kterou používají některé bootloadery Nordic. |
| `prn` | Počet zápisů mezi potvrzeními příjmu. Výchozí hodnota je 8. |
| `high_mtu` | Výchozí 0 ponechá MTU 23, tedy 20 B dat na zápis. Hodnota 1 požádá o MTU 247. |
| `retries` | Maximální počet pokusů o DFU po nalezení cíle. |
| `retry_cooldown`, `wedge_cooldown` | Pauzy mezi pokusy v sekundách. Delší pauza se používá při selhání po navázání spojení. |
| `min_rssi` | Mez síly signálu v dBm při vyhledávání. Hodnota −127 tento filtr vypne. |
| `tx_power` | Vysílací výkon BLE v dBm. Firmware nastavuje podporované úrovně od −12 do +9 dBm. |
| `scan_timeout`, `scan_debug` | Časový limit vyhledávání v sekundách (0 znamená bez limitu) a podrobné záznamy odmítnutých zařízení (1 zapne). |

Karta **Targets** umožňuje uložit až 25 pojmenovaných profilů s kompletní konfigurací cíle. **Save Target** profil uloží a aktivuje. Mezi uloženými cíli lze přepínat na kartě **Updater**. Nastavení cíle a uložené ZIPy jsou v LittleFS.

**Target Signal** po uložení `ble_mac` ukazuje RSSI, zjištěnou adresu a historii za poslední dvě minuty. Sleduje i MAC+1 a měření pozastaví během aktualizace nebo nahrávání ZIPu.

## Balíčky firmwaru a log

| Sekce v `manifest.json` | Podpora |
| --- | --- |
| `application` | Aplikace |
| `bootloader` | Bootloader |
| `softdevice` | SoftDevice |
| `softdevice_bootloader` | SoftDevice a bootloader v jednom balíčku |
| `softdevice_bootloader_application` | Nepodporováno |

Updater přijímá Nordic **Legacy DFU** ZIPy s jedinou podporovanou sekcí manifestu. Položky musejí být uložené metodou STORE bez komprese, šifrování a datových deskriptorů. Balíček obsahuje `manifest.json` a odkazované soubory `.bin` a `.dat`. Pro Secure DFU je potřeba jiný klient. Binárka samotného ESP32 updateru patří do PlatformIO.

LittleFS má vyhrazeno 1984 KiB před započtením režie. Lze uložit až 16 ZIPů podle volného místa, každý nejvýše 1 MiB. Při výměně ZIPu se stejným názvem musí dočasně zbývat místo pro obě kopie. Web při nahrávání ověřuje manifest a kontrolní součty. Používej balíčky z důvěryhodného zdroje.

Web ukazuje průběh přenosu a odhad zbývajícího času. Log lze stáhnout z webu jako `LOG.TXT` a sledovat v sériovém monitoru. Časové údaje jsou relativní k zahájení aktualizace a při opakovaném pokusu pokračují. Log se obměňuje přibližně po 64 KiB.

## Připojení k vlastní Wi-Fi

V **Settings → Wi-Fi** zadej SSID a heslo a vyber **Save Network**. Uložit lze až osm sítí v pásmu 2,4 GHz. Updater zkouší sítě v pořadí zobrazených priorit. Šipkami lze pořadí změnit a tlačítkem **Connect** se připojit ihned. Přístupový bod updateru zůstává dostupný i při připojení k routeru.

Sítě se ukládají do paměti NVS a zůstávají uložené po inicializaci LittleFS. Web používá HTTP a nemá samostatné přihlášení. Přistupuj k němu z důvěryhodné místní sítě a nevystavuj ho přímo na internet.

## Související dokumentace

- [Nordic nRF5 SDK Legacy DFU](https://infocenter.nordicsemi.com/topic/sdk_nrf5_v17.1.0/lib_bootloader_dfu_keys.html)
- [Nordic Android DFU Library](https://github.com/NordicSemiconductor/Android-DFU-Library)

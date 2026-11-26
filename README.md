# Meshcore Updater for ESP32

[Česká dokumentace](README.cs.md)

A standalone BLE DFU client running on **ESP32-WROVER, ESP32-CAM, or ESP32-S3 N16R8** that flashes Nordic
Legacy DFU firmware bundles to other nRF52 devices over Bluetooth. Upload ZIPs,
configure the target and start updates through the Wi-Fi web interface.
ESP32 is the only supported updater platform; nRF52 devices remain supported
as update targets.

Based on the original [XIAO nRF52 updater](https://github.com/recrof/xiao_nrf52_updater).

## Screenshots

| Updater | Targets |
| --- | --- |
| [![Update progress, target signal, and session log](img/screenshots/updater.png)](img/screenshots/updater.png) | [![Saved targets and BLE configuration](img/screenshots/targets.png)](img/screenshots/targets.png) |

| Firmware | Settings |
| --- | --- |
| [![Stored firmware bundles and flash usage](img/screenshots/firmware.png)](img/screenshots/firmware.png) | [![Saved Wi-Fi networks and network setup](img/screenshots/settings.png)](img/screenshots/settings.png) |

## Firmware Version

The web header shows the running updater firmware version on every page.
The same value is available as `version` in `/api/status`.
Before a release, update `UPDATER_VERSION` in `src/version.h` using
`MAJOR.MINOR.PATCH`: major for incompatible changes, minor for new features,
and patch for fixes. Rebuild and flash the firmware to deploy the new version.

## What's in the box

| Component | Role |
|---|---|
| **Wi-Fi web interface** | Upload and select bundles, manage saved targets and Wi-Fi networks, and monitor progress. |
| **LittleFS** | Internal flash storage for firmware ZIPs, target profiles, configuration and logs. |
| **`CONFIG.TXT`** | `key=value` config (BLE name filter, optional fixed BLE MAC target, PRN, MTU, retries, min RSSI, retry cooldown). |
| **`LOG.TXT`** | Current update log, also available through the web interface and Serial. |
| **BLE central** | NimBLE-Arduino; scans by advertised name or fixed BLE MAC target, with Legacy DFU UUID fallback. |
| **DFU client** | Implements the Nordic Legacy DFU protocol (mirrors the Android `LegacyDfuImpl.java`), including the buttonless trigger for app-mode targets. |

## CONFIG.TXT

`key=value` per line, `#` or `;` start a comment, Missing keys use defaults.

```ini
# Substring filter for advertised BLE name.
# When set, name matching has priority over ble_mac.
# Multiple names can be OR'd with '|', useful when an app and its bootloader
# advertise under different names, like oltaco's OTAFIX bootloader does.
ble_name=RAK4631 | 4631_DFU

# Optional fixed BLE MAC target.
# Used only when ble_name is empty.
# Format: AA:BB:CC:DD:EE:FF
# The scanner accepts the configured MAC or MAC+1, which matches Nordic's
# common bootloader address convention after buttonless DFU.
# Leave empty to use the original UUID fallback behavior.
ble_mac=

# Packet Receipt Notification cadence (writes per ACK from the peer).
# Recommended default: 8. Higher values may overflow the peer's RX queue.
prn=8

# Keep MTU 23 (20 B payload) for bootloader compatibility.
# Set to 1 to request MTU 247 only after testing with the target.
high_mtu=0

# Number of DFU attempts before giving up.
retries=3

# Seconds to wait between failed attempts. The bootloader needs time to
# settle after a reset before it'll accept another START_DFU.
retry_cooldown=5

# Seconds to wait after a *post-connect* failure (response timeout,
# protocol error, link drop mid-stream). SDK 11-era bootloaders (stock
# Adafruit / RAK4631) that wedge mid-DFU only unstick when their internal
# inactivity watchdog fires — usually 60-120 s. Pre-connect failures still
# use the short retry_cooldown above.
wedge_cooldown=60

# Minimum RSSI (dBm, negative). Ads weaker than this are rejected during
# scan. -127 = no minimum. Useful on a drone to refuse flashing when
# the signal isn't strong enough to reliably stream.
min_rssi=-60

# BLE TX power mapped to supported ESP32 levels from -12 to +9 dBm.
# Default +9 is the maximum.
tx_power=9

# Scan timeout in seconds. 0 = scan forever (the default; intended for
# drone use where the target may take minutes to come into range).
# Non-zero caps the wait; on expiry the sequence gives up without
# consuming any DFU retry slot.
scan_timeout=0

# When set, every rejected advertisement is logged with reason + MAC.
# Useful for diagnosing "my target isn't being picked up". Off in the field.
scan_debug=0
```

Notes:

- A configured `ble_name` switches the scanner from UUID matching to **name-substring** matching. Most Nordic app-mode firmwares expose the Legacy DFU service in their GATT database but do not advertise the UUID; matching on the device name is often the only way to find them before connecting.
- If `ble_name` is empty and `ble_mac` is configured, the scanner uses **strict MAC matching** instead. Only the configured BLE MAC address or MAC+1 is accepted. This is useful when the target name is unknown, missing, shortened, or changes between app mode and bootloader mode.
- If both `ble_name` and `ble_mac` are empty, the original fallback behavior is used: only peers that explicitly advertise the Legacy DFU service UUID are considered, which is typical of bootloader-mode targets.
- `ble_name` accepts multiple substrings joined by `|`. Example: `RAK4631 | 4631_DFU` matches the RAK app *and* its bootloader, which advertise under different names.
- **MAC+1 fallback after buttonless**: after we send the buttonless trigger, the next scan automatically also accepts the same MAC or MAC+1 (Nordic's bootloader convention). This works both for the existing buttonless flow and for the optional `ble_mac` target mode.

`retries` only counts post-scan DFU attempts. Scan failures (with `scan_timeout=0`, impossible) and buttonless triggers don't consume retries.
Repeated buttonless transitions are bounded separately. If the peer does not
disconnect after a buttonless command, the attempt fails and uses the normal
DFU retry and cooldown limits.

## Firmware library

Upload Nordic DFU ZIPs and delete stored bundles in the **Firmware** tab
(`/firmware`). The **Updater** tab keeps the stored-bundle selector and
**Start Update** button; it does not contain upload or delete controls.
Update status and transfer progress are shown in **Updater**. During transfer,
an estimated remaining transfer time appears below the progress bar after at
least three seconds and 1% progress. It uses the current attempt's average
throughput, resets on retry and is hidden when offline or no estimate is available.
Validation, activation and target reboot time are not included.
The status API exposes `eta_seconds` as a number, or `null` when unavailable.
**Firmware** shows
a storage usage meter with the used percentage, used/free capacity and total
storage size, plus physical flash size. Unavailable storage is not shown as empty.
Firmware management is locked while an update is running or storage is unavailable.

## Saved targets

The **Targets** tab (`/targets`) manages up to **25 named target profiles**.
The **Updater** tab keeps a target selector for switching before an update.
Each profile contains
the complete `CONFIG.TXT`, including the BLE name/MAC and all DFU parameters.
Names must be unique and contain 1-64 UTF-8 bytes. Configurations are limited to
4096 bytes and 78 bytes per line, as for the active configuration.

- Enter a target name and choose **Save Target** to store and activate the configuration.
- Choose **New Target** to create another profile using the current editor contents as a starting point.
- Choose a saved target to load and activate it. Unsaved changes require confirmation before switching.
- Edit a selected profile and choose **Save Target** to update it, including its name.
- **Delete Target** removes only the saved profile; the active `CONFIG.TXT` stays unchanged.

Profiles are stored in LittleFS in separate `/.target-<slot>.json` files, using
temporary-file replacement for writes. They survive restarts and normal application
uploads with the same partition layout. Erasing or formatting storage removes them.
Existing `CONFIG.TXT` files are preserved; give the current configuration a name
to save it as the first profile. At 25 profiles, existing entries can still be
edited or removed. Wi-Fi credentials remain separately stored in NVS.

## LOG.TXT

Lines start with `HH:MM:SS message`, identically in Serial and `LOG.TXT`.
Timestamps are elapsed time since **Start Update**, not wall-clock time.
Each validated update resets the clock to zero; retries keep the same session
clock. Before the first update, timestamps are relative to boot.

The log is mirrored to Serial and `LOG.TXT` in LittleFS and can be viewed or
downloaded through the web interface. Starting a validated update clears the
previous session log. Logs rotate at approximately 64 KiB.

Useful scan/debug lines when `ble_mac` is configured:

```text
cfg: ble_mac=AA:BB:CC:DD:EE:FF
scan: fixed MAC target AA:BB:CC:DD:EE:FF
```

When `scan_debug=1`, advertisements rejected because they do not match the configured MAC target are logged with reason `mac?`.

## Supported DFU bundles

| Manifest section | Supported | Notes |
|---|---|---|
| `application` | yes | App-only update. |
| `bootloader` | yes | Bootloader-only update. |
| `softdevice` | yes | SoftDevice-only update. |
| `softdevice_bootloader` | yes | SD+BL combined. Reads `sd_size` / `bl_size` from manifest (both top-level and `info_read_only_metadata` shapes accepted). |
| `softdevice_bootloader_application` | no | Two-connection flow not implemented yet. |

ZIPs must use `STORE` (no compression). This is what `nrfutil pkg generate` produces by default.
The manifest must contain exactly one supported firmware section. Multi-part
packages are rejected rather than applying only one part of the update.

The `.zip` is validated by parsing `manifest.json` and locating the `.bin` + `.dat` referenced inside. The `.dat` (init packet) is required for any peer reporting DFU version ≥ 0.5.

## Build & flash

The build environments `esp32_wrover` (default), `esp32_cam`, and `esp32_s3_n16r8` use NimBLE-Arduino,
internal LittleFS storage and a Wi-Fi web interface. PlatformIO pins `espressif32`
to 6.12.0 and NimBLE-Arduino to 1.4.3. ESP32-C6 is not supported by these environments.

The ESP32-WROVER and AI-Thinker ESP32-CAM profiles require at least 4 MB flash.
The ESP32-S3 profile targets the N16R8 variant with 16 MB flash. All profiles
use the same partition layout, with 1984 KiB allocated to LittleFS. The updater
can run without a display, camera, SD card, or PSRAM. Compilation was verified
for the ESP32-S3 profile. Boot and BLE DFU still need testing on the physical board.

```bash
pio run
pio device list
pio run -e esp32_wrover -t upload --upload-port COMx
pio device monitor -e esp32_wrover --port COMx

# ESP32-CAM
pio run -e esp32_cam -t upload --upload-port COMx
pio device monitor -e esp32_cam --port COMx

# ESP32-S3 N16R8
pio run -e esp32_s3_n16r8
pio run -e esp32_s3_n16r8 -t upload --upload-port COMx
pio device monitor -e esp32_s3_n16r8 --port COMx
```

On the ESP32-S3 camera board, use the USB-C port marked **UART**.
Replace `COMx` with the correct board port. Close the serial monitor before
uploading. Some boards need BOOT held while the upload starts.

### Optional ESP32-CAM OLED

The `esp32_cam` profile enables an optional 128x64 I2C SSD1306 display.
With power disconnected, wire a 3.3 V-compatible four-pin module as follows:

| OLED | AI-Thinker ESP32-CAM |
|------|---------------------|
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO13 |
| SCL | GPIO14 |

These pins must not be used by a microSD card or other peripherals. Do not
connect I2C pull-ups to 5 V. Addresses `0x3C` and `0x3D` are detected at boot;
if no display responds, the updater continues without it. Restart after adding
or reconnecting a display. The screen shows the connected Wi-Fi SSID and local
IP, or the updater's AP name and AP IP when disconnected from the router.
Names are split across two lines using the library's built-in font, which does
not decode UTF-8. Updates are checked once per second and drawn only on network
changes, with display polling paused during DFU or ZIP uploads.
The WROVER profile does not enable the display or reserve these pins.

CI builds the same default environment and publishes application, bootloader
and partition-table `.bin` files with a flash-offset list. These ESP32 binaries
are not Nordic DFU bundles and must not be uploaded as target firmware ZIPs.

## Workflow

1. Open the serial monitor at 115200 baud and reset the ESP32. It prints the
  Wi-Fi SSID (`NRF-Updater-xxxxxx`), the fixed password `meshcore` and
  `http://192.168.4.1`. This shared password is intended for trusted local use.
2. Connect to that Wi-Fi network and open the address. The network has no
  Internet routing. Only one client is allowed on the access point at a time.
  Optionally open **Settings** and add your router's network under **Wi-Fi**. The access
  point stays available while the ESP32 connects to your router.
3. On a new storage partition, choose **Initialize Storage** and confirm. A
  failed filesystem mount never automatically erases existing data.
4. Set `ble_name` or `ble_mac` in **Target Configuration** and save. Starting
  without an explicit target filter is disabled. The other configuration
  keys are described above; ESP32 transmit power is mapped to
  supported levels between -12 and +9 dBm, with +9 dBm as the default. Existing
  configuration files are retained; set `tx_power=9` there to select maximum
  power. Defaults use 20-byte BLE packets,
  PRN 8 and a 60-second scan timeout. High MTU can be enabled after testing.
5. Upload one or more Nordic Legacy DFU ZIPs, choose a **Stored bundle**, then
  choose **Start Update** and confirm its filename. Upload validates each
  manifest, entry boundaries and CRCs before saving the original filename.
  Uploading a matching filename replaces that bundle after validation; other
  bundles are untouched. Only unencrypted STORE entries without data
  descriptors are supported, not ordinary compressed ZIPs or Secure DFU.
  Starting a validated update clears the previous session log before DFU runs.
6. Keep power connected until the page reports completion. The web interface
  and log remain available during BLE scanning, retries and transfer. Wi-Fi
  stays enabled, so radio coexistence can reduce BLE throughput. ZIPs are
  retained after both success and failure for reuse. Use **Delete ZIP** to
  remove the selected bundle when idle. Existing `firmware.zip` files from
  earlier ESP32 builds remain available in the selector.

### Target signal monitor

**Target Signal** monitors BLE advertisements from the saved `ble_mac`, including
MAC+1 used by some Nordic bootloaders, independently of the `ble_name` filter.
It shows RSSI in dBm, the observed MAC, time since the last detection and a
two-minute history collected while the page is open. The chart labels RSSI
from -120 to 0 dBm and time from 120 to 0 seconds ago, with grid lines and
gaps when samples are at least ten seconds apart. Save a valid `ble_mac`
in **Target Configuration** to enable monitoring. A one-second scan runs roughly
every two seconds while idle; monitoring pauses during DFU and uploads. Readings
older than ten seconds are marked as missing. The monitor ignores `min_rssi`
so weak targets remain visible. RSSI is not a distance measurement, and devices
that are not advertising cannot be detected. Monitoring does not connect to or
update the target.

### Saved Wi-Fi networks

Open **Settings** (`/settings`) from the navigation. In **Wi-Fi**, enter the
network name (SSID) and password, then choose
**Save Network**. Up to eight networks are stored persistently in NVS, separately
from LittleFS, so Wi-Fi settings also work before storage initialization and
survive filesystem formatting. The ESP32 automatically tries saved networks on
boot and after losing its connection. Attempts time out after 15 seconds; after
trying all saved networks it waits 30 seconds before trying again. The web
server remains responsive during this process.

Networks are tried in the displayed priority order (1 is highest). Use the up
and down arrow buttons to reorder them; changes are saved immediately in NVS
and survive a reboot. Automatic connection starts at the highest priority on
boot or after losing a working connection. New networks are appended at the
lowest priority; editing credentials preserves their position. Reordering does
not disconnect a working connection or automatically roam to a higher-priority
network. Use **Connect** for an immediate manual switch.

Use **Connect** to select a saved network, **Edit** to replace its credentials,
or **Forget** to remove it. Saving an existing SSID replaces its password.
An empty password means an open network and requires confirmation in the UI.
SSIDs must be 1-32 UTF-8 bytes; passwords must be empty or 8-63 UTF-8 bytes,
without control characters. Classic ESP32 supports 2.4 GHz networks, not 5 GHz
or enterprise/captive-portal authentication.

The header on both pages shows the connected Wi-Fi name and assigned IP address.
Without a router connection, it shows the updater's access-point name and IP.
The serial monitor also prints the local-network URL when connected.
The original access point at `http://192.168.4.1` remains enabled even if no
saved network is reachable or its password is wrong. AP and station share one
radio channel, so connecting to a router may briefly interrupt AP clients;
reconnect to the updater's AP if necessary. Wi-Fi changes and new connection
attempts are deferred while DFU or an upload is active.

Passwords are never returned by the API or written to logs. They are stored in
ordinary NVS, without firmware-enabled encryption. The web interface uses HTTP
and has no separate login, including when accessed through the router; use only
trusted local networks and do not forward its port to the Internet.

The 4 MB partition layout reserves 2 MB for the application and 1984 KiB for
LittleFS before filesystem overhead. Up to 16 bundles can be stored, subject
to free space. Filenames must be 5-96 ASCII characters (letters, digits,
spaces, hyphens, underscores, dots or parentheses), must not start with a dot,
and must end in `.zip`. The upload limit per ZIP is 1 MiB, with 96 KiB
reserved for configuration, log and filesystem overhead. A 367 KiB ZIP fits;
replacing it temporarily requires space for both old and new ZIPs. Logs rotate
at approximately 64 KiB. Configuration uploads are limited to 4096 bytes and
78 characters per line. Files and the selected running bundle cannot be
changed while DFU is running.

There is no battery-boot auto-start, ESP32 self-update OTA partition, or cancel
button during a target update. A target disconnect after activation is treated
as protocol completion, not independent confirmation of the new firmware
version. Verify the target afterward. ZIP CRC protects against accidental
corruption, not malicious firmware; use trusted DFU packages only.

**Flashing changes the ESP32 partition table and replaces its existing
application. Back up any existing firmware or data before uploading.** Do not
flash this environment onto an nRF52 board.

## Project layout

```text
src/
  esp32/
    main.cpp         - web API and DFU task orchestration
    ble_transport.{h,cpp} - NimBLE transport, scanning and signal monitor
    storage.cpp      - LittleFS mount and file deletion
    logger.cpp       - Serial and LittleFS session log
    web_ui.h         - embedded web interface
    wifi_manager.{h,cpp} - AP, saved networks and connection priorities
  storage.h         - storage interface
  logger.h          - logging interface
  config.{h,cpp}     - CONFIG.TXT parser
  zip_reader.{h,cpp} - minimal STORE-only ZIP walker
  firmware_zip.{h,cpp} - manifest.json parsing, locates .bin + .dat
  ble_scanner.h       - BLE scan interface and target address
  dfu_legacy.{h,cpp}   - Legacy DFU client state machine (mirrors LegacyDfuImpl.java)
boards/esp32_updater.csv - 4 MB ESP32 partition layout
```

## Known limitations

- Combined SD+BL+App in a single zip isn't supported.
- No Secure DFU (only Legacy, as per the project scope).
- No host-set wall clock; `LOG.TXT` timestamps are update-session-relative.
- Wi-Fi and BLE share one radio; coexistence can reduce DFU throughput.

## References

- [Nordic nRF5 SDK Legacy DFU](https://infocenter.nordicsemi.com/topic/sdk_nrf5_v17.1.0/lib_bootloader_dfu_keys.html) - protocol spec the client is built against.
- [Android DFU Library](https://github.com/nordicsemi/Android-DFU-Library) - authoritative reference for legacy DFU protocol.

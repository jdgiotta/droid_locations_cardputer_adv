# Droid Beacon — M5Stack Cardputer ADV (PlatformIO)

Port of the Flipper Zero "Droid Beacon" app from
[jdgiotta/droid_location_beacons](https://github.com/jdgiotta/droid_location_beacons).
Broadcasts Galaxy's Edge location beacons (manufacturer ID `0x0183` +
6-byte payload) as non-connectable BLE advertisements.

## Status

Builds and runs on the Cardputer ADV (M5Cardputer 1.1.1, M5Unified /
M5GFX 0.3.0, NimBLE-Arduino 1.4.x). Also runs in a desktop simulator and
has PC unit tests (see below).

## Build / flash

```
pio run -t upload
pio device monitor
```

If the board doesn't enumerate, hold G0 while plugging in USB to enter
download mode, then upload.

If PlatformIO can't resolve `m5stack/M5Cardputer@^1.1.1`, loosen the
pin in `platformio.ini`. The ADV's keyboard controller needs a recent
release.

## Controls

| Key | Action |
|---|---|
| Any key | Leave the splash (light-speed jump to the list) |
| `;` / `.` | Up / down in the beacon list and options |
| `1`–`9` | Jump straight to that beacon |
| Enter | Open selected beacon / start / stop broadcast / toggle option |
| Backspace or Esc (`` ` ``) | Back (leaving the broadcast screen stops broadcasting) |
| Opt | Open / close the Options screen (sound on/off, volume) |
| `-` / `+` (`=`) | Volume down / up on any screen |
| `,` / `/` | Adjust the selected option (Volume) |

## Differences from the Flipper build

- UI is a plain state machine drawing into an off-screen sprite (no
  scene manager). Same screens: splash, beacon list, broadcast.
- BLE uses NimBLE-Arduino instead of `furi_hal_bt_extra_beacon_*`.
  Payloads in `src/beacon_data.h` are identical to the Flipper table,
  including the leading Flags bytes (`02 01 06`), because
  `NimBLEAdvertisementData::addData()` sends exactly what it is given.
- Advertising is non-connectable at 100–150 ms, same as the Flipper.
- Broadcast counter is per beacon, counts Starts (not packets), and
  resets on reboot.

## Caveats

- The two entries marked "unconfirmed" come from notes in the source
  sheet and may not be true location beacons.
- Hardware differs from the Flipper's nRF52840 (different radio and
  address behavior), so confirm a droid actually reacts before relying
  on it.

## Desktop simulator

Run the app in a window on your PC (Linux/macOS, needs SDL2 dev headers,
e.g. `sudo dnf install SDL2-devel`):

```sh
pio run -e native && .pio/build/native/program
```

| PC key | Cardputer key |
|---|---|
| `;` or Up arrow | up |
| `.` or Down arrow | down |
| Enter | ENTER (start/stop, open beacon) |
| Backspace / Esc / `` ` `` | back |
| `1`–`9` | jump to beacon |
| Space | any key (splash) |
| Tab | Opt (options screen) |
| `-` / `=` (or `+`) | volume down / up |
| `,` / `/` or Left / Right arrow | adjust the selected option (Volume) |

Ctrl+1…6 changes the window scale; Ctrl+R / Ctrl+L rotates it.
Nothing is transmitted: BLE advertising start/stop and the raw payload
bytes are printed to the terminal instead.

## Unit tests

Run on the PC (no device or SDL needed):

```sh
pio test -e test
```

- `test/test_app_logic` – key decoding, menu scrolling, name marquee, colour
  fades, pulse wave and the white-flash blend (`src/app_logic.h`).
- `test/test_beacon_data` – sanity checks on every entry in
  `src/beacon_data.h`: ≤31 bytes, AD structures parse exactly, Flags AD
  present, Galaxy's Edge manufacturer data (0x0183, type 0x0A), unique
  names and payloads.

## Broadcast sound

While a beacon is broadcasting, the Probe Droid transmission sounds loop on
the speaker and stop when broadcasting stops. The clip (mono 16 kHz,
signed 16-bit PCM) is embedded in `src/probe_droid_sound.h`.

Press `-` / `+` (the `=` key) on any screen after the splash to change the
volume (0 = mute … 10). The sound can be switched off in the Options screen
(Opt key). Both settings are saved across reboots.

## Credits

- Author: jdgiotta
- Ported from the Flipper Zero app:
  [jdgiotta/droid_location_beacons](https://github.com/jdgiotta/droid_location_beacons)
- Beacon payloads: the public "Galaxy's Edge Research" spreadsheet
  (same table as the Flipper Zero build).
- Built on [M5Unified / M5GFX](https://github.com/m5stack/M5Unified),
  [M5Cardputer](https://github.com/m5stack/M5Cardputer) and
  [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino).

## License

MIT, see [LICENSE](LICENSE). This covers the code in this repository, not
the sound clip in `src/probe_droid_sound.h` or third-party libraries.

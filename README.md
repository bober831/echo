# ECHO OS — Stage 1 network module

Target: FLUX1 V1.0, ESP32-S3-WROOM-1 N16R8.

## Files
- `include/echo_network.h`
- `src/echo_network.cpp`
- `platformio.ini` (replacement)
- `main.cpp.integration.txt` (small manual integration into existing `src/main.cpp`)

## Add to the repository
1. Keep a backup of the current repository or create a branch in GitHub manually.
2. Upload `include/echo_network.h` to `include/`.
3. Upload `src/echo_network.cpp` to `src/`.
4. Replace the existing `platformio.ini` with this package's version.
5. Apply the edits from `main.cpp.integration.txt` to the existing `src/main.cpp`.
6. Run the GitHub Actions build before flashing.

## How to use
After boot, open the device's **System** screen. It shows the ECHO access-point SSID, generated password, and Web UI address.
Connect the phone to that Wi-Fi access point and open the displayed address (normally `http://192.168.4.1/`).

The access-point name and password are generated from the device MAC address. The password is unique to the device and is visible on the System screen.

## Implemented in this stage
- Wi-Fi AP mode for the local Web UI.
- Wi-Fi scan (SSID, RSSI, channel, open/secured).
- Connect to a Wi-Fi network supplied by the user.
- BLE passive scan (device name, address, RSSI).
- JSON status endpoint.
- Existing display, SD, buttons and settings are preserved.

## Important
- This is an initial implementation package, not a verified firmware release.
- The GitHub Actions build must pass before flashing.
- Wi-Fi scan and BLE scan use the ESP32-S3's shared 2.4 GHz radio; scans are run sequentially.
- The BLE scan lists nearby advertisements; it does not connect to devices.
- The module intentionally does not implement RF/BLE jamming, spam, deauthentication, or other interference features.
- The FLUX1 pin map is not changed.

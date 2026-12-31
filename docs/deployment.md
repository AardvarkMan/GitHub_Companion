# GitHub Companion deployment

This experimental package contains an unsigned, self-contained Windows x64
host, a factory image for the **two-USB ESP32-2432S028 with ST7789 display
and XPT2046 touch**, and the current 30-degree PM11 case prototype. It is
not suitable for other display/controller variants without a firmware rebuild.

The deployment ZIP contains:

- `windows/GitHubCompanion-win-x64-new.zip` and its SHA-256 file: Windows app,
  helper, installation/uninstallation launchers and detailed `INSTALL.txt`.
- `firmware/GitHubCompanion-cyd-st7789-factory.bin`: merged factory image.
- `firmware/src/`, `firmware/platformio.ini`, and `firmware/licenses/`: the
  project firmware source, build configuration and collected dependency
  notices. Review all dependency terms before redistributing this package;
  redistribution compliance has not been audited.
- `case/desktop-pm11/`: print files, CAD views and the full assembly guide.
  The parent `case/` folder also includes the referenced source dependencies.
- `docs/images/`: generated display and simulated app previews.

The ZIP is produced locally at `windows/dist/GitHubCompanion-deployment.zip`,
with a companion `.sha256` file. These build outputs are not tracked in Git.
Check the SHA-256 through a trusted channel before using a downloaded package;
a checksum distributed alongside a file does not establish its authenticity.
For example:

```powershell
Get-FileHash .\GitHubCompanion-deployment.zip -Algorithm SHA256
```

Compare the result with `GitHubCompanion-deployment.zip.sha256`. Extract the
deployment ZIP before using any files. No credentials, certificates, personal
settings or hook registrations are intentionally included.

## Install the Windows host

Extract the nested Windows ZIP to its own folder, read `INSTALL.txt`, and run
`Install.cmd`. The package is unsigned; Windows may display an unknown-publisher
warning. Install only if you trust its origin. Installation is per-user and
does not launch the app, enable hooks, or configure the device. The bundled
.NET runtime needs periodic package updates; the full instructions explain
updates and uninstalling.

The following is a **simulated preview from an earlier build**, not a
screenshot of a live connection. Some tabs and controls have since changed.

![Simulated Windows app views](images/hook-ui-preview.png)

## Flash with ESPHome Web

**Warning: the ESPHome Web local-file installer erases the entire ESP32 flash
before writing. Existing firmware, Wi-Fi credentials, pairing data and other
stored data will be lost.** Reprovision afterwards. Do not select the
site's option to prepare or install its generic ESPHome firmware: that is a
different image and would replace GitHub Companion.

1. Use a supported Web Serial browser such as current Chrome or Edge on a
   computer with Internet access. Disconnect any other program using the
   CYD's serial port. A data-capable USB cable must connect to the **CYD's
   programming/data port**, not just the PM11 charging input.
2. The prototype case has no external opening for the CYD USB socket. If the
   board is already enclosed, arrange safe access before connecting; do not
   force or bend the battery or cable. Review the case safety notes first.
3. Visit [ESPHome Web](https://web.esphome.io/), choose the ESP device flow,
   select **Connect**, and select the correct serial port in the browser.
4. On the connected device card choose **Install** (the upload icon), select
   `GitHubCompanion-cyd-st7789-factory.bin` from the extracted `firmware`
   folder, and start installation. This selects the site's local-file path.
   The interface can change; confirm the selected file and erase warning.
5. Wait for completion and reset. Close or disconnect the browser serial
   session before using the Windows host's serial setup.

If connection fails, check the USB data cable, serial driver and port ownership;
some boards require holding BOOT while the installer connects. Do not proceed
on an unidentified or incompatible board. Browser installation and operation
of this specific image on physical hardware have **not** been verified.

The project firmware is Arduino/PlatformIO, not ESPHome YAML. ESPHome Web is
used only as a browser-based serial flasher: its Wi-Fi/Improv provisioning,
Home Assistant integration and ESPHome OTA features are not implemented by
this firmware. The current ESPHome Web local-file code writes the selected
binary at offset `0` and erases first. The factory image combines a bootloader
at `0x1000`, partition table at `0x8000`, boot application data at `0xe000`,
and application at `0x10000` for ESP32, DIO, 40 MHz and 4 MB flash. It is not
the application-only PlatformIO `firmware.bin`. References:
[local-file installer source](https://github.com/esphome/device-builder-frontend/blob/main/src/web/platforms/esp/esphome-web-install-upload-dialog.ts),
[ESPHome Web flash engine](https://github.com/esphome/device-builder-frontend/blob/main/src/web/platforms/esp/run-flash.ts),
and [ESP Web Tools](https://esphome.github.io/esp-web-tools/). ESP Web Tools
is a separate embeddable installer; this package does not host one.

## Pair and enable monitoring

Start GitHub Companion on Windows. In **Setup**, select the serial port, a
reachable Wi-Fi network and the PC's LAN IPv4 address, enter the Wi-Fi
password locally, and confirm **Send setup to device**. Never share passwords
in chat. The CYD and host need network reachability, the CYD needs network
time for TLS validation, and TCP port 37841 may need an explicitly approved
Windows firewall rule. Provision again after erasure, a certificate change,
or a move to another PC.

In **Enablement**, explicitly enable personal hooks or select a trusted
repository and enable its hooks. Start or resume supported sessions after
enabling them. Use the Demo controls to check the display, then select **Show
live monitoring**. Live events are incomplete observations, not proof of
coverage. CLI notifications can show a generic input request; actual question
text is not available. VS Code and Desktop Project chat event delivery remains
unverified. See the project README for details and security limitations.

The device stores Wi-Fi and pairing data in flash; without flash encryption,
physical access may expose them. Keep the device and host secure.

## Print and assess the enclosure

![Assembled case CAD preview](../case/desktop-pm11/preview.png)

![Rear logo CAD preview](../case/desktop-pm11/rear-preview.png)

These are CAD views, not a physical fit guarantee. The front is tilted 30
degrees back from vertical. The rear cover has four corner fasteners and four
separate PM11 mounting points. Print `body.stl`, `front.stl`, and the aligned
two-color `rear-u1.3mf`; `rear.stl` and `logo.stl` are its aligned components,
not two independently arranged prints. Review
[mounts](../case/desktop-pm11/mounts-preview.png) and
[body print orientation](../case/desktop-pm11/print-orientation.png).

Read the [case assembly guide](../case/desktop-pm11/README.md) before printing
or assembly. In particular, two PM11 screw locations were obscured in the
photograph; tool access and battery clearance are unverified. There is no
separator: independently assess and provide insulation and strain relief.
Do not compress the battery. Slicing, physical fit, electrical and thermal
safety are unverified; the PM11 switch is not an unconditional disconnect
when USB power is present.

## More generated display views

These are illustrative renders from earlier builds, not photographs or proof
of live monitoring: [cat](images/code-cat-preview.png),
[raccoon](images/raccoon-scenes.png), [yellow Labrador](images/labrador-scenes.png),
[bunny](images/bunny-scenes.png), and [history](images/history-preview.png).
The illustration captions depict simulated states.

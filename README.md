# GitHub_Companion

The source includes an **experimental Windows tray app** and CYD firmware.
The app can send simulated or local Copilot hook states over TLS. A fresh local
CLI session has delivered lifecycle events; Desktop Project chat and VS Code
delivery have not yet been verified. The user observed a live working state on
the CYD, but its source session was not identified.

## Deployment and previews

See the [deployment guide](docs/deployment.md) for the Windows package,
ESPHome Web flashing procedure, first-time pairing, and prototype case files.
The deployment archive is built separately and is not an ESPHome project.

The following are generated previews, not photographs of the device. They
illustrate earlier builds; details can differ from the current firmware.

![Simulated Code Cat states](docs/images/code-cat-preview.png)

[Raccoon](docs/images/raccoon-scenes.png) ·
[Yellow Labrador](docs/images/labrador-scenes.png) ·
[Bunny](docs/images/bunny-scenes.png) ·
[Agent history](docs/images/history-preview.png) ·
[Simulated Windows app](docs/images/hook-ui-preview.png)

![CAD view of the 30-degree desktop case](case/desktop-pm11/preview.png)

[Rear logo](case/desktop-pm11/rear-preview.png) ·
[PM11 mounts](case/desktop-pm11/mounts-preview.png) ·
[Print orientation](case/desktop-pm11/print-orientation.png) ·
[Case guide](case/desktop-pm11/README.md)

## CYD firmware

The default PlatformIO environment, `cyd-st7789`, targets an ESP32-2432S028
with the ST7789 display controller. Its display configuration and physical
behavior have been checked on the connected two-USB board using the bring-up
screen. Build without flashing:

```powershell
python -m platformio run --project-dir firmware
```

The bring-up screen showed white "GitHub Companion" text and a white border on
blue. An earlier Wi-Fi demo was subsequently flashed and its setup reported
successful by the user. The Code Cat firmware has since been flashed; the user
confirmed that the keyboard/busy animation is smooth after buffered rendering
was added. The user confirmed the icon-matched cat looks correct and the observed
animation is smooth; other scenes remain unverified. Further flashing requires
explicit authorization.

The touchscreen build targets the XPT2046 resistive controller on the
two-USB ST7789 variant: CS 33, clock 25, MOSI 32, MISO 39 and IRQ 36.
[CYD2USB hardware reference](https://github.com/ralsina/esposito/blob/main/CYD2USB.md)
documents this separate touch bus. The default landscape calibration is based
on that reference board, not a measurement of this device. If touch coordinates
are inaccurate, set all four build flags `CYD_TOUCH_X_MIN`, `CYD_TOUCH_Y_MIN`,
`CYD_TOUCH_X_RANGE`, and `CYD_TOUCH_Y_RANGE` in the PlatformIO configuration,
then rebuild. The user confirmed that the displayed labels and tested navigation
look correct on the physical board; multi-page navigation remains unverified.

## Windows app

Build with a current .NET 10 SDK:

```powershell
dotnet build windows\GitHubCompanion\GitHubCompanion.csproj --configuration Release
dotnet build windows\GitHubCompanion.Hook\GitHubCompanion.Hook.csproj --configuration Debug
$hook = (Resolve-Path windows\GitHubCompanion.Hook\bin\Debug\net10.0\GitHubCompanion.Hook.exe).Path
dotnet run --project windows\GitHubCompanion.ProtocolTests\GitHubCompanion.ProtocolTests.csproj -- $hook
```

To build a distributable, run `.\windows\Build-WindowsPackage.ps1` with the
.NET 10 SDK. It creates `windows\dist\GitHubCompanion-win-x64.zip`, containing
an unsigned, self-contained Windows x64 app and helper, installation and
uninstallation launchers, and `INSTALL.txt`. Extract it on the target machine
and run `Install.cmd` explicitly; building the ZIP does not install or launch
it. The target needs no separate .NET runtime. The package does not include
the builder's hooks, pairing data, certificates, Wi-Fi credentials or settings.
Its installer never enables hooks or provisions a CYD automatically. Windows
may warn that the package is from an unknown publisher; verify its source and
checksum through a trusted channel. .NET 10 LTS is supported until November 14,
2028; see [Microsoft's support policy](https://dotnet.microsoft.com/platform/support/policy).
The bundled runtime does not update with system .NET: rebuild and reinstall
regularly with current security patches. Two builds with identical source,
SDK, runtime packs, dependencies and build environment can be compared using
the accompanying SHA-256 file.

Run the app from source with
`dotnet run --project windows\GitHubCompanion\GitHubCompanion.csproj --configuration Release`.
The app's executable, window, and notification-area icon use the Code Cat
artwork. To install a per-user copy and create a Start menu shortcut, explicitly
run `.\windows\Install-GitHubCompanion.ps1`. It publishes to
`%LOCALAPPDATA%\Programs\GitHubCompanion` and points the shortcut's icon to the
installed executable. The .NET 10 Windows Desktop runtime is required to run
the app; the SDK is required to install it from source. Close the installed app
before updating it. Use `.\windows\Uninstall-GitHubCompanion.ps1` to remove that
copy and its matching shortcut. New installations include a file manifest;
uninstallation preserves modified and unrecognized files. For an older
installation without a manifest, update it first or inspect and remove its
installation folder manually.

Neither script changes Copilot hooks, device pairing, or credentials. Existing
hooks may still refer to the old executable location; if moving the app,
remove them in the old app and explicitly install them in the new app. Before
uninstalling, remove hooks that refer to the installed helper using the app.
Repository hooks must be removed separately in each selected repository.
The Monitoring tab shows observed agents and the last accepted hook time.
Setup contains USB provisioning; Enablement contains the personal and
repository hook actions. The app starts in live mode, showing unknown until
events arrive. Demo buttons switch to simulated states; **Show live monitoring**
switches back. The display mode and authenticated device connection count remain
visible across tabs. In demo mode, live activity does not change the device. The window shows the last
accepted hook time, but the hook payload does not identify which app sent it.
In the local setup window, select the CYD serial port and enter or select the
Wi-Fi network and the PC's LAN IPv4 address, then enter the password (8-63
UTF-8 bytes). **Refresh networks and IP addresses** reads Windows' cached
available Wi-Fi list and active IPv4 adapters; it does not initiate a Wi-Fi
scan or connect or switch networks.
Windows may request location permission for Wi-Fi discovery under Settings >
Privacy & security > Location. Hidden or unsupported SSIDs can be entered
manually. This PC's list may differ from the CYD's radio coverage; VPN, virtual,
and Ethernet addresses are listed where available but may not be reachable by
the CYD. Confirm before
sending setup over USB. Do not send passwords in chat. The CYD and PC must
reach each other over Wi-Fi, and the CYD needs network time synchronization for
certificate validation. The app listens on TCP port 37841; any required Windows
firewall change must be made explicitly by the user.

On the CYD cat screen, the top-right Wi-Fi indicator shows four bars at RSSI
at least -55 dBm, three at -65 dBm, two at -75 dBm, and one below -75 dBm.
An X means Wi-Fi is disconnected; a question mark means signal is unknown.
It measures the CYD's Wi-Fi link, not whether the Windows app is connected.
Tap the indicator to open connection health; tap **Back** to return to the
character.

The Windows agent list shows fresh observed sessions and subagents, with a
local temporary alias, folder label, state and time since the last accepted event. Selecting
an entry shows details. Counts include each distinct observed root or subagent
once, not inferred processes or all agents that might exist. Ended and stale
entries are excluded; lack of fresh events does not prove that no agents are
running. Coverage is incomplete and session titles, current activities, and
question text are not available from the sanitized hook data.
The folder label is the last component of the hook's reported `cwd`, not a
session title or necessarily a repository or project name. It is limited to
16 printable ASCII characters; other characters become `?`. Missing or
unusable paths show `Unknown`. The CYD list shortens long folder labels to
12 characters; its detail view shows all 16. The numbered aliases distinguish
sessions even when folder labels collide.
Eligible sessions automatically appear as supported hooks deliver their events,
including sessions started later. This does not discover projects or agents
that do not emit events, and user-scope hook coverage varies by client.
The monitor tracks at most 256 records, including recently ended records; if
that limit is exceeded both views warn that counts may be partial until the
app restarts.

On the touchscreen, tap the character's message strip for the agent
list, tap a row for details, and use **Back**, **Prev** and **Next** in the
bottom strip. Tap **History >** at the bottom right of the agent list to view
recent observed events; use **Back** to return to the list. The device requests
two entries at a time and pages through all
tracked entries; the Windows list shows the same roster.
When live data is unavailable or the device is disconnected, the list does
not substitute demo data. The expanded snapshot is negotiated per connection.

Connection health reports the CYD's own Wi-Fi status separately from the Windows app
connection: app **connected** means an authenticated, valid status snapshot was
received, not merely that Wi-Fi is connected. A missing or stale app status is
shown separately. Hook recency reflects only when an event last reached the
Windows app; no recent events do not prove a failure or inactivity. Monitoring
coverage remains **unknown**, including when events are recent. The Windows
Monitoring tab shows authenticated device connection counts and hook recency;
it cannot determine the CYD's Wi-Fi status and directs you to the device.
Demo mode is identified independently from live hook recency.

The Windows Monitoring tab and CYD history show the latest 32 accepted hook
events, newest first, with the observed time, local agent alias and sanitized
folder label when known. History is kept only in Windows app memory and is
cleared on restart; older events are discarded as new ones arrive. The CYD
receives two events per page over the existing authenticated connection and
clears the view when disconnected. History remains observed live data even in
demo mode. It is not a complete audit trail: unsupported or missed events,
unverified Desktop Project chat coverage, rejected or out-of-order events, and
events before startup are not represented. Only event categories are shown,
not prompt text, tool names, tool inputs or outputs, question text, or full paths.

In the Windows app's **Appearance** tab, choose **Cat**, **Raccoon**,
**Yellow Labrador**, or **Bunny**.
The selection is saved per Windows user in
`%LOCALAPPDATA%\GitHubCompanion\character.txt` and sent with status updates,
including in demo mode. Raccoon has a ringed tail, mask, scavenged treasures,
expressions and animations for the same monitoring states as the cat. The
Yellow Labrador has floppy ears, a wagging tail, bones and dog-themed
expressions across those states. Bunny has twitching ears, a cotton tail,
carrots, and hopping scenes. These activities are illustrative, not claims
about an agent's actions. The character choice does not change monitoring,
touch controls or sleep behavior.

The device stores Wi-Fi credentials and pairing data in its flash; without flash
encryption, someone with physical access may recover them. The Windows pairing
token is protected for the current Windows user, and the TLS private key is in
that user's certificate store. Replacing the app's certificate requires
reprovisioning. The buttons display **demo** statuses only, not Copilot events.
The experimental Code Cat display randomly selects a keyboard, headset,
book, or notes while working, and a fish, confetti, dance, or trophy when a
turn finishes. These activities are illustrative, not reports of the agent's
actual tools or actions. While an input request is reported, the cat waves,
taps the screen and meows to attract attention; these animations do not
extend the reported input state. Errors use tangled yarn.
Idle scenes rotate between resting, snacking, napping, grooming, and zoomies.
The firmware provides a brief visual reaction when the character is touched while
idle, working, or showing a finished turn. Three separate taps on the character
within five seconds show a heart: lift your finger between taps and avoid
very rapid taps. A touch on the message strip opens the roster instead. In
the idle state,
it also occasionally plays with a cursor, bug, or yarn, or reaches out to tap
the screen; incoming status changes take priority. Tap the message strip,
rather than the character, to open the roster.
Unknown monitoring status and disconnected status have separate non-idle
visuals initially. After five continuously connected minutes reporting
"Monitoring status unknown" with no reported pending input, only the cat's
presentation switches to idle scenes and surprises; the message and observed
counts remain unknown/truthful. Activity, input, errors, loss of connection or
a different status immediately cancel the fallback and restart its timer.
The backlight turns off after an hour without an observed live agent, a
working/input/error alert, or a touch. A detected agent or alert wakes it;
the first touch while dark only wakes the screen, and later touches work as
usual. This is based on **observed** activity, not proof that no agents exist:
it can also time out while monitoring is unknown or disconnected, and an
unobserved agent cannot wake it. The underlying status remains unchanged.
The user confirmed cat petting, the three-pet heart reaction, and roster
navigation on the physical device; Yellow Labrador mode and rare idle surprises
have not been physically verified.

## Local monitoring

In **Enablement**, the app checks the personal Companion hook and shows whether
it is current, absent, points to a recognized older helper, is modified, or
cannot be inspected. Choose **Enable personal Copilot hooks** to install it;
repeating this is safe. If an exact recognized older Companion registration
points to a previous app location, the app offers a confirmed update to the
current helper. Alternatively choose a trusted repository and use the repository
buttons. Each change requires confirmation and leaves other hook files alone.
Modified or unrecognized registrations are never automatically changed or
removed. A failed or interrupted update can leave an inactive `.backup` file
in the hooks directory; inspect it and resolve the conflict before retrying.
Repository hooks modify the chosen repository and require a trusted workspace.
Start or resume supported sessions after installation or an update. New
eligible sessions appear dynamically only when their supported hooks deliver
events; registration does not make unsupported environments observable.
Remote, container, cloud, managed-policy, and non-Copilot harnesses may not
deliver local events.

Hook input is processed locally and only session and subagent identifiers,
event kind, timestamp, terminal reason, and the sanitized final component of
`cwd` are forwarded to a current-user-only Windows pipe. Full paths are not
forwarded. Folder labels are also sent to the paired CYD over the existing TLS
connection, so folder names may be visible on its screen. Prompt text, tool arguments, notification
message text, and results are not forwarded or logged. CLI notification
events for permission and elicitation show a generic input request for at most
30 seconds; they do not prove an answer or provide question text. Actual
question text is not currently supported, even if desired. Tool completions
alone do not prove an input request was answered; it expires after 30 seconds
unless a later prompt, turn stop, or session end supersedes it. A completed
turn is labeled as a turn, not as a completed task, and stale events become
unknown. VS Code documents a shared Copilot harness; GitHub's app-specific
documentation lists repository and plugin hooks for the Copilot app, not
personal hooks. A repository hook may be used for a trusted repository-backed
session after explicit installation, but neither that path nor hook coverage
for repository-less Desktop Project chats is verified here. Legacy Local,
remote, cloud, and other harnesses may not deliver these events. Notification
availability outside CLI remains unverified. Installing hooks during an already
running session may require a new or resumed session before they load.

References: [Copilot hooks reference](https://docs.github.com/en/copilot/reference/hooks-reference),
[GitHub Copilot hooks by surface](https://docs.github.com/en/copilot/concepts/customizations/hooks),
and [VS Code agent hooks](https://code.visualstudio.com/docs/agent-customization/hooks).
The documented shared Copilot hook payload includes `cwd` but does not specify
a session display title. Its `sessionStart.source` means startup/resume/new,
not the client application. A local CLI session has delivered its folder label
to the Windows roster; Desktop Project chat and VS Code coverage remain
unverified.
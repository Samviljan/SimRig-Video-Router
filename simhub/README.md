# SimRig Video Router — SimHub plugin (1.1.0 preview)

Optional integration for **SimHub 9.13.13** (.NET Framework 4.8). The native
Router keeps the DirectX 11 capture/scaling pipeline. SimHub never receives
video frames. Both applications must run in the same interactive Windows
session at the same privilege level. No network listener is opened.

## Install / test

1. Close the stable 1.0.2 Router and SimHub. Keep the stable files and back up your selected profile folder.
2. Extract the **1.1.0 preview** native Win64 package to a new folder. Do not overwrite 1.0.2.
3. Copy only `SimRigVideoRouter.SimHub.dll` into the installed SimHub folder,
   usually `C:\Program Files (x86)\SimHub`. Restart SimHub and enable the
   plugin in its additional plugins settings.
4. Open **Video Router** in SimHub. Browse to the preview
   `SimRigVideoRouter.exe`, then use **Open Router**. If the Router is already
   running, tick **Enable SimHub link** in its own window.
5. Configure the source display, two destinations and image settings in the
   Router as before. Start and stop outputs in SimHub; choose **Save for this car**
   in the Router for each game/car once. Existing iRacing CarID files still work.
6. Optionally enable automatic start and stop. Auto-start waits for a matched
   profile and does not continuously restart after a manual stop. The stop
   option responds to an explicit game-stopped report, not a telemetry timeout.
7. Test iRacing first, then LMU/ACC/AMS2 when SimHub reports a nonempty car ID
   or full model name. Game/car identities are stored separately. In the
   selected profile folder, non-iRacing cars get compact `cars\simhub_*.ini`
   filenames with their complete identity metadata. A matching profile is
   needed before automatic output start; otherwise configure and link it.
8. Test Control Mapper actions **StartOutputs**, **StopOutputs**,
   **OpenRouter**, **ReloadCarProfile**. Plugin also publishes Connected,
   OutputsRunning, ProfileActive, DetectedGame and DetectedCar properties.

The native iRacing reader remains authoritative for iRacing. The plugin
does not invent a numeric car ID if SimHub only reports a model name. For
other games the exact SimHub game ID + car ID (or full model) is the key.
If telemetry disappears, the external identity expires after six seconds;
standalone iRacing detection continues. No file is guessed by partial name.

## Build locally against your installed SimHub

Use Visual Studio with .NET desktop development and the .NET Framework 4.8
targeting pack. From the project root (PowerShell):

```powershell
.\simhub\Build-Plugin.ps1 -SimHubDir 'C:\Program Files (x86)\SimHub'
```

The script compiles against the installed SDK assemblies and packages only
our plugin DLL, this guide and the GPLv3 license under `dist`. It does not
install the plugin or redistribute any SimHub DLLs. The native EXE is built
separately using the existing Build.cmd or GitHub Actions.

This is an experimental integration until verified with live SimHub 9.13.13
and the target simulator. Controls remain in the native window for detailed
capture-point and image editing; the plugin provides launch/start/stop,
reload, telemetry status and automatic lifecycle control. No use of private
SimHub user data, third-party demo assets or undocumented raw telemetry.

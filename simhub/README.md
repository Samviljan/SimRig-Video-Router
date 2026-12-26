# SimRig Video Router — fully integrated SimHub plugin (1.2.1 preview)

For SimHub **9.13.13**, using .NET Framework 4.8 and native DirectX 11.
All display routing, point selection, image settings and profile management
are accessed from **Video Router** in SimHub. No standalone executable,
external process or network connection is required. The point selection
editor is a temporary window belonging to the integrated DLL; output video
windows appear on the two selected displays. Rendering runs on a dedicated
native worker thread, not SimHub's UI or telemetry thread.

## Installation

1. Close SimHub and the standalone Router. Keep the stable installation and
   back up your selected profile folder. Do not run both editions together.
2. Extract the plugin ZIP. Copy **SimRigVideoRouter.SimHub.dll** and the
   entire **SimRigVideoRouter** subfolder next to SimHub.exe (normally
   `C:\Program Files (x86)\SimHub`). Replace the old 1.1.0 bridge DLL.
   Keep the subfolder structure (x86 and x64 engines); the plugin
   automatically chooses the process architecture.
3. Start SimHub and enable **SimRig Video Router** under its additional
   plugins settings. Open **Video Router**.
4. Choose the capture display, FPS, destinations and **Select 4 points**
   from the plugin. Use the delayed capture option if the SimHub window
   covers the game. The crop editor is an independent, temporary topmost window in the same SimHub process. It appears on the SimHub monitor and has a taskbar entry. If needed, use Show point editor or Alt+Tab; Cancel selection closes it.
   If DXGI capture is already in use by SimHub effects, the engine attempts Windows Graphics Capture instead. Windows may show its capture indicator. If capture fails, the selection status shows the error; use borderless/windowed simulator mode. Capture fallback also applies to the live outputs.
5. Expand **Image settings** per output, select scaling and aspect ratio,
   adjust the four image sliders and press **Apply image settings**.
   Changes can be applied while outputs run.
6. Start/stop outputs directly in the plugin. Ctrl+Alt+F10 remains the
   emergency stop hotkey when available. Choose **Save default** to save
   routing/settings; choose **Save for this car** after stopping outputs.
   Manual profiles can be opened/saved from the plugin. An opened manual
   profile disables automatic selection until you explicitly re-enable it.
7. Existing profile-folder selection and car INI files are reused, including
   iRacing CarID files. Other simulator profiles use game + car identity.
   Automatic start/stop is optional. For automatic start a saved profile
   must match. Control Mapper exposes StartOutputs, StopOutputs and
   ReloadCarProfile. There is intentionally no OpenRouter action or EXE path.
8. Test switching games in SimHub. On plugin unload the engine signals
   shutdown and releases output windows and captures. On plugin reload a
   fresh native thread starts once the prior thread has stopped.

## Build locally

Install Visual Studio with .NET desktop development, .NET Framework 4.8
targeting pack, Desktop development with C++ and Windows SDK. Run from the
project root in PowerShell:

```powershell
.\simhub\Build-Plugin.ps1 -SimHubDir 'C:\Program Files (x86)\SimHub'
```

The build produces a managed plugin and both architectures of the original
native engine, packaged under dist. No SimHub SDK DLLs or user configuration
are redistributed. CI tests both DLLs' in-process startup/shutdown/restart
without GPU capture. Live SimHub, DXGI capture, multi-monitor output, and
profile transitions still require testing on the simulator PC.

Note: the integrated edition loads native code into SimHub itself. Native
graphics driver failures can affect the host process, unlike the completely
independent standalone Router. Keep the stable edition as a fallback.

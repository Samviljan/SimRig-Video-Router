# SimRig Video Router v1.2.1 preview — Windows 11 / x64

A small native Windows application for routing two independent, perspective-corrected regions of a simulator display to separate physical screens. Supports an extended Windows desktop, including NVIDIA Surround triple-display configurations and independent physical mirror or rear-camera screens. No OBS, recording, encoder, network connection or simulator code injection is required.

## Optional SimHub integration (preview)

See [SimHub plugin guide](simhub/README.md). The optional fully integrated plugin provides display selection, four-point capture, image settings, profile management and Control Mapper in SimHub, with an in-process DirectX DLL on a dedicated native thread. Normal standalone iRacing operation does not require SimHub. The stable 1.0.2 release remains recommended until this preview is tested in the simulator.

## Download

For normal use, download the `Win64.zip` asset from this repository's Releases page, extract it, and run `SimRigVideoRouter.exe`. No compiler or development tools are required for supported Windows 11 x64 PCs. Download the matching Source ZIP if you want to inspect or build the project. See `LICENSE` for GPL v3 terms and `README-PORTABLE.txt` for quick-start instructions.

## Features

- User-selectable, remembered profile folder for manual and automatic car profiles. Existing profiles can be copied without overwriting destination files.
- Automatic iRacing player-car detection through the local, read-only iRacing SDK session information (CarID). Live/replay focus on another car does not intentionally select that car's profile.
- Car-specific profiles contain both quadrilateral crops, horizontal flip and all image settings. Auto-switching updates the existing outputs without changing monitor assignments, source display or FPS.
- Per-output **Image settings...** dialog with live controls while outputs run. Save settings commits the changes; Cancel restores previous values. The controller temporarily defers auto-profile changes while image settings, corner selection or file dialogs are open.
- Three GPU scaling filters with in-menu load descriptions; independent Stretch, Fit and Fill aspect-ratio modes.
- Brightness, contrast, gamma and sharpening controls.
- All UI and documentation in English. Existing v0.1 INI files retain their points and monitor settings; new fields default to original v0.1 behavior.

## Update from an earlier version

1. Close the old Router and keep your working previous-version folder (including the old EXE) as a backup.
2. Back up `%LOCALAPPDATA%\SimRigVideoRouter` (including `cars`) and any manually saved `.ini` files. You may paste the path into File Explorer.
3. Extract the new ZIP to a **different folder**, e.g. `SimRigVideoRouter_v1.0.2`.
4. For a portable release, start `SimRigVideoRouter.exe` directly. If building from source, open `Build-and-Run.cmd`. Your existing Visual Studio Community/Build Tools installation with Desktop development with C++ and Windows SDK should suffice. The script locates the x64 compiler, builds the executable, runs geometry, settings/car parser, profile location/copy/matching and Direct3D shader compilation tests, then launches the Router. If a build error occurs, the console remains open. Include the error text in a GitHub issue.
5. The previous default configuration is read from the same local AppData directory unless you select another profile folder. Version 1.0.2 uses the same INI format and saves last-used settings on exit. The previous version will still use its original AppData folder.
6. After build, you may start `bin\SimRigVideoRouter.exe` directly. No administrator access is required.

If installing for the first time, download Visual Studio or Build Tools from https://visualstudio.microsoft.com/downloads/ and select **Desktop development with C++**, the native MSVC x64 compiler and Windows 10/11 SDK.

## First setup

1. Start iRacing Test Drive, preferably Borderless Windowed. Keep the 7680 × 1440 Surround resolution and FOV as they were.
2. Run the Router. Keep the control window on a separate desktop monitor, not on the captured display or an output screen.
3. Select the Surround display under **Game display**. Select your physical mirror and rear-camera displays as Output 1 and Output 2. Either destination can be Disabled. Start with 60 FPS.
4. Enable and position iRacing's virtual mirror. The actual in-car rear camera must be visible somewhere on the captured desktop. Router cannot generate a new rear-camera view or extract an invisible rendering texture.
5. Select **Select 4 points** for each output. The editor uses a frozen source preview. Click **Clear points**, then the corners in order: top-left, top-right, bottom-right, bottom-left. Existing corners can be dragged. Mouse wheel zooms; middle mouse pans; keys 1–4 select a corner, arrow keys move one source pixel (Shift = ten). **Fit preview** resets zoom; **Save points** saves valid corners. A green outline indicates a valid convex quad. Optional 3-second delay gives time to refocus the game before capturing.
6. Choose **Start outputs**. Stop with **Stop outputs** or Ctrl+Alt+F10 (if the global hotkey was successfully registered). If unavailable, Alt+Tab to controller. Stop before changing routing or corner points. You may adjust image settings while running.

## Image settings

Open **Image settings...** next to either output. The settings are independent. GPU shader changes are visible live on the connected output while the Router runs; **Save settings** keeps them and **Cancel** reverts. Use **Reset defaults** for the original v0.1 look.

### Filter

| Method | Visual effect | Relative shader GPU cost |
|---|---|---|
| Bilinear | Smooth interpolation, may soften details when enlarged | Very low: one hardware-filtered sample per pixel |
| Bicubic (Catmull-Rom) | Sharper interpolation, preserves more edge detail | Medium: 16 explicit texture taps per pixel |
| Lanczos3 (3-lobe) | High-detail reconstruction, may create halo/ringing near contrast edges | Higher: 36 texture taps plus filter calculations per pixel |

These are relative shader-work descriptions, not measured RTX 4090 utilization or FPS values. Actual cost depends on refresh rate, output resolution, GPU/driver, iGPU and USB display routing. A larger output cannot recover information missing from the source image. Lanczos/Bicubic are designed for enlargement; strong downscaling may still alias. AMD FSR is not part of this version; it would need a separate, validated upscaler implementation and pipeline.

### Aspect and correction

- **Stretch** (default): fills the complete destination, including perspective correction. It may change apparent proportions if the aspect ratio does not match the output.
- **Fit**: preserves the estimated aspect ratio and adds black bars where needed.
- **Fill**: preserves the estimated aspect ratio, fills the screen and center-crops surplus image content.
- For a skewed quadrilateral, physical aspect ratio is not uniquely recoverable with four points alone. Fit/Fill estimate it using the average lengths of opposite edges in source pixels; use Stretch if you want to force the destination format.
- **Brightness**: 50–150%, default 100%. Multiplies the image brightness.
- **Contrast**: 50–150%, default 100%. Adjusts contrast about mid-gray.
- **Gamma**: 0.50–2.00, default 1.00. Values above 1.0 lift midtones.
- **Sharpness**: 0–100%, default 0%. Adds a small GPU unsharp-mask edge enhancement. Non-zero sharpness adds five filtered source samples per destination pixel. Start with 10–20%; excessive sharpening highlights noise/halos.

The filter, perspective transform, aspect remap, color and sharpening are executed in the GPU pixel shader; no normal per-frame CPU image readback. The editor takes one CPU snapshot only. Windows may still transfer frames between graphics adapters or through USB display software.

## Profile folder

Stop the outputs before changing the profile folder. In the main window, click **Browse...** under **Profile folder** and select an existing writable folder (you can create a new folder in the Windows folder picker). For example, choose `C:\SimRig\Profiles`.

- The default location is `%LOCALAPPDATA%\SimRigVideoRouter`, as in earlier versions. The chosen folder is remembered per Windows user in `HKCU\Software\SimRigVideoRouter`, independently of the INI files.
- **Open profile...** and **Save profile...** start in the selected folder. You can manually navigate elsewhere without changing the configured folder.
- `default.ini` in the selected folder contains the global routing and last-used settings, loaded at startup and saved on exit. If the new folder already has that file, its valid settings are loaded when selected; otherwise the current settings are saved there.
- **Save for this car** and automatic selection use `cars\iracing_<CarID>.ini` below the same selected folder. A manually named INI can also match by a unique exact model name or SDK path, or by its stored CarID. For any filename, open the correct file and confirm the car-link prompt once.
- When switching folders, choose **Yes** to copy existing saved INIs from the old root and its `cars` subfolder, **No** to use the destination as-is, or **Cancel** to keep the current folder. Copies never overwrite existing files; originals are retained. The destination's existing default and car profiles take priority.
- Save any unsaved edits before switching: loading an existing default/car profile can change the active settings. If the folder becomes unavailable, reconnect and reselect it or choose another; the program does not fall back silently to Documents/AppData. Invalid default profiles are protected from automatic overwrite. Use a normal writable absolute Windows path (keep it shorter than around 220 characters).

## Automatic iRacing car profiles

1. Enable **Auto-select profile for detected car**. Start a Test Drive session with a car, e.g. Porsche 911 GT3 R (992).
2. Confirm **Detected: [car model] (ID ...)** near the bottom of the window. The SDK is queried once per second; a local SDK connection is required. If no own car is present, the controller keeps current settings.
3. Stop outputs for corner adjustments; refine the crop, flip and image settings for both screens. You may preview image settings live, then stop outputs to save the profile.
4. Click **Save for this car** and confirm the model. This saves both crops, flips and image settings to a model-specific profile. Existing car settings are replaced only after confirmation.
5. Join a session with another car (e.g. BMW M4 GT3). Repeat steps 2–4 once. Then return to Porsche: its saved image settings and both crops should switch automatically, without recreating outputs.
6. If a car has no matching profile, the current output settings are kept. Open the correct profile and link it, or configure and save for this car. Missing/invalid/ambiguous matches are retried every five seconds; a loaded profile is not reapplied on every poll. Do not assume the previous car's camera crop is correct.
7. To import a manual profile for the detected car, open it with **Open profile...** while stopped. With auto mode enabled and a live car detected, confirm **Link profile to detected car** to create the stable CarID-specific copy. This prompt also appears after manually saving a profile. Choose No to keep the current manual settings without changing the saved car association. Alternatively use **Save for this car**. Opening a full manual profile can change routing; automatic car switches and opening a CarID-only INI preserve routing. You can turn auto-select off at any time.

Automatic selection checks the selected folder and its immediate `cars` subfolder only. Search priority is:

1. `cars\iracing_<CarID>.ini` (the canonical file created by Save for this car).
2. A root-level `iracing_<CarID>.ini`.
3. INI with an explicit matching `[Car] ID`.
4. A unique filename matching the full detected car model name or SDK car path, ignoring ASCII case, spaces and punctuation.

A contradictory explicit ID or numeric filename is never accepted. Multiple equally ranked matches require a manual link; partial/fuzzy model names are not used. `default.ini` is never treated as a car profile. A successful automatic switch shows the loaded filename. Toggle auto-select off/on to reload the current car explicitly.

Canonical profiles use `<selected profile folder>\cars\iracing_<CarID>.ini`. General monitor routing and last-used settings remain in `<selected profile folder>\default.ini`. These files stay local. Save/Open profile remains available for full manual profiles and backups. Current state is saved on exit; a new/unknown car retains the last used look until you configure or open a profile. No automatic support for LMU, ACC or AMS2 car identification in v1.0.2; manual routing works with their visible desktop images.

## Implementation / developer notes

- `src/main.cpp`: Windows native interface, DXGI Desktop Duplication, single D3D11 source texture, two swapchains, profile storage and live image dialog.
- `src/profile_paths.h`: shared profile path construction and non-destructive INI copy.
- `src/car_profile_match.h`: deterministic matching, ambiguity handling and automatic-switch retry state.
- `src/geometry.h`: convex four-corner validation + projective homography.
- `src/image_settings.h`, `src/image_shader.h`: image settings/fit math and GPU filters.
- `src/car_info.h`, `src/iracing_reader.h`: independent parser of relevant iRacing session YAML and read-only Windows shared-memory reader. Detects own driver using DriverInfo.DriverCarIdx and the corresponding Drivers CarIdx record's CarID and CarScreenName. Does not read simulator process memory, issue game commands or require SDK redistributable DLL.
- Documentation used: https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/desktop-dup-api ; https://sajax.github.io/irsdkdocs/yaml/driverinfo.html ; public SDK header layout https://github.com/vipoo/irsdk/blob/master/irsdk_defines.h .
- `Build.cmd` builds the program and runs tests. `CMakeLists.txt` and optional GitHub Actions Windows workflow are included; see `RELEASING.md` for the release workflow.

## Validation and known limitations

- Version 1.0 promotes the v0.2 functional baseline following the project maintainer's successful simulator testing, including iRacing car detection and automatic car-specific settings loading. No rendering, capture, telemetry or profile logic was changed for the promotion; the changes are version labels, Windows file-version metadata and documentation.
- Version 1.0.1 changes profile location management only. Portable C++17 tests cover geometry, car parsing, image settings, profile paths, non-destructive profile copy, deterministic car matching and retry/switch state. The Windows build also compiles GPU shaders. Check the Actions tab for build results and test the new folder picker on the target Windows computer. A long-duration stability test and a controlled performance comparison with OBS have not yet been completed.
- Version 1.0.2 extends automatic profile resolution to exact model filenames and explicit CarIDs, with a manual linking prompt. Test the actual iRacing car transitions on the target PC.
- The first saved car profile requires a live iRacing connection and a valid player CarID. Telemetry API changes or session transitions may delay detection. Actual update is typically at next one-second poll, not guaranteed instantaneous; auto changes are deferred while editing.
- Desktop Duplication captures desktop content, not a separate in-engine video stream. Notifications over the selected area are captured too. The game must draw both intended views. A rotated 90/270-degree **source** is not supported; rotated destinations are allowed. Borderless mode remains recommended.
- Performance is not measured. Run the same replay three times: no Router, Router Bilinear, Router Bicubic/Lanczos. Measure 1% lows, frame time, GPU 3D/Copy and CPU load rather than judging by filter tap count alone.
- For a new release, first verify one display, then both displays; check Fit/Fill, all image sliders, hotkey, loss/recovery, Porsche -> BMW -> Porsche and a car without a profile. Confirm the original 7680 × 1440 driving view remains intact. Also test choosing a new folder, copying existing car profiles, restarting the program, reopening/saving a manual profile and switching between two cars.

## License

Copyright (C) 2026 Samviljan. Distributed under the GNU General Public License, version 3 only (GPL-3.0-only). See `LICENSE`. This software is provided without warranty. SimRig Video Router is an independent utility and is not affiliated with any simulator or display manufacturer.

# SimRig Video Router — release history

## 1.2.1 integrated SimHub preview
- Point editor opens as an independent topmost window on the SimHub display, with a taskbar entry and Show point editor / Cancel selection controls.
- Native capture falls back to Windows Graphics Capture when DXGI capture is unavailable or no initial frame arrives. The system capture indicator is retained.
- Selection diagnostics appear near both selection buttons; automatic start/stop no longer interferes with manual point selection.
- Still requires real fullscreen/borderless and GPU testing.

## 1.2.0 integrated SimHub preview

- Complete SimHub configuration page, without launching a Router EXE.
- Dedicated in-process DirectX worker DLL for x64 and x86 SimHub hosts.
- Native engine lifecycle smoke test; live simulator testing still required.
- Existing image settings, car identities and profile folder preserved.

## 1.1.0 preview

- Optional SimHub 9.13.13 plugin and local desktop message protocol.
- Game/car identity profiles for SimHub-supported games, native iRacing profiles retained.
- Optional automatic launch/start/stop, status properties and Control Mapper actions.
- Preview: real SimHub/simulator compatibility and performance must be tested.

## 1.0.2 — 2026-12-20

- Fixed automatic profile resolution when a detected car's profile was stored as a manual INI rather than a canonical CarID file.
- Search the selected folder and its cars subfolder: prefer the existing CarID file, then a root-level CarID file, explicit stored CarID, or a unique exact model-name/SDK-path match. Never use partial names or silently choose between ambiguous matches.
- Offer an explicit CarID association when manually opening or saving a profile with auto mode enabled and a live detected car. The original manual file is preserved.
- Retry missing, invalid or ambiguous matches after five seconds, and reevaluate on car changes or reconnects; loaded profiles are not repeatedly reapplied during editing.
- Show the actual automatically loaded filename and clearer missing/ambiguous status messages. Global display routing stays unchanged on automatic switches and when manually opening a CarID-only INI.

## 1.0.1 — 2026-12-20

- Added a persistent, user-selectable profile folder shared by manual profile dialogs, automatic iRacing car profiles and last-used settings.
- Both Open and Save dialogs explicitly start in the selected directory rather than Windows' recent Documents directory.
- Optional non-destructive copy of existing manual/default/car INI files when changing folders; destination files are never replaced during migration.
- Missing folders and invalid default profiles are reported rather than silently saving to another location.
- Existing profile format, graphics pipeline and car detection are unchanged.

## 1.0.0 — 2026-12-20

First stable-baseline release, based on the working v0.2 implementation and the maintainer's simulator validation.

- Release label and Windows executable file/product version updated to 1.0.0.
- The English documentation describes the release and the validated workflow.
- No changes to capture, GPU rendering, image processing, iRacing telemetry or profile data format.
- Existing source/destination settings and car profiles are compatible; no migration is required.

Confirmed on v0.2: operation of the application, iRacing car recognition, and correct automatic loading of car settings. The 1.0.0 GitHub Actions Windows build and simulator test succeeded. Long-duration stability and OBS performance benchmarking are pending.

## 0.2 — 2026-12-19

- iRacing player-car detection through read-only SDK shared memory.
- Automatic car-specific crop, flip and image-setting profiles.
- Independent brightness, contrast, gamma and sharpening controls.
- Bilinear, Bicubic and Lanczos3 GPU filters with load descriptions.
- Stretch, Fit and Fill scaling modes.
- English interface and documentation; additional parser, settings and shader-compilation tests.

## 0.1 — 2026-12-18

- One captured desktop source and two separately routed display outputs.
- Four-corner crop editor and projective perspective correction.
- Direct3D 11 GPU rendering, DXGI Desktop Duplication, 30/60/120 FPS targets, horizontal flip and manual INI profiles.

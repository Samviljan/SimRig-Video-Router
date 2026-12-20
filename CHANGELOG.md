# SimRig Video Router — release history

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

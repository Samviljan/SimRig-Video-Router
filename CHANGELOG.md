# SimRig Video Router — release history

## 1.0.0 — 2026-12-20

First stable-baseline release, based on the working v0.2 implementation and the maintainer's simulator validation.

- Release label and Windows executable file/product version updated to 1.0.0.
- The English documentation describes the release and the validated workflow.
- No changes to capture, GPU rendering, image processing, iRacing telemetry or profile data format.
- Existing source/destination settings and car profiles are compatible; no migration is required.

Confirmed on v0.2: operation of the application, iRacing car recognition, and correct automatic loading of car settings. The 1.0 source package still requires a local Windows build. Long-duration stability and OBS performance benchmarking are pending.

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

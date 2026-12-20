SIMRIG VIDEO ROUTER — PORTABLE WINDOWS x64
==========================================

Copyright (C) 2026 Samviljan
Licensed under the GNU General Public License, version 3 only.
See LICENSE for the complete license and warranty disclaimer.
The corresponding source and build scripts are available from the same GitHub release.

INSTALL / RUN
-------------
1. Extract the complete Win64 ZIP into a folder of your choice.
2. Start SimRigVideoRouter.exe. No Visual Studio, compiler, OBS or separate
   setup program is required on a standard supported Windows 11 x64 system.
3. Start your simulator. Borderless Windowed mode is recommended.
4. Select the Windows game display and one or two different target monitors.
5. Use Select 4 points to define each clockwise quadrilateral: top left,
   top right, bottom right, bottom left. Zoom with the wheel; drag corners.
6. Choose Image settings to adjust scaling, aspect, brightness, contrast,
   gamma and sharpness. Bilinear is the lowest GPU-load starting point.
7. Start outputs. Stop with Ctrl+Alt+F10, or Stop outputs in the controller.

IRACING PROFILES
----------------
Enable Auto-select profile for detected car, enter an iRacing session, adjust the
crops/settings, stop the outputs, then choose Save for this car. The Router
loads that car's saved crop and look automatically next time. Monitor routing
and maximum FPS remain global. Manual profiles work in other simulators too.

Auto-select also accepts a uniquely matching full car model filename or
SDK car path in the selected folder or its cars subfolder. It never uses
partial names. If a match is missing or ambiguous, Open profile..., choose
the correct INI and confirm Link profile to detected car. This creates a
CarID-specific copy without changing the original. With auto mode enabled
the same link prompt appears after manual Save. Missing or invalid
profiles are retried every five seconds. The status shows the loaded file.

PROFILE FOLDER
--------------
Stop outputs and use Browse... under Profile folder to select a writable
folder. The previous default location is:
%LOCALAPPDATA%\SimRigVideoRouter

The chosen folder is remembered for this Windows user. Save/Open profile
dialogs start there; automatic car profiles are stored in the cars
subfolder and last-used settings in default.ini. Choose Yes when changing
folders to copy existing INIs without overwriting destination files, or
No to use only the destination settings. Save unsaved edits first.
Original files remain in place. If the folder is unavailable, choose
another folder or reconnect and reselect it. No silent fallback to Documents.


SIMHUB PREVIEW
--------------
The optional integrated SimHub plugin is distributed separately and does not
require this EXE. Close this EXE before using the integrated plugin. See simhub/README.md in
the corresponding source archive for installation and testing. The native
Router remains fully independent.

REQUIREMENTS AND NOTES
----------------------
Windows 11 x64, a Direct3D 11-compatible GPU/driver, extended desktop displays.
The software captures visible desktop regions, not hidden game-render textures.
It does not inject code into the simulator or create new camera views.
GPU/CPU performance depends on settings, resolution and hardware. This release
is unsigned unless separately signed by the publisher. Download only from a
trusted source and verify the provided SHA-256 checksum before running it.

SimRig Video Router is an independent utility, not affiliated with any simulator
or display manufacturer. Product names belong to their respective owners.

# FRF PicoDriveGUI — standalone AmigaOS launcher

PicoDriveGUI is a **separate AmigaOS 3.x 68020+ native GadTools program**. It does not modify the emulator executable. It opens on Workbench, selects a Mega Drive ROM and an installed PicoDriveRGB executable, lets you configure every v0.2.21 CLI option, and starts the emulator. When the game exits, the launcher window returns.

**v0.3 hardware-testing build.** AmigaOS 68k cross-compile/link, host layout audit and host command-generator tests passed (49 selectable settings). Workbench rendering, ASL file selection and actual ROM launch still require physical Amiga/Emu68 verification. No ROMs are distributed.

## Installation

Copy **PicoDriveGUI** and **PicoDriveRGB_v0.2.21_JOYFIX** to the same Amiga directory (or select the executable from its actual location). Run PicoDriveGUI from the CLI, or launch it from Workbench after providing a suitable icon. Click **Browse ROM...** to choose an .md/.bin/.gen game, then **Play Game**. Both controls are always visible. Use **Choose emulator** if the executable is not found.

The new single-column settings layout has four named page buttons (Video, Performance, Controllers, Audio), an active-page marker, measured label widths and wide cycle gadgets. It fits 640x256 native PAL using Topaz 8, and uses a wider layout with the measured desktop font on suitable RTG screens. It verifies actual window borders before presenting the GUI. It uses GadTools and asl.library; no MUI or Reaction dependencies.

### Pages

- **Video**: HAM6, HAM8, AGA 64/128/256, RTG; RTG native/1280x720; integer scale auto/1x–4x; scanlines off/25/50/75%; windowed RTG; HAM6 double buffering.
- **Performance**: renderer accurate/good/fast; frameskip off/auto/manual; frameskip threshold 20/25/33/40/50/60; FRF ARM coprocessor on/off.
- **Input**: Mega Drive 3/6-button pad; joystick backend auto/direct/lowlevel/gameport; physical Amiga port 2/1; joystick debug.
- **Audio**: audio enabled/disabled; 44100/22050 Hz.

The ROM and emulator paths remain visible on every page. **Save settings** writes `PicoDriveGUI.prefs` beside the launcher. **Reset defaults** resets settings (but retains the selected paths). **Play Game** closes the launcher window, runs PicoDriveRGB, then restores the launcher when PicoDrive exits (ESC or Ctrl+C). The launcher uses synchronous AmigaDOS SystemTags with valid input/output streams; Workbench launches open a console if needed. The launch command is logged to the CLI for troubleshooting. The selected ROM and executable must be existing files.

The GUI does not yet offer game-library artwork, an on-screen FPS meter, or an explicit RTG 60 Hz selection because those features are not present in the v0.2.21 emulator CLI.

## Build

```sh
./gui/build.sh
```

Or build to an explicit destination:

```sh
./gui/build.sh /home/fff2025/Downloads/PicoDriveGUI_v0.3
```

Run the host command-generation regression test with `python3 tests/test_gui_launch.py` and `python3 tests/test_gui_layout.py`.

Requires the AmigaOS cross compiler at `/opt/amiga/bin/m68k-amigaos-gcc` (or set `AMIGA_CC`).

## Astra 6.2 review

Two authenticated Guardian consultations recommended measuring actual font widths, one setting per row, clear page buttons, larger cycle controls, native/RTG layout preflight, safe message reply and window teardown, and checking actual Intuition borders. These were incorporated. The host geometry audit covers 640x256, 800x600, 1024x768 and 1280x720; it is not a substitute for a real Workbench rendering test.

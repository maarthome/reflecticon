# My adaptions to reflecticon (branch `My_Adaptions`)

Fork: `maarthome/reflecticon` of `joelanders/reflecticon`. Goal: the Lexicon 224 as an LV2 plugin
on a Raspberry Pi 5 (aarch64, Debian trixie), for the Zynthian and the pi-Stomp, with its factory
programs as presets and a hardware-style X11 GUI. The other machines still build on request.

## What is changed

| Area | Where | What it does |
|---|---|---|
| LV2 format | `shared/juce/kit.cmake`, `224/juce-plugin/CMakeLists.txt` | LV2 is added to the formats on Linux. `-DLEXPLUG_FORMATS=LV2` / `-DKIT_FORMATS=LV2` build only LV2; `-DKIT_EDITOR_SHOTS=OFF` skips the kit's test tools. URIs: `https://github.com/maarthome/reflecticon/<ProductName>` |
| 224 presets | `224/juce-plugin/plugin/PluginProcessor.cpp` (`ensure_presets`, `setCurrentProgram`) | The factory programs (each variation one preset) of the firmware set found at start are the plugin's programs, so the LV2 bundle lists them as presets and the Zynthian shows them in its preset menu. Loading one loads the program, then its variation |
| 224 hardware panel | `224/juce-plugin/editor/hardware_panel.*`, `plugin/PluginEditor.*` | The X11 GUI opens on a front panel drawn after the firmware's own control head (224, 224X or the 224XL's LARC), 800 x 480 and scalable. SETUP shows the original full editor (ROM sets, outputs, all pages); PANEL goes back |
| ROM drop folder (kit machines) | `shared/juce/kit_processor.cpp/.hpp` | Hosts without a file chooser find the ROMs in `~/.config/<ProductName>/roms`. The 224 already had this: `~/.config/Reflexion224/roms` |
| Build + deploy script | `build-lv2-pi.sh` | Updates, copies the ROMs, builds the 224 (or `--machines`), writes the preset list, installs to `~/.lv2`, deploys to the Zynthian / pi-Stomp |

## The 224 panel

| Firmware | Control head | Buttons |
|---|---|---|
| 224 (v3.2, v4.3, v4.4) | front panel | PROGRAM 1-6 load the factory programs; 7 = MODE ENHANCEMENT, 8 = DECAY OPTIMIZATION (LEDs); SHIFT = the DIFFUSION page |
| 224X v8.1 | front panel | CALL = program list; PROGRAM 1-8 = variation; IMED = next page |
| 224XL v8.1A / v8.21 | LARC | BANK- / BANK+ / PROG- / PROG+; V1-V8; PAGE- / PAGE+; DYN DECAY, MODE ENH, DECAY OPT, MUTE |

Six faders follow the page's six parameters; INPUT (dB) and MIX (dry/wet) are the plugin's own.
Touch the red display for the full program list.

## Presets

The preset list is fixed when the bundle is made (LV2 presets live in `manifest.ttl`), from the ROMs
the build Pi finds. So: put the ROMs on the build Pi (`--roms` does that), and build again after
changing to another firmware set. If the ROMs are only on the Zynthian, give the firmware set's
catalog with `--presets HASH`:

| Catalog hash | Control head | Programs |
|---|---|---|
| `eb3a7a765a703ece` | LARC (224XL) | 22 |
| `fe6fd343357b73f0` | LARC (224XL) | 18 |
| `f9fea5a506d9816d` | front panel (224X) | 17 |
| `b9eedc4b2c599a55` | front panel (224) | 6 |
| `90b0c38075310544` | front panel (224) | 6 |
| `df8e8a9842ccb188` | front panel (224 v3.2) | 6 |
| `89a6e0f0e45732b5` | front panel (224) | 5 |

With the ROMs loaded, the full editor (SETUP) shows which set runs.

## Build and deploy

```
cd ~/git/reflecticon
JOBS=4 ./build-lv2-pi.sh --roms ~/roms --zynthian       # 224 + ROMs (~/roms/224/) to the Zynthian
JOBS=4 ./build-lv2-pi.sh --roms ~/roms --deploy         # the same to the pi-Stomp
JOBS=4 ./build-lv2-pi.sh --presets eb3a7a765a703ece --zynthian   # no ROMs on this Pi
JOBS=4 ./build-lv2-pi.sh --machines all                 # every machine
```

On the Zynthian: enable Reflecticon224 in the web config's LV2 plugin list and restart the UI. The
presets are in its preset menu; the panel is the plugin's native GUI (shown over VNC).

## Notes

- The plugins' parameters are LV2 patch properties (JUCE's LV2 wrapper), not control ports.
- Audio: stereo in, stereo out.
- No ROM bytes are in the repository or the plugins: bring your own.

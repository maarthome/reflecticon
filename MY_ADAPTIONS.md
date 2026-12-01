# My adaptions to reflecticon (branch `My_Adaptions`)

Fork: `maarthome/reflecticon` of `joelanders/reflecticon`. Goal: the Reflecticon reverbs as LV2
plugins on a Raspberry Pi 5 (aarch64, Debian trixie), for the pi-Stomp (MOD-UI) and the Zynthian.

## What is changed

| Area | Where | What it does |
|---|---|---|
| LV2 format | `shared/juce/kit.cmake`, `224/juce-plugin/CMakeLists.txt` | LV2 is added to the formats on Linux. `-DKIT_FORMATS=LV2` / `-DLEXPLUG_FORMATS=LV2` build only LV2; `-DKIT_EDITOR_SHOTS=OFF` skips the test tools. URIs: `https://github.com/maarthome/reflecticon/<ProductName>` |
| ROM drop folder | `shared/juce/kit_processor.cpp/.hpp` | Hosts without a file chooser (MOD-UI, Zynthian) find the ROMs in `~/.config/<ProductName>/roms`. The 224 already had this: `~/.config/Reflexion224/roms` |
| Build + deploy script | `build-lv2-pi.sh` | Updates, builds the LV2 bundles, installs to `~/.lv2`, optionally copies ROMs and deploys to the pi-Stomp / Zynthian |

## Plugins

| Machine | Bundle | ROM folder |
|---|---|---|
| Lexicon 224 | `Reflecticon224.lv2` | `~/.config/Reflexion224/roms` |
| Klark Teknik DN780 | `ReflecticonDN780.lv2` | `~/.config/ReflecticonDN780/roms` |
| AMS RMX16 | `ReflecticonRMX16.lv2` | `~/.config/ReflecticonRMX16/roms` |
| AMS DMX 15-80s | `ReflecticonDMX1580.lv2` | `~/.config/ReflecticonDMX1580/roms` |
| Ursa Major StarGate 323 | `ReflecticonSG323.lv2` | `~/.config/ReflecticonSG323/roms` |
| Quantec QRS | `ReflecticonQRS.lv2` | `~/.config/ReflecticonQRS/roms` |
| Ursa Major SST-282 | `ReflecticonSST282.lv2` | `~/.config/ReflecticonSST282/roms` |
| Eventide SP2016 | `ReflecticonSP2016.lv2` | `~/.config/ReflecticonSP2016/roms` |

Bring your own ROMs: without them a plugin loads but stays silent. The ROMs go in the home folder of
the user the host runs as (`pistomp` on the pi-Stomp, `root` on the Zynthian).

## Build and deploy

```
cd ~/git/reflecticon
JOBS=4 ./build-lv2-pi.sh                                # update, build all, install to ~/.lv2
JOBS=4 ./build-lv2-pi.sh --machines "qrs sp2016"        # only some machines
JOBS=4 ./build-lv2-pi.sh --roms ~/roms --deploy         # also ROMs (~/roms/qrs/, ~/roms/224/, ...) and the pi-Stomp
JOBS=4 ./build-lv2-pi.sh --roms ~/roms --zynthian       # also ROMs and the Zynthian
./build-lv2-pi.sh --deploy-only                         # only copy the last build to the pi-Stomp
```

## Notes

- The plugins' parameters are LV2 patch properties (JUCE's LV2 wrapper), not control ports.
- Audio: stereo in, stereo out.

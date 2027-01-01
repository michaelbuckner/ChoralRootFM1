# ChoralRoot VST3 for Windows

Play a root with one hand, shape the chord with the other, or feed single notes from a MIDI clip. ChoralRoot runs the FM-1 0.47 firmware inside a stereo Windows x64 instrument. It sends generated notes through its VST3 MIDI output even when its own audio is off.

## Start in Live

1. Put the complete **ChoralRoot.vst3** folder in a VST3 location Live scans. Keep its Contents folder intact. The per-user installer uses `%LOCALAPPDATA%\Programs\Common\VST3\ChoralRoot`.
2. In **Settings > Plug-Ins**, enable **Use VST3 Plug-In Custom Folder** and browse to that parent folder. If you already have a custom location, copy the bundle into that location instead. A system-wide install in `C:\Program Files\Common Files\VST3` uses **Use VST3 Plug-In System Folders** and may require administrator rights. Keep one active copy. Rescan.
3. Find **ChoralRoot** in **Plug-Ins**, put it on a MIDI track and arm that track. Choose **Play**. With the default **Auto** and **Key Mode** on, C3 (MIDI 60) plays C3, E3 and G3. The initial sound is FM6 Tine EP.

### Use Massive, Kontakt, a rack or a sampler

1. On track 1 set ChoralRoot's **Audio** to **MIDI only** and **MIDI Out** to **Performance**. Leave the device and track enabled.
2. Create a second MIDI track. Load Massive, Kontakt with a playable patch, or another instrument on it.
3. On track 2 show In/Out. In the top **MIDI From** chooser select track 1. In the chooser directly below it select the **ChoralRoot** plug-in. Set **Monitor** to **In**. Play or sequence the first track. The receiving track should now play the generated notes.
4. Arm track 2 to record the generated MIDI. After recording, switch its monitoring to **Auto** and disarm it to hear the recorded clip.

You can leave **FM-1 + MIDI** selected to layer both sounds. Live merges routed channels, so use the **MIDI Out** selector to choose a stream. **Performance** follows the strum, arp or pattern. **Raw chord** plays the complete voicing. **Bass** sends the bass only, and **Both** combines it with the performance. Turn **Bass** on for bass notes. The receiver and its presets stay in Live.

See Ableton's [MIDI output routing](https://help.ableton.com/hc/en-us/articles/209070189-Accessing-the-MIDI-output-of-a-VST-plug-in) and [Windows VST3 setup](https://help.ableton.com/hc/en-us/articles/209071729-Using-VST-plug-ins-on-Windows).

## Playing

- **All roots** lets the entire keyboard trigger roots at their incoming velocities. **Auto** follows the selected scale. For chromatic manual chords turn Key Mode off and pick Dim, Min, Maj or Sus. The four extension buttons add 6, minor 7, major 7 and 9. For hardware-style gestures, leave the chord buttons on Auto with no extensions.
- **FM-1 keys** maps MIDI 53–79 onto the physical keybed. F2 through B2 control chord type and extensions in the default layout. Hold G#2 and play C3 for C minor. Hold G#2 and A#2 together for Sus. The other MIDI notes still act as roots. The on-screen keyboard follows the hardware layout, including the Classic option and layer shortcuts.
- **Simple** applies changes to the next chord. **Advanced** also lets you reshape held roots. **Free** can recall the last root. Drag the numeric fields, scroll over them or double-click to reset. Shift-drag for finer increments. Change **Engine** and use the arrows beside the patch name to audition sounds.
- **Panel** exposes the original buttons, display, LED states and eight rotaries. Hold a button for its layer, or right-click to pin it and click again to release it. Drag vertically or scroll on a rotary. **Home** returns to the main view. **Oct −** backs out and **Oct +** confirms in menus. **Opt** is GLO, **Key** is SEL, **Bass** is ENV and **Perf** is ARP in the [hardware manual](../docs/MANUAL.md).
- To record a loop, tap **Rec**, play and release a chord, then tap **Rec** again. **Play** stops or restarts the loop. Finish recording before saving your Live Set. A completed take and the firmware's saved data travel with each instance. **Panic** releases output notes and stops the loop.
- Live supplies tempo, rounded to the firmware's 20–300 whole BPM range. Arps and loops start from their triggers. The plug-in follows tempo and releases notes on transport stop. It does not chase Live's song position. The internal synth uses 128-frame blocks at 44.1 kHz, converted to the host rate. Immediate all-roots MIDI gestures preserve their input sample offsets.

## Build from source

Use native Windows x64, PowerShell 7.4+, Python 3.14 with pip, Visual Studio 2026 Build Tools with Desktop development with C++, the Windows SDK and CMake. Run from the repository root.

```powershell
.\vst\build.ps1
# Optional offline integration test and per-user installation
.\vst\build.ps1 -Receiver 'C:\Program Files\Common Files\VST3\Massive.vst3' -Install
```

The first run downloads the pinned compiler, WABT and JUCE archives and Python build dependencies into the ignored build directory. The script verifies the archive hashes. The output is `build\native\ChoralRoot_artefacts\Release\VST3\ChoralRoot.vst3`. To install an existing build in a different location, run `.\vst\install.ps1 -Folder 'D:\Your VST3 Folder'`. Close instances before updating.

**Probe** loads that bundle through a separate VST3 host. It checks exact notes and offsets, release ownership, latch, modifier keys, silent MIDI-only output, state restore, independent instances, host tempo, transport stop, raw and bass streams and audio from all seven engines. An optional receiver must start with a sounding preset. The test renders in memory. **Preview** renders the editor at three sizes and tests the panel, looper, sound recall and panic. Neither test edits Live's preferences or needs an audio device.

For an independent headless check, install [pluginval](https://github.com/Tracktion/pluginval) and build the [Steinberg SDK validator](https://github.com/steinbergmedia/vst3_public_sdk/tree/master/samples/vst-hosting/validator). With both executables on the path, run the following from the repository root. Check for a zero validator exit code in the output as well as the final pluginval result.

```powershell
$bundle = (Resolve-Path 'build/native/ChoralRoot_artefacts/Release/VST3/ChoralRoot.vst3').Path
pluginval.exe --skip-gui-tests --vst3validator (Get-Command validator.exe).Source --strictness-level 10 --random-seed 2791 --sample-rates '44100,48000,88200,96000,192000' --block-sizes '32,64,127,128,256,512,1024,2048' --validate $bundle
```

## Implementation and credits

[Upstream ChoralRoot FM-1](https://github.com/Quixotic7/ChoralRootFM1/tree/173ae225efe0ccd14572d59a7b3c9988d6ab9b24) supplies the actual engine, synths, effects, sequencer and panel. The build compiles the single-threaded emulator in `tools/emu/wasm` with WASI SDK 35, then WABT 1.0.42 translates it to C for MSVC. Each processor owns its own emulated memory and flash. No browser, firmware flashing, physical FM-1, plug-in scanning inside the instrument or external runtime service is required. Hardware ports, firmware updates and editor SysEx transfers are outside this VST3 interface.

The plug-in is GPL-3.0-only. See [LICENSE](../LICENSE), [upstream notices](../LICENSING.md), [JUCE 7.0.12](https://github.com/juce-framework/JUCE/tree/7.0.12) and its included VST3 SDK under their GPLv3 options, [WABT](https://github.com/WebAssembly/wabt/tree/1.0.42) under Apache-2.0 and the [WASI runtime sources](https://github.com/WebAssembly/wasi-sdk/tree/wasi-sdk-35). Third-party instruments, presets from the receiving track and Live are separate installations.

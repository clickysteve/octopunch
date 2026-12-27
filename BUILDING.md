# Building Octo Punch

Needs CMake, Ninja and Xcode's command line tools. JUCE is not vendored; link a JUCE 8 checkout (8.0.12 is what CI uses):

```bash
ln -s /path/to/JUCE JUCE
```

## Dev build

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
```
```bash
cmake --build build
```

This copies the plugins to `~/Library/Audio/Plug-Ins`. Add `-DOP_COPY_PLUGIN_AFTER_BUILD=OFF` if you'd rather it didn't,
and `-DCMAKE_OSX_ARCHITECTURES=arm64` for a quicker build.

## Tests

```bash
cmake --build build --target EngineTests ProcessorTests GridTheoryTests HostTests OctoPunch_VST3
```
```bash
tools/check.sh
```

| | |
|---|---|
| `EngineTests` | Timing to the sample, choking, variations, sample rates; that nothing is allocated on the audio thread; random abuse; speed. |
| `ProcessorTests` | Loading, kits, projects whose samples have been deleted, outputs, shuffling, the window in every skin, kits from other applications, the builder, chopping, and a pretend Launchpad. Name some tests to run only those: `build/ProcessorTests strangers launchpads`. |
| `GridTheoryTests` | Grid Theory's real sequencer playing Octo Punch. Only there if its source is in `../grid-theory` (or `-DOP_GRID_THEORY=`). |
| `HostTests` | Opens the finished VST3 as a DAW would. |
| `tools/check-kit.mjs` | slopfactory-core reads a kit written here, and the other way round. Needs a built checkout in `../slopfactory-core` (or `OP_SLOPFACTORY_CORE`). |

`auval -v aumu OctP Amfs` checks the AU once it is installed.

`cmake --build build --target Snapshot`, then `build/Snapshot <folder> [scene ...]`, draws the window to PNGs without opening one.
`build/Snapshot . bench` times a frame. `build` is the kit builder; `OP_KIT` and `OP_CRATE` say which kit and folder to put in it. `chop` takes apart the loop in `OP_LOOP` and prints what it found. For another skin, put its number first and a page last: `1:groove:2` is Fight night's mixer, `1:bench` its speed,
and `1:strip` one punch, frame by frame.

## How it fits together

- `Arms.h` holds the ten drums: notes, names, colours, and which of the eight arms reaches for the ride and the crash. They are Grid Theory's default lanes; change them together. The ride and the crash are last, so that nothing automation knows by number moves.
- `Engine` is everything on the audio thread. It never allocates, locks or waits. Sounds reach it through `Shelf`, which also makes sure they are deleted somewhere else.
- `KitFile` reads and writes slopfactory-core's kit format. A DAW project is the same thing with a little more in it.
- `Stage` is the drummer. It reads a few atomics that the engine leaves out for it, and draws on a thread of its own, so neither the audio nor the host's window waits for it.
- `Painted` is the part of a drummer that does the drawing on another thread. `Skin.h` has what every skin shares (its controls, and `Scene`, which notices hits); `Sheet` and `Fight` are the skins. A new one says where the controls go and how a bar is drawn.
- `Builder` is the kit builder, which lies over whichever skin is on.
- `Chop` takes a break apart: it finds the hits, sorts the slices and writes the rhythm. `Chopper` is the window for it. Slices are judged against the rest of their own loop, by what each hit adds to what was still ringing.
- `LaunchpadProtocol.h` is Grid Theory's, byte for byte where it matters: it has been run on a real Mini [MK3]. In `Launchpad`, `PadSurface` decides what the pads mean and `LaunchpadHub` looks after the device, which it opens itself and not through the DAW. Hits go to the engine straight from the MIDI thread; everything else waits for the next frame.
- `Mixer` is the other half of the window, and `Controls.h` the knobs and menus that both halves use.
- `OutputStage.h` comes from Loop Saboteur. There is one for each arm and one for the master.

## Release: signed and notarised installer

`Octo_Punch_<version>.pkg` holds the AU, VST3 and CLAP (universal, macOS 12 or later). The version lives in `CMakeLists.txt`.

On your Mac, with both Developer ID certificates in the login keychain. A notarytool profile belongs to the team, not
the app, so Loop Saboteur's works here:

```bash
OP_NOTARY_PROFILE=LOOPSAB_NOTARY tools/package-macos.sh
```

`--no-notarize` signs and packages only; `--skip-build` repackages `build_release/`. Output lands in `dist/`.

### From GitHub

Same as Grid Theory. Nothing builds on push. Actions > build checks Linux and Windows (macOS if ticked). Pushing a tag
that matches the version builds everything and publishes a release, marked pre-release if the tag has a suffix:

```bash
git tag v0.1.0-beta.1 && git push origin v0.1.0-beta.1
```

It needs Grid Theory's repository secrets: `MACOS_CERTS_P12`, `MACOS_CERTS_PASSWORD`, and either `NOTARY_KEY_P8`,
`NOTARY_KEY_ID`, `NOTARY_ISSUER_ID` or `NOTARY_APPLE_ID`, `NOTARY_APP_PASSWORD`, `NOTARY_TEAM_ID`.

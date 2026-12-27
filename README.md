# Octo Punch

Ten drums. Eight arms. One drummer.

A sample-based drum machine for your DAW (AU, VST3, CLAP and standalone), played by an octopus. Throw your own sounds at
it, connect a sequencer, and it hits each drum when its note arrives. Eight arms have a drum each, and share the ride and the crash. It has no sequencer of its own: that's what
[Grid Theory](https://github.com/clickysteve/grid-theory) is for, and the two fit together with nothing to set up.

![Octo Punch](docs/octo-punch.png)

**[The manual](docs/MANUAL.md)** · **[Building it](BUILDING.md)**

## Start here

1. Put Octo Punch on an instrument track. It starts with a kit loaded, so any drum pattern makes a noise straight away.
2. Drop a sample on a drum, or ten at once on the octopus: it reads the file names and hands them out.
3. Or press **FOLDER**, choose where your samples live, and press **SHUFFLE** until you like it. Lock the arms you want to keep.

## With Grid Theory

Set an Act to drums and send its MIDI to Octo Punch. All ten of Grid Theory's default lanes land on the right drum:

| Lane | Note | Drum | | Lane | Note | Drum |
|---|---|---|---|---|---|---|
| Kick | 36 | KICK | | Tom-R | 45 | TOM R |
| Snare | 38 | SNARE | | FX | 48 | FX |
| HH-C | 42 | HAT | | Clap | 39 | CLAP |
| HH-O | 46 | OPEN | | Crash | 49 | CRASH |
| Tom-L | 41 | TOM L | | Ride | 51 | RIDE |

The kit menu can also add Octo Punch to Grid Theory's instrument list, so its CC lanes are called Punch, Squeeze, Ink, Dive and so on.

## What each drum can do

Up to eight variations, played in turn, at random or by velocity, each with its own start, end, level and tuning · loudness matching · reverse · pitch, attack, decay · filter,
drive, crush · random pitch and start · choke groups · overlap · one-shot, held or looped · mute, solo, lock · two MIDI notes ·
its own stereo output

## Skins

Five looks for the same instrument: under the sea, a boxing ring where every hit is a punch, and a print sheet in
tangerine, red or all colours. **SKIN** switches between them.

![Fight night](docs/images/fight-night.png)
![Print sheet](docs/images/print-sheet.png)

## The kit builder

Drag sounds from your folder, or out of other kits, onto the drums. Click to hear, reorder, put to one side, save, share.

![The kit builder](docs/images/builder.png)

Kits are single `.kit.zip` files with their samples inside, in Slop Factory's shared format, so they go to and from The Breakery
and DOWNBEAT. Whatever a kit holds beyond ten drums is kept, and is still there when it goes back. DAW projects carry their
samples too.

## Chop a break

Drop a loop on the octopus. It finds the hits, works out which are kicks, snares and hats, and deals them to the drums, ghost notes and all. The break's own rhythm
comes out as MIDI to drag into your DAW.

![Chopping a break](docs/images/chop.png)

## Launchpad

Play it, mix it and throw effects from a Novation Launchpad, the Mini [MK3] above all. [How it's laid out](docs/MANUAL.md#launchpad).

## The mixer

A fader and meter for every drum, three effects to share (echo in time with your DAW, reverb, and parallel compression), and Loop
Saboteur's output stages, on the whole kit or on one drum at a time.

![The mixer](docs/images/mixer.png)

## Licence

[GNU AGPLv3](LICENSE). The factory kits are synthesised by the plugin itself, so there are no borrowed recordings in it.

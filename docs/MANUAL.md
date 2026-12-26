# Octo Punch: the manual

## Getting sounds in

| Do this | And |
|---|---|
| Drop a file on a drum or its card | That arm plays it. Several files become variations. |
| Drop files on the octopus | They are sorted out by name (kick, snare, closed hat...) and handed round. |
| Drop files on the waveform, or press **+** | They are added as variations. |
| Drop a folder anywhere | It becomes your folder, and a kit is picked from it. |
| Drop a `.kit.zip` | The kit loads. |

WAV, AIFF, FLAC and Ogg, and on a Mac MP3, M4A and whatever else Core Audio reads. One file can be up to 64 MB.

**LOAD** finds a file for the chosen arm. **ANOTHER** picks a different one from your folder for that arm alone.

## Playing

Click a drum to hit it, harder nearer the middle. Keys **1** to **8** work when the window has the keyboard. Click the
octopus's head if it's too bright in here.

Each arm listens to two notes, **NOTE** and **ALSO**. *Learn* takes the next one you play. If a note arrives that nobody
plays, the line under the logo says so.

## One arm

- **Waveform**: drag the flags to set start and end, click it to hear it, and the red cross takes that sample away.
- **PLAY**: *One shot* always runs to the end. *While held* stops with the note. *Loop held* repeats until then.
- **OVERLAP**: how many hits of this arm can ring at once. *Cuts itself* is right for most hats and 808s.
- **CHOKE**: arms with the same number stop each other. The two hats start in group 1.
- **VARIATIONS**: *In turn*, *Random* (never the same one twice running), or *By velocity*, from softest (1) to hardest.
- **OUTPUT**: the main mix, or this arm's own output. Your DAW has to have that output switched on; until it does, the arm stays in the main mix.

| Knob | |
|---|---|
| **LEVEL, PAN, PITCH** | Pitch is by playing speed, two octaves each way. |
| **ATTACK, DECAY** | Decay all the way up plays the whole sample. |
| **TONE, PEAK** | Left of centre is darker, right is thinner. Peak makes the filter whistle. |
| **DRIVE, CRUSH** | Saturation. Fewer bits and a lower sample rate. |
| **VELOCITY** | How much harder hits are louder. At 0% they are all the same. |
| **RND PITCH, RND START** | A bit different every time. |

On the cards, **M** mutes, **S** solos, and the padlock keeps an arm as it is when you shuffle or change kit.

## The whole kit

| Knob | CC | |
|---|---|---|
| **PUNCH** | 20 | Harder attacks. |
| **SQUEEZE** | 21 | Compression, up to flattening. |
| **INK** | 22 | Dirt. |
| **DIVE** | 23 | Takes the kit under water. |
| **KIT PITCH** | 24 | Tunes everything at once. |
| **SNIP** | 25 | Shortens everything. |
| **SLOP** | 26 | Tuning, touch and starting points wander. Past halfway, the odd hit is backwards. |
| **LEVEL** | 27 | Master volume. |

A white dot on a knob shows where a MIDI controller has taken it. Move the knob to take it back.
**PLAYED THROUGH** runs the kit through one of Loop Saboteur's output stages. **SOFT LIMIT** rounds off peaks.

## Shuffling

**FOLDER** chooses a folder; everything in it and below it is sorted by name. **SHUFFLE** deals every unlocked arm a new
sound that suits it. If it picks a long break, it plays one sixteenth of it. **UNDO** goes back up to 30 steps.

## Kits and projects

**SAVE** keeps a kit, with its samples, in `~/Library/Audio/Presets/AMFAS/Octo Punch`. *Export* in the kit menu puts one
wherever you like, to send to somebody. A shared kit never says where your samples were on your disk.

Notes, outputs, mutes, solos and locks belong to your project, not to the kit, so changing kits doesn't undo your routing.

A project carries up to 128 MB of samples. Anything past that is remembered by where it was; if it can't be found, its card says *missing*.

## Separate outputs

There are nine stereo outputs: the main mix, then one for each arm in the order of the cards. *Every arm to its own output*
in the kit menu switches them all. In Logic, choose the multi-output version when you add the instrument.

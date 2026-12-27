# Octo Punch: the manual

## Getting sounds in

| Do this | And |
|---|---|
| Drop a file on a drum or its card | That arm plays it. Several files become variations. |
| Drop files on the octopus | They are sorted out by name (kick, snare, closed hat...) and handed round. |
| Drop one loop on the octopus | It opens up to be [chopped](#chopping-a-break). |
| Drop files on the waveform, or press **+** | They are added as variations. |
| Drop a folder anywhere | It becomes your folder, and a kit is picked from it. |
| Drop a `.kit.zip` or a `.breakery-kit` | The kit loads. |

WAV, AIFF, FLAC and Ogg, and on a Mac MP3, M4A and whatever else Core Audio reads. One file can be up to 64 MB.

**LOAD** finds a file for the chosen arm. **ANOTHER** picks a different one from your folder for that arm alone.

## Playing

Click a drum to hit it, harder nearer the middle. Keys **1** to **9** and **0** play them in order, **9** the ride and **0** the crash, when the window has the keyboard. Click the
octopus's head if it's too bright in here.

There are ten drums and eight arms. Eight of the drums have an arm of their own. The arm that plays OPEN also reaches for the **RIDE**, and FX's for the
**CRASH**; if it's busy, a free one helps, so you always hear every hit. In the rest of this manual, and in the window, the ride and the crash count as arms: they have all
the same controls.

Each arm listens to two notes, **NOTE** and **ALSO**. *Learn* takes the next one you play. If a note arrives that nobody
plays, the line under the logo says so. While RIDE has no sound, OPEN plays the ride's note if it's one of its two, and FX does the same for CRASH. That's how
older projects go on sounding as they did.

## One arm

- **Waveform**: drag the flags to set start and end, click it to hear it, and the red cross takes that sample away.
- **Each variation has its own** start and end, level and tuning. Click its number under the waveform to work on it, then drag the flags or the
  two numbers at the top right (**dB** and **st**, for semitones; double-click for none). They add to the arm's LEVEL and PITCH. A line under a number shows which one is playing.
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

## Skins

**SKIN** changes how the whole window looks. The sound, your kits and your DAW projects stay exactly as they are, and every
skin has every control. Octo Punch remembers your choice on this computer, for the next window you open.

| Skin | |
|---|---|
| **Under the sea** | The drummer behind its kit. The rest of this manual shows this one. |
| **Fight night** | A boxing ring. Every hit is a punch. This is the one you start with. |
| **Print sheet, tangerine**, **red** or **all colours** | All ten drums at once, in a table. |

![Fight night](images/fight-night.png)

In **Fight night**, FIGHT has the chosen drum's knobs, SOUND its waveform and menus, MIXER the faders, EFFECTS the three
shared effects and KIT the whole-kit knobs. Click the kit's name to pick another from the card. The bars at the top are the left and
right output levels. If a drum keeps regular time the arm winds up before the hit; otherwise it just lands. Play a lot and the crowd
goes off.

![Print sheet](images/print-sheet.png)

In **Print sheet**, TABLE has a row for every arm, SOUND everything about the chosen one, and EFFECTS the shared effects.

Double-click a bar for its usual setting, or double-click the number to type one.

## The mixer

**SOUND** and **MIXER**, top right, swap the bottom half of the window. The mixer shows everybody at once.

![The mixer](images/mixer.png)

Each arm has a fader, a meter, pan, mute and solo. Click a name to hear it, and double-click a fader for 0 dB. The line on a
meter is the loudest it has been lately; red means it went over 0 dB.

**ECHO, CAVE** and **SMASH** are three effects that all the arms share. The knobs on an arm say how much of it goes to each one, after its fader.
Set the effects themselves on the right:

| Effect | |
|---|---|
| **ECHO** | **TIME** is in time with your DAW. **REPEATS** is how many times it comes back, a little darker each time. |
| **CAVE** | Reverb. **SIZE** goes from cupboard to cathedral, **TONE** from muffled to splashy. |
| **SMASH** | Puts a flattened copy underneath the real thing, for weight. **PUMP** is how quickly it swells back up, **GRIT** distorts it. |

The menu at the bottom of each arm plays that arm alone through one of Loop Saboteur's output stages: a snare down the phone, hats off a worn record.
**PLAYED THROUGH** on the right does the same to the whole kit, and **AMOUNT** says how much.

An arm with its own output takes its output stage with it, but its echo, cave and smash stay in the main mix. All of these settings are saved with the kit.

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
**PLAYED THROUGH** runs the kit through one of Loop Saboteur's output stages; its **AMOUNT** is in the mixer. **SOFT LIMIT** rounds off peaks.

## Building a kit

**BUILD** opens the kit builder over the window. What you build is the kit that is playing, so leave a sequencer running if you like.

- **On the left**, sounds. The menu at the top chooses where from: your folder, or the inside of any kit, yours, ours or a file. Search by
  name, or press **FITS KICK** (or whichever arm is chosen) to see only what suits it. Clicking a sound plays it by itself.
- **On the right**, the arms, with up to eight variations each. Drag sounds onto an arm, or press Return, double-click or **ADD** to give them to
  the chosen one. Select several to add them all. Files dragged in from the Finder work too.
- Drag a variation along to change its place, or to another arm. Its cross takes it out. The words under an arm's name are how it chooses
  between them; click to change.
- **SPARE** holds sounds that are in the kit but that nobody plays. Drag things there to keep them for later, and back to use them. Double-click
  gives one to the chosen arm.
- **1** to **9** and **0** play the arms, Space repeats the last sound, Cmd-Z undoes, Esc closes.

**SAVE** keeps the kit in the kit menu under its name; **EXPORT** makes one file to share. A name and a line about it travel with it.

## Chopping a break

Drop one loop on the octopus, by itself, and it opens up to be chopped. **Chop a break...** in the kit menu, **Chop it across the drums...** in a drum's right-click
menu and **CHOP** in the kit builder do the same. A loop dropped straight onto a drum is still played whole by that drum.

![Chopping a break](images/chop.png)

There's a line at every hit it hears, and each slice has the colour of the drum it sounds most like: kick, snare, hat or open hat. It's a good guess and no more
than that, so listen through and put it right. Nothing in the kit changes until you press **CHOP**.

- **Click a slice** to hear it, then a drum to give it to. **1** to **9** and **0** do that too, and the left and right arrows go from slice to slice.
- **AT THE HITS** has a slider for how many: only the obvious ones on the left, every ghost note on the right. **EVENLY** cuts it into equal pieces instead.
- **Drag a line** to move it. Double-click to add one, or on one to take it away; **JOIN** and Delete join the chosen slice to the one before. Scroll or pinch to look closer.
- **SPARE** keeps a slice with the kit without playing it. **LEAVE OUT** forgets it.
- **CHOP** gives the slices to their drums, eight each at most and the rest to **SPARE**. Drums without a slice stay as they are, and so do locked ones, whose slices go to SPARE. **UNDO** takes all of it back in one step.

The slices on a drum run from softest to hardest and are chosen *By velocity*, so a light touch plays a ghost note. **VELOCITY** is set to 0% on those drums, because the
softer slices are softer already, and their other sound knobs go back to where they start. Every slice is a short sound of its own, so a chopped kit also works in The Breakery and DOWNBEAT.

**MIDI** is the break's own rhythm, for the drums you've just made: drag it onto a track, or click to save it. Played at the tempo in the menu beside it, it's the break again,
and then you can change it. If the menu has the wrong number of bars, choose the right one first. *Back to chopping* in the kit menu returns to the last break until the window is closed.

Loops can be up to two minutes long, with up to 64 slices.

## Launchpad

Octo Punch can be played from a Novation Launchpad. It is laid out for the Mini [MK3], and also knows the X, the Pro [MK3], the 2015 Pro, the MK2
and the originals.

1. If Grid Theory is using the Launchpad, switch it off there first. Only one of them can have it.
2. In your DAW, untick the Launchpad as a MIDI input, or every pad will play twice.
3. In the kit menu, choose **Launchpad > Play and mix from a Launchpad**. It is off until you do. The same setting covers every Octo Punch on this
   computer, and the Launchpad belongs to whichever window was opened last.

The four buttons along the top right choose what the pads do:

| Button (Mini) | Pads |
|---|---|
| **Drums**: PADS | Each arm has a block, four wide and two high: KICK and SNARE nearest you, then HAT and OPEN, and the toms. FX and CLAP share the next two rows with RIDE and CRASH, one row each: FX and CLAP, then RIDE and CRASH at the top. The Mini can't feel how hard you hit, so further right in a block is harder. |
| **Keys**: TAKES | A row for each arm, KICK at the top, and a pad for each variation. Press the button again for the last eight, down to CRASH. |
| **User**: LEVEL | A fader for each arm, from -48 to +6 dB. Eight at a time: press the button again for the last eight. |
| **Session**: MIX | A column for each arm. From the top: mute, solo, lock, reverse; hold for echo, cave and smash; and the bottom row plays it. Press the button again for the last eight. |

The first two arrows change kit and the other two choose an arm, turning to the ones it is among. Down the right-hand side, from the top:

| | |
|---|---|
| **SHUFFLE, ANOTHER, UNDO** | As in the window. ANOTHER is for the chosen arm. |
| **INK, DIVE, SQUEEZE, SNIP** | Pushed up for as long as you hold them. |
| **STOP** | Silences everything that is ringing. |

## Shuffling

**FOLDER** chooses a folder; everything in it and below it is sorted by name. **SHUFFLE** deals every unlocked arm a new
sound that suits it. If it picks a long break, it plays one sixteenth of it. **UNDO** takes back the last thing you did.

**MATCH** evens out how loud the samples are, so a quiet one isn't lost and a loud one doesn't leap out. Each arm has its own idea of loud enough: a hat
stays quieter than a kick. The files aren't changed, nothing is turned up so far that it clips, and variations chosen *By velocity* keep their differences.
It's off until you press it, and it is saved with the kit. In **Fight night** it's under KIT.

## Undo

**UNDO**, or Cmd-Z, goes back one step at a time: a knob you turned, a flag you dragged, a sound you loaded, a whole shuffle. Turning the same knob again
straight away counts as one step. It remembers up to 200 steps, and up to 30 changes of sound among them. Mute, solo, lock, notes and outputs aren't included, and
nor are the Launchpad's hold-down effects, which go back by themselves.

## Kits and projects

**SAVE** keeps a kit, with its samples, in `~/Library/Audio/Presets/AMFAS/Octo Punch`. *Export* in the kit menu puts one
wherever you like, to send to somebody. A shared kit never says where your samples were on your disk.

**IMPORT** in the builder, or *Open a kit file* in the kit menu, opens Slop Factory kits from The Breakery, DOWNBEAT or anything else that writes
them, and `.breakery-kit` files from The Breakery's first release. Drums go where they suit, so a Breakery ride and crash are played as themselves. If a kit has more drums than you have arms,
the others wait under **SPARE** in the builder. They stay in the kit when you save it, and so does everything other applications have
noted down in it, so a kit can go back where it came from without losing anything.

Notes, outputs, mutes, solos and locks belong to your project, not to the kit, so changing kits doesn't undo your routing.

A project carries up to 128 MB of samples. Anything past that is remembered by where it was; if it can't be found, its card says *missing*.

## Separate outputs

There are eleven stereo outputs: the main mix, then one for each arm in the order of the cards. *Every arm to its own output*
in the kit menu switches them all. In Logic, choose the multi-output version when you add the instrument.

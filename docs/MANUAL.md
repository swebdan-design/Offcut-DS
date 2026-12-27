# OFFCUT DS

**Console test 0.1 · by Synth Centric**

This is not the finished Offcut. It is a small program that measures your DSi XL and lets you feel the parts that only make sense in your hands: hitting pads, dragging slices, and playing a SoundFont. What it finds decides how the full app is built.

You can play a beat, chop a loop and play chords. You cannot save a song, record your playing or export yet.

## Put it on your card

1. Turn the console off and put its SD card in your computer.
2. **Back up the card** if you have not done so lately.
3. Unzip `Offcut_DS_Test_0.1.zip`. Copy `offcut_test.nds` to wherever you keep homebrew.
4. Copy the whole `offcut` folder to the **top level** of the card, not inside another folder.
5. Eject the card safely, put it back, and start TWiLight Menu++.

```
SD card
├── offcut
│   ├── DUSTY KEYS 86 FMIN.WAV
│   └── STARTER.SF2
└── (your homebrew folder)
    └── offcut_test.nds
```

## Start it in DSi mode

This matters most. DSi mode gives Offcut 14 MB of sample memory. DS mode gives it under 3 MB.

1. In TWiLight Menu++, highlight `offcut_test.nds` and press **Y** for its settings.
2. Find **Run in** and choose **DSi mode**. Names can differ a little between TWiLight versions.
3. If there is a setting for the processor speed, choose **133 MHz** (TWL).
4. Start it.

Look at the top right of the upper screen. It should say **DSI MODE**, with about **230 s** of sample memory below. If it says DS MODE, go back to step 1. Everything still works, with about 47 s.

> **Card of 64 GB or more?** TWiLight users report that its "Save FAT table cache" setting can damage cards this size. Turn it off in TWiLight's Games/Apps settings. The card must be FAT32, not exFAT.

## Run the check first

![The check page](img/check.png)

Tap **RUN THE CHECK**. It takes about 20 seconds. You will hear a soft chord with a bass line while it loads the processor. Leave it alone until the results appear.

| Line | What it means |
|---|---|
| Sample memory | How many seconds of sound fit at once |
| Card read, card write | Speed of your SD card in this console |
| Longest wait | The slowest single read. Long waits make streaming harder |
| 12 pads + bass + FX | Processor used by a busy beat |
| The same + 8 notes | The same with a SoundFont playing chords |
| Flat out, 24 voices | The most the design allows |
| Sound dropouts | Times the sound broke up. This should be 0 |

It writes a 4 MB test file to the card and deletes it afterwards. It touches none of your other files.

**What to send back:** the file `offcut/results.txt` from your card, or a photo of the upper screen. Also say whether you heard any clicks or gaps, and what you thought of the pads and the dragging.

## Buttons that work everywhere

| Button | Does |
|---|---|
| L, R | Previous or next page |
| START | Beat on or off |
| SELECT | Stops every sound |
| L + R + START + SELECT | Leaves Offcut. If the console does not return to the menu, press the power button |

## PADS

![The pads page](img/pads.png)

Tap the pads, or use the buttons: Up, Down, Left, Right, X, Y, A and B play pads 1 to 8. The buttons are quicker and steadier than the screen, because the console reads them more often.

**Test your timing.** Turn the beat on and play along in eighth notes on the buttons. The upper screen shows how early or late each hit was. "Steadiness" is the number to watch: a small one means the pads feel predictable.

**DRUMS** puts the starting kit back. **RESET** clears the timing results.

## CHOP

![The chop page](img/chop.png)

The loop is cut into equal slices.

- **Drag** a slice onto a pad with the stylus.
- **Or tap** the slice, then tap the pad.
- **SLICES** changes between 16, 8 and 32. Changing it takes the old slices off the pads.
- **FILL ALL** puts the unused slices on the empty pads, in order.
- **CLEAR** empties all 16 pads. **UNDO** takes back the last change.

Pads 1 to 8 belong to the beat, so if you drop a slice on pad 1 and press START, it plays where the kick was.

This test cuts in equal parts only. Trimming, moving cuts by hand, finding hits and repitching come with the full app.

## KEYS

![The keys page](img/keys.png)

Touch the keyboard, and slide to run up and down. **OCT −** and **OCT +** (or Left and Right) move it. The chord button steps through single notes, major, minor, minor 7 and major 7. **SOUNDS** opens the file page.

Offcut starts with the electric piano from `STARTER.SF2`, which also holds an organ, strings and a bass.

## FILES

![Choosing a sound from a SoundFont](img/files.png)

Tap a name to select it, then the orange button. Or use the D-pad, A to open and B to go back.

- **A WAV** becomes the loop you chop. Any normal WAV works: 8, 16, 24 or 32-bit, mono or stereo, up to 192 kHz. It is turned into mono. If it is longer than the free memory, you get the first part.
- **An SF2 SoundFont** opens to show its instruments. The upper screen shows how much memory each one needs before you load it. Big files are fine, because only the instrument you pick is loaded.

Offcut keeps one loudness layer, in mono, for the notes C2 to C6. A sound will be a little plainer than on a computer. Built-in vibrato and other modulation are ignored.

## Where to get free, legal sounds

Everything that comes with Offcut was generated by code for this project. It contains no recordings, and you can use it in any music you like.

**Read the licence on the download page before you use a sound**, because pages change and free does not always mean free for everything. These are the licences you will see most:

| Licence | Use in music you sell? | Credit needed? |
|---|---|---|
| CC0 / public domain | Yes | No |
| MIT | Yes | Keep the notice if you share the SoundFont itself |
| CC BY | Yes | Yes, name the author |
| CC BY-NC | **No** | Yes |
| "Royalty-free" | Usually | Usually no, but you may not pass on the samples |

### SoundFonts (.sf2)

| Source | What you get | Licence |
|---|---|---|
| [FluidR3 GM](https://packages.debian.org/sid/fluid-soundfont-gm), by Frank Wen | 189 sounds, 141 MB. **Start here:** every sound in it has been loaded in Offcut's tests | MIT |
| [MuseScore's SoundFont page](https://musescore.org/en/handbook-sound-and-playback/soundfonts) | Links to FluidR3, MuseScore General and others, with licences. Pick the `.sf2` download, not `.sf3` | MuseScore General is MIT; others vary |
| [FreePats](https://freepats.zenvoid.org/) | Single instruments, including a good grand piano | The [grand piano](https://freepats.zenvoid.org/Piano/acoustic-grand-piano.html) is CC0; check the others |
| [GeneralUser GS](https://www.schristiancollins.com/generaluser.php), by S. Christian Collins | A well-balanced full set in a small file | Free for your own music, private or commercial. The author says he cannot be certain where every sample came from |
| [Musical Artifacts](https://musical-artifacts.com/) and [Polyphone](https://www.polyphone.io/en/soundfonts) | Thousands uploaded by users | Differs for each file. Be wary of ones copied from games or commercial keyboards |

The Debian page gives a `.deb` package, which 7-Zip or The Unarchiver can open. The SoundFont is inside, in `usr/share/sounds/sf2`. The MuseScore page is easier if you do not want to do that.

**Will not work:** `.sf3` (compressed), `.sfz`, `.sfark` and `.exe` files. The free program [Polyphone](https://www.polyphone.io/) can turn many of these into `.sf2`.

### Drums, loops and one-shots (.wav)

| Source | What you get | Licence |
|---|---|---|
| [Freesound](https://freesound.org/) | Nearly anything | Set for each sound. Choose **Creative Commons 0** in the search filters to keep it simple |
| [MusicRadar SampleRadar](https://www.musicradar.com/news/tech/free-music-samples-royalty-free-loops-hits-and-multis-to-download-sampleradar) | Large packs of loops and hits | Royalty-free in your music; do not pass on the samples |
| [99Sounds](https://99sounds.org/) | Designed drum and effect packs | Read its licence page |
| [VSCO 2 Community Edition](https://versilian-studios.com/vsco-community/) | Orchestral notes | CC0 |
| [Splice](https://splice.com/sounds) | A paid library | Royalty-free for commercial use under its terms |

**Sampling records:** loading a song you own to practise on your own console is one thing. Releasing music with a recognisable piece of someone else's recording normally needs permission from the owners of both the recording and the song.

## If something goes wrong

| Problem | Try |
|---|---|
| It says DS MODE | Set **Run in** to **DSi mode** in TWiLight, as above |
| It says NO CARD FOUND | Check that the card is FAT32. Pads, chopping and the processor check still work without one |
| My files are not listed | They must end in `.wav` or `.sf2`. Offcut opens in the `offcut` folder; tap BACK to see the rest of the card |
| TOO BIG FOR THE FREE POOL | Pick a smaller sound, or load a shorter loop first |
| COMPRESSED (SF3) | Download the `.sf2` version |
| Clicks or gaps in the sound | Tell me where it happened. That is exactly what this test is for |
| A white or black screen at the start | Update TWiLight Menu++, then try DS mode, and tell me which one failed |

## What has been tested

Offcut has run in the melonDS emulator, in both DS and DSi mode, with a virtual SD card. It has **not** run on a real console yet; yours will be the first. The emulator does not copy the real speed of an SD card or of the DSi's memory, so expect your card figures to be much lower and your processor figures to be higher than those in the pictures.

---

Offcut DS is unofficial homebrew, not affiliated with or endorsed by Nintendo. TWiLight Menu++, melonDS and the sources above belong to their own authors.

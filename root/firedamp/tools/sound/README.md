# FIREDAMP's sound tools

Everything FIREDAMP plays is made here, from numbers, on the development
machine (Python 3 with numpy and Pillow), and checked here by measuring it.
The game reads two files: `data/sound.dat` (music, effects, loops, stings)
and `data/voice.dat` (Marl's lines, the sung verses and Marl's advice). Both
must stay below 10 MB together (they are some 4.9 MB).

## Making the data

    python3 tools/sound/voice.py     # data/voice.dat, script.h, script.c
    python3 tools/sound/bank.py      # data/sound.dat

Both are deterministic and take about a second each. `voice.py` reads the
lines from `tools/script.py` and Marl's advice from the maps (the lines
`say goal-N ...` of `data/1.map` .. `data/7.map`, which `tools/mapN.py`
writes with `m.advice`); script.h and script.c are generated, so do not edit
them. Run it whenever the script or any map's advice changes: `tools/check.py
voice` fails while a piece of advice has no recording made from exactly its
text, and the game then says nothing for it, rather than something else.

Words that `lexicon.txt` lacks are guessed from their letters (`letters.py`)
and listed by `voice.py`. `lexicon.py` remakes the lexicon from the CMU
Pronouncing Dictionary (`cmudict.dict` and `LICENSE` from
github.com/cmusphinx/cmudict) when there are new words; words the dictionary
lacks or says otherwise than Marl (names, the draught's "wind", the keys)
are in its `OWN`. `coming.txt` lists the words that advice is likely to use,
gathered from the texts of all strata, so that they are in the lexicon before
any advice has them.

| File | What it makes |
|---|---|
| `instruments.py`, `dsp.py` | the instruments' recordings |
| `music.py` | how a piece is written down (`Score`), and the list of pieces |
| `pieces_first.py`, `pieces_strata.py`, `pieces_last.py` | the 16 pieces |
| `song.py` | the Stokers' song, its verses and the sung parts |
| `stings.py`, `effects.py`, `cries.py`, `wreck.py`, `textures.py` | stings, effects (`SFX_`; the bosses' cries, `SFX_CRY`, in `cries.py`; the boiler, the wreck and the brakes of the train in `wreck.py`), loops (`LOOP_`) |
| `speech.py`, `stress.py`, `letters.py` | from a line of text to the frames of Marl's throat |
| `lexicon.py`, `lexicon.txt`, `coming.txt` | how every word is pronounced |

## Looking at it

There is nothing to listen with here, so every check is a measurement.

| Command | What it does |
|---|---|
| `render.py listen` | renders every piece, effect, loop, sting and five lines into `build/listen` |
| `render.py piece 2 60 256` and others | one thing; see the top of `render.py` |
| `look.py picture a.wav a.png` | a spectrogram over the levels |
| `look.py numbers a.wav` | peak, loudness, clicks |
| `balance.py [n...]` | loudness, peak, sounds at once and stray clicks of each piece, exploring and in danger |
| `ear.py all`, `ear.py sung` | formants heard against those told, and the pitch of every sung note |

The renderer (`build/host/render`, from `tools/host/render.c`) runs the
game's own synthesizer: synth.c, voice.c, mix.c, and `tools/host/mix_host.c`
for the loops that the game has in mix.s.

## On the machine it was written for

| Command | What it does |
|---|---|
| `cost.sh` | the cost on core 0 at the heaviest load, from the emulator's profile (`MUSIC=n` picks the piece) |
| `minute.sh` | plays `minute.txt` (a minute of the game) in the emulator, records the device, and compares it with the same minute rendered here (`minute.py`) |

`make firedamp_sound.summary-test TEST_RUNS=1 EMU_VGA=no EMU_AUDIO=no
EMU_AUDIO_FAST=no` in Dioptase-OS runs the checked test: the loops of mix.s
against their C twins, the process of the sound beside a busy stand-in for the
game, and the process leaving by itself when the game is gone.

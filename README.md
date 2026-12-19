# Maremba

Maremba is a physically modelled mallet-percussion instrument by Protocodus:
a concert rosewood marimba, a Guatemalan padauk marimba, a West African balafon
and a 17-key box kalimba, played through modelled close microphones, a room and
a contact pickup. It runs as a VST3, CLAP and Standalone plug-in on macOS,
Windows and Linux, plus an Audio Unit on macOS, and as a Reason Rack Extension,
both built from the JUCE-free C++17 engine in `Source/DSP/`.

![Maremba](Docs/screenshots/maremba.png)

## Audio demos

Eight of the 20 factory presets, each showing a different side of the
instrument, rendered by every main build from `Docs/audio/midi/` through the
shipping engine.

<!-- audio-demos-begin -->

| # | Preset | Demo | Length | Peak |
| --- | --- | --- | --- | --- |
| 1 | Ambient Cathedral Bloom | [01-ambient-cathedral-bloom.wav](Docs/audio/01-ambient-cathedral-bloom.wav) | 12.0 s | -14.2 dBFS |
| 2 | Concert Grand Rosewood | [02-concert-grand-rosewood.wav](Docs/audio/02-concert-grand-rosewood.wav) | 12.0 s | -9.7 dBFS |
| 4 | Hard Acrylic Virtuoso | [04-hard-acrylic-virtuoso.wav](Docs/audio/04-hard-acrylic-virtuoso.wav) | 11.5 s | -5.1 dBFS |
| 6 | Rosewood Roll Chorale | [06-rosewood-roll-chorale.wav](Docs/audio/06-rosewood-roll-chorale.wav) | 11.4 s | -10.8 dBFS |
| 9 | Guatemalan Charleo | [09-guatemalan-charleo.wav](Docs/audio/09-guatemalan-charleo.wav) | 11.4 s | -6.1 dBFS |
| 12 | Birifor Gyil Buzz | [12-birifor-gyil-buzz.wav](Docs/audio/12-birifor-gyil-buzz.wav) | 11.8 s | -6.4 dBFS |
| 13 | Chopi Timbila Ensemble | [13-chopi-timbila-ensemble.wav](Docs/audio/13-chopi-timbila-ensemble.wav) | 11.7 s | -8.2 dBFS |
| 19 | Kalimba Pick Sparkle | [19-kalimba-pick-sparkle.wav](Docs/audio/19-kalimba-pick-sparkle.wav) | 11.4 s | -9.4 dBFS |

<!-- audio-demos-end -->

## Version history

### 1.6.15 — 2026-12-19 — Kalimba piezo under the bridge

The Kalimba's contact pickup now sits under the bridge and reads the force
the tines push into it, so the board's 640 Hz resonance no longer lifts
D#5-F5 6.6 dB over their neighbours: across C4-E6 no note stands more than
1.6 dB off them. C4 keeps its level; the microphones are unchanged.

### 1.6.14 — 2026-12-18 — Kalimba piezo without the G5 hole

The Kalimba's contact pickup sits at the centre of its board. Where it sat
before, two board resonances (640 and 1120 Hz) cancelled between them and the
piezo lost up to 18 dB on G5-A5; C#6 also stood 8 dB proud. Now the piezo
runs smoothly through that range, with the board's 640 Hz resonance lifting
D#5-F5. C4 keeps its level; the microphones are unchanged.

### 1.6.13 — 2026-12-16 — Plug-in host timing and reset

The plug-in reports its output stage's 2 ms look-ahead to the host (88
samples at 44.1 kHz, 96 at 48 kHz, 384 at 192 kHz), so hosts that compensate
plug-in delay line it up with other tracks. A host reset (transport jump,
offline render start) clears held notes, room tails and buffered audio. The
bar and kalimba table generators reproduce their shipped tables again, so
their checks are registered in CTest (see Known gaps, now removed). The sound
does not change; the Rack Extension keeps its own pin.

### 1.6.12 — 2026-12-10 — Steep decimation at 2x, 4x and 8x

- **Quality decimators (`HalfbandDecimator2x`):** every halfband stage now uses the shared library's 5 + 4 section `Hiir19Halfband2x` coefficients instead of the 1 + 1 section pair, chosen by ear by the owner on 2026-12-10. At `44.1 kHz` what the model makes above the host's Nyquist folded back only `8.3 dB` down onto `20 kHz` and `21.9 dB` onto `16 kHz`; it now sits at the float floor (`−114` to `−118 dB` from `10` to `20 kHz`), and the passband, `−0.7 dB` at `20 kHz` before, is flat to it. On bright, hard playing the top half-octave comes up `0.2` to `1.1 dB`. It costs render time at 2x (about `+10%`) and 4x (about `+17%`) on a development machine; 1x, where every factory preset ships, bypasses the decimators and renders bit-identically.

### 1.6.11 — 2026-12-10 — Cleaner Main drive, less dull at the very top

- **Main drive (`AnalogPreamp`):** above Drive 10% the soft clipper's antialiasing is second-order (a triangular kernel) instead of first-order, chosen by ear by the owner on 2026-12-10 over a droop-compensated version that let more aliases through. Driven hard, it folds less back into the audio band (an 8 kHz tone at full Drive and `44.1 kHz`: `−19.7` against `−17.0 dBc`), and the wet path's treble falls more gently: `−2.9`, `−6.9` and `−9.2 dB` at `10`, `16` and `20 kHz` at `44.1 kHz`, against `−2.4`, `−7.6` and `−16.7`. Active Drive's delay is one sample instead of about half of one. Every factory preset ships at Drive 10%, where the stage is bypassed, so presets and demos render bit-identically.

### 1.6.10 — 2026-12-10 — Whole-sample room delays leave no Nyquist tone

- **Room late field (`RoomFractionalDelay`):** a delay that lands on a whole number of samples (at the common rates, the Hall's line 3 at `44.1`, `88.2` and `176.4 kHz`) used the Thiran allpass with its pole on `z = −1`, where float rounding left a Nyquist tone that never decayed (about `−135 dBFS` at the room output, `−92 dBFS` from one bare section). It now passes straight through. Every room at a rate with no whole-sample delay, which includes `48`, `96` and `192 kHz` and so every demo, renders bit-identically; the Hall at `44.1 kHz` differs by `−142 dB` re the signal.

### 1.6.9 — 2026-12-10 — Piezo output RC follows its analog corner

- **Kalimba tine piezo (`PiezoInputCircuit`):** the buffer's output RC (10 kΩ, 820 pF, `19.4 kHz`) was an unprewarped bilinear pole whose `-3 dB` point fell to `13.3 kHz` at `44.1 kHz` (`13.8` at `48`, `17.0` at `88.2`, `17.3` at `96 kHz`), `10.9 dB` under the circuit at `20 kHz` / `44.1 kHz`. It is now `ProtocodusDSP/Filters/OnePole.h::VicanekOnePole`, within `0.21 dB` of the analog RC from DC to `20 kHz` at `44.1`–`96 kHz`. Only the Kalimba tines' piezo passes through it (bars and the kalimba box use the charge-amplifier chain); their piezo carries almost nothing above `5 kHz`, so the Kalimba Pick Sparkle demo nulls against `1.6.8` at `−85 dB` and every bar preset renders bit-identically.

### 1.6.8 — 2026-12-08 — Nyquist-normalized Main DC blocker

- **Main-bus DC blocker (`DcBlocker`):** replaced the unnormalized `float` 20 Hz DC blocker in `AnalogPreamp` with `ProtocodusDSP/Filters/OnePole.h::DcBlocker` (`double` state with Nyquist-normalized `0.5 * (1 + r)` gain and denormal flushing). Passband and Nyquist levels sit `-0.011 dB` lower at `48 kHz` (`-0.012 dB` at `44.1 kHz`, `-0.006 dB` at `96 kHz`), removing the slight `2 / (1 + r)` high-frequency gain above unity while keeping every factory RMS/peak anchor within calibration.

### 1.6.7 — 2026-12-07 — Shared output stage and Close FFT upgrade

- **Output protection & latency (`OutputStage<7>`):** replaced `OutputHeadroom.h` / `OutputPeakKernel.h` with `ProtocodusDSP/Dynamics/OutputStage.h::OutputStage<7>` (`kTruePeakLimiter`: Main at `−1 dBFS`, Close L/R, Room L/R and Piezo at `0.94` / `−0.54 dBFS`). Look-ahead latency (`4 * int(rate / 2000)`) drops from `89` to `88` frames at `44.1 kHz` (`45 -> 44` at `22.05 kHz`, `177 -> 176` at `88.2 kHz`, `353 -> 352` at `176.4 kHz`) while remaining `96` frames at `48 kHz`. Overload limiting behavior changes slightly under heavy peaks due to float32 reduction tracking and strict per-channel `|sample| <= ceiling` clamping.
- **Audio difference vs. 1.6.6:** moving Close capture's real-input FFT kernels (`RealFft` / `ComplexFft`) and the remaining engine math and filters off `libm` keeps timing and peak levels unchanged (peaks within `0.01 dB`), while the eight `48 kHz` demo renders null against `1.6.6` at `−58.6 dB` to `−88.8 dB` (`−67.3 dBFS` largest sample difference, on Kalimba Pick Sparkle).

### 1.6.6 — 2026-12-07 — Shared math and retuning helpers

Shared elementary, rate-scaling and complex helpers replace duplicated DSP math
routines. The sound, CPU budget, headroom ceiling and latency are unchanged,
with sub-LSB (~1e-7) numerical differences.

### 1.6.5 — 2026-11-10 — The same sound for less CPU, most of it in Reason

Reason's toolchain does not vectorize loops by itself, so the Close and Room
microphone loops that earlier versions laid out for the compiler to vectorize
ran there one float at a time. Those loops and the sympathetic receivers are
now written as explicit two- and four-lane vector kernels, the halo sums
each octave's receivers in one pass, and the per-sample `abs`, `isfinite` and
`sqrt` no longer become library calls in Reason's build. The output is
bit-identical to 1.6.4 and nothing changes for a session. In a Reason-like
build on a development machine an eight-note chord takes 24–30% fewer
instructions across the eight demo presets at 1x and 26% fewer at 4x, and
its mean 64-frame batch is about 30% shorter. A native build takes 2–13%
fewer on the bar instruments and 3.5% more on Kalimba, whose tines each have
their own halo source. The batch in which a chord is struck is no shorter:
it is note-on work, which these changes do not touch. The batch in which the
instrument falls idle is about a third shorter: it clears only the room that
was sounding, not all three
([benchmark](Docs/benchmarks/vector-kernels-2026-11-10.md)).

### 1.6.4 — 2026-11-09 — Quality starts again at 1x

Quality is a new control: it lists 1x, 2x, 4x and 8x in that order and
defaults to 1x. It replaces Oversampling, whose saved values meant different
rates in different builds (a change earlier the same day had renumbered them
1x first). Songs, patches and plug-in sessions saved before 1.6.4 have no
Quality, so they open at 1x whatever rate they were saved with; choose 2x, 4x
or 8x again where you want it. Every factory preset plays at 1x. A Quality
change fades the sound out and restarts the engine, so Quality is a setting
and cannot be automated. The plug-in's Quality parameter is `quality`; the old
`oversampling` and `nativeRate` parameters are gone, so host automation
recorded on them no longer plays.

### 1.6.3 — 2026-11-09 — A lighter sympathetic halo

The halo's 61 bars now radiate from one point per octave, at its F, instead
of each from its own key; C7 and Kalimba's tines keep their own. In a
Reason-like build on a development machine a held bar note costs 107 µs
instead of about 380 (7% of a 64-frame batch instead of 26%), and an
eight-note strike that took up to 1.49 ms, over the 1.45 ms batch, takes
under 0.95 ms. The halo sounds slightly different: least on the rosewood
patches, most on Balafon and Padauk, where it is more present. The owner chose
this by ear ([decisions](Docs/decisions.md#163--the-halo-radiates-per-octave)).
Falling silent also no longer clears the electrical pickup's alignment lines
for every source, with bit-identical output.
[Benchmark](Docs/benchmarks/halo-zones-2026-11-09.md).

### 1.6.2 — 2026-11-09 — No dropout when the instrument falls silent

Up to 1.6.1, the batch in which the last tail died away cleared every
capture buffer at once: 2.0–3.1 ms on a development machine, against the
1.45 ms of a 64-frame batch at 44.1 kHz. In Reason that is one dropout a few
seconds after every phrase, on every model. Going idle now clears only the
sources that sounded, and the output is bit-identical to 1.6.1
([measurement](Docs/benchmarks/idle-flush-2026-11-09.md)).

### 1.6.1 — 2026-11-05 — The same sound for about 13% less CPU

Five engine optimizations in the Close and Room microphone paths. The
output is bit-identical to 1.6.0 and nothing changes for a session; the
eight preset demos render 4–18% faster on a development machine
([measurement](Docs/benchmarks/cpu-optimization-2026-11-05.md)).

### 1.6.0 — 2026-10-31 — Close hears a synthesized head, not a recorded one

Close no longer plays measured KU100 dummy-head impulse responses (SADIE II).
Each source now reaches the ears through a rigid spherical head with the
scene's ear positions, solved exactly for its own distance and
diffuse-field equalized, at the same overall level. Every sound Maremba makes
is now synthesized; nothing recorded or measured is played. The sphere has no
pinnae, so Close carries no pinna colouration and slightly less side energy.

### 1.5.13 — 2026-10-31 — Direct Piezo Mallet back at its 1.5.11 Volume

1.5.12's +0.46 dB pushed Direct Piezo Mallet's forte two-note strikes past the
output guard's 2 dB energy-loss bound, so its Volume returns to 1.5.11's. It
stays about 0.4 dB quieter than before 1.5.11.

### 1.5.12 — 2026-10-31 — Direct Piezo Mallet re-levelled

Direct Piezo Mallet's Volume rises 0.46 dB, back to the loudness it had before
1.5.11's cord damping made its film pickup quieter.

### 1.5.11 — 2026-10-31 — longer-ringing rosewood, quicker bass overtones

Measured key by key against the Iowa MIS 2012 concert marimba (cord, yarn and
rubber at ff, every key C2–C5), on the rosewood marimba only:

- The fundamental rings longer. Each tube takes less of its bar's energy, so a
  note's sustain moves from a median 0.87 to 0.96 of the recordings'. The
  sympathetic bars ring longer with it.
- The cords now damp each bar mode by how much it moves over their felt. The
  fundamental, whose nodes the cords sit on, keeps its ring; the two-octave
  and higher overtones die sooner (median 1.33 → 1.15 and 1.24 → 1.08 of the
  recordings' decay), so low notes lose their lingering overtone hum.
- Direct Piezo Mallet and Hard Acrylic Virtuoso, which carry those overtones
  most, sit about 0.4 dB quieter.

### 1.5.10 — 2026-10-30 — forte strokes stay on centre

- Forte strokes land where Position says. Thirteen bar presets no longer move
  the mallet off centre with velocity (their Position VEL is 0%), so a forte
  stroke keeps the centre's full fundamental: its two-octave overtone drops
  8–12 dB at G3–C5, toward the Iowa MIS 2012 concert marimba's centre
  strokes. Hard Acrylic Virtuoso, Direct Piezo Mallet, Chiapas Folk Fiesta,
  Equipentatonic Log Keys and the Kalimbas keep it. Rosewood Roll Chorale and
  Mayan Dance Padauk, 0.6 and 0.4 dB louder on centre, are trimmed back. The
  engine is unchanged.

### 1.5.9 — 2026-10-30 — three presets re-levelled

- Three presets are re-levelled after 1.5.8's brighter attacks: Rosewood
  Roll Chorale is 0.7 dB quieter, back to its 1.5.7 loudness; Equipentatonic
  Log Keys 0.3 dB quieter; Direct Piezo Mallet 0.5 dB quieter, so its ordinary
  two-note strokes stay inside the Main output's protection. No sound changes.

### 1.5.8 — 2026-10-30 — brighter wood, harder loud strokes, two-mallet repeats

Measured against the Iowa MIS 2012 concert marimba (anechoic, yarn, cord and
rubber at ff, C2–C7), which none of this ships:

- The bars' upper overtones ring as wood's do. Above about 2 kHz the loss no
  longer keeps rising, so partials at 3–6.5 kHz ring about 80 ms (T60) as in
  the recordings instead of 7–30 ms. Most audible on hard mallets and high
  notes; Rosewood, Padauk and Balafon.
- Loud yarn and cord strokes reach the mallet's rubber core, as players hear
  them: forte attacks now sit within 1.5 dB of the recordings at 2–8 kHz
  (they were 20 dB dull with yarn, 10 dB with cord). Soft strokes and low
  Hardness stay on the yarn. Preset peaks rise by up to 0.9 dB on Main
  (Rosewood Roll Chorale +0.9 dB RMS); no preset was re-trimmed.
- A key struck again within 167 ms is played hand to hand, as the mod-wheel
  roll is: every second stroke lands the roll's two-mallet spacing from the
  first, so quick repeats stop sounding identical. Lone notes are unchanged.

### 1.5.7 — 2026-10-23 — lower CPU, identical sound

- Render the same audio with about 56% less CPU time (24% fewer instructions)
  on factory-preset phrases at 48 kHz: the Close capture's FFTs and spectral
  sums run on vectorizable split lanes, and the capture and Room paths skip
  redundant checks. Every output is bit-identical to 1.5.6 with the same
  compiler and settings; sound, parameters and saved sessions are unchanged.

### 1.5.4 — 2026-10-20 — preset VCA balance and dynamic headroom

- Balance the factory bank around −8 dBFS on the normal velocity-80 Linear
  reference, using Volume (VCA) as the main control. Soft Yarn Nocturne stays
  slightly softer at full VCA; Kalimba Thumb Lullaby remains deliberately hushed.
- Change only VCA in 19 presets. Equipentatonic Log Keys also moves Strike
  Position from 30% to 40% and Coupling from 10% to 20%, improving its natural
  phrase crest by 2.961 dB before the VCA adjustment.
- Reserve −1 dBFS as Main's safety ceiling, leaving room above normal playing.
  Preserve the Volume law, fixed model gains, direct-output protection and
  native 1× default. Natural preset RMS differences remain; no automatic
  normalization or stronger musical compression is added.
- [Measurements, exceptions and validation status](Docs/validation/preset-vca-balance-2026-10-20.md).
  Fresh source renders pass all 504 wrapper cases and 120 register probes;
  the primary reference needs no gain reduction. SDK build, installation and
  Recon evidence belong to the Rack port build records. The audio demos above
  predate this preset bank.

### 1.5.3 — 2026-10-20 — native-rate quality by default

- Add true 1× processing and select it for new devices and all 20 factory
  presets. It runs the physical model once per host sample and bypasses the
  oversampling decimators. The 2×, 4× and 8× choices remain available when
  their extra alias suppression is preferred to the lower processing cost.
- Preserve the raw saved Quality indices: 0 = 2×, 1 = 4×, 2 = 8×; append
  3 = 1×. Quality changes retain the existing fade/reset policy, and output
  protection retains its declared 2 ms latency and peak ceilings.
- Saved Rack patches and plug-in state keep their Quality factors. The
  plug-in retains the original three-choice `oversampling` parameter, so old
  normalized automation still selects 2×/4×/8× at 0/0.5/1. An appended
  **Native Rate (1x)** switch selects 1× and gates that legacy selector;
  the editor combines both in one four-choice Quality menu. Old sessions
  restore with Native Rate off; new instances and factory presets enable it.
  [State and automation compatibility](Docs/validation/plugin-quality-compatibility-2026-10-20.md).
- Retain the shared RMS calibration with one native-rate factory Volume trim
  for Equipentatonic Log Keys. [Measurements and validation](Docs/validation/native-quality-2026-10-20.md).

### 1.5.2 — 2026-10-20 — consistent playing levels

- The four initialized models and 20 factory presets match −27 dBFS stereo
  RMS on the same velocity-80 Linear reference phrase. Main peaks reserve
  −7 dBFS through smooth look-ahead gain control; sustained sounds can peak
  lower. Linear is now the default curve and the factory bank's selection.
- Full Volume now adds 7.04 dB above the 85% reference, down from 12.04 dB.
  The five direct captures retain their levels and independent protection.
  Saved controls keep their values; Main level and transient behavior change.
- [Measurement protocol and calibration](Docs/validation/output-calibration-2026-10-20.md).


### 1.5.1 — 2026-10-16 — the engine moves to its own repository

- `Source/DSP/` is the engine of the Rack Extension's 1.5.1f7 release candidate
  plus its following Main calibration (each model's recording gain set around a
  −7 dBFS phrase peak). The files are byte-identical to the Rack repository's,
  with their history carried over.
- The physics, behaviour and fuzz contracts and the table generators moved with
  it and run under CTest.
- First plug-in: VST3, AU, CLAP and Standalone, with the Rack Extension's 20
  factory patches as its presets and its controls as parameters (same names,
  same values, same sound). MIDI CC 1 is the mod wheel; the Close, Room and
  Piezo direct outputs are optional extra buses.

## Downloads

<!-- build-download-begin -->
**[Download main build 130](https://github.com/protocodus/virtual-instrument-maremba/actions/runs/50459985367/artifacts/17299691748)**, built from [`25c91cbc1742`](https://github.com/protocodus/virtual-instrument-maremba/commit/25c91cbc17424d611aa0470acff673f82e9cd73b). It holds the macOS, Windows and Linux packages, `SHA256SUMS` and `BUILD.txt`.
<!-- build-download-end -->

---

## How it works

Every front end stores the same 49 controls (`Source/DSP/MarembaControls.h`)
and maps them to the engine the same way; the plug-in and the demo renderer
play MIDI through `Source/DSP/MarembaPlayer.h`. `MarembaEngine`
(`Source/DSP/MarembaEngine.h`) takes physical, already
de-normalised `EngineParameters`, MIDI-style note events, pitch bend and mod
wheel, and renders a stereo Main pair plus five direct outputs (Close L/R,
Room L/R, Piezo). Every field is clamped again inside the engine, so any finite
value is safe. It runs internally at the host rate by default (1×), with
optional 2×, 4× and 8× modes. The native-rate path bypasses decimation;
higher modes provide additional alias suppression for the physical sources.

- **Bars and tines** (`MarimbaModel.h`, `BarModes.h`, `KalimbaModes.h`,
  `KalimbaMountShapes.h`): per-key modal banks from Timoshenko finite-element
  bars, carved to each instrument's practice (concert 1:4:10 rosewood, padauk
  tuned to its fundamental, balafon keys toward their own overtone ratios), and
  kalimba tines on a yielding bridge fitted to Chapman's measured overtone
  ratios. `Tests/generate_bar_modes.py` and the `generate_kalimba_*` scripts
  generated these tables.
- **Contact** (`MalletContact.h`, `ContactExcitation.h`): a mallet head as a mass
  on a nonlinear, hysteretic Hertzian spring, solved each sample against the
  bar's driving-point response, so contact time, force and spectrum follow from
  mallet and stroke; restrikes meet the bar mid-swing.
- **Resonators and buzz** (`MarembaVoice.cpp`, `SlackMembrane.h`,
  `BuzzerRattle.h`): one air mode per tube, box or gourd exchanging energy with
  the bar through an energy-preserving junction; slack mirliton and charleo
  membranes, and kalimba board buzzers that lift off above their preload.
- **Shared body** (`SympatheticMesh.h`, `FrameBody.h`, `KalimbaBody.h`):
  sympathetic ringing of unstruck keys, radiated from one point per octave
  (`HaloSourceNote`), model-specific frame modes and the kalimba's shared box
  with its air resonance and hand-covered sound hole.
- **Capture** (`CaptureScene.h`, `CloseCapture.h`, `RoomCapture.h`,
  `PiezoPickup.h`): close capture through a synthesized rigid spherical head
  (`CloseHrtf.h`, the exact series solution for each source at its own range),
  a room with geometric early paths and
  diffuse fields (Wood, Chamber, Hall), and a strain-reading piezo with its
  mounting and input circuit.
- **Output** (`AnalogPreamp.h`, `AnalogLimiter.h`, `ProtocodusDSP/Dynamics/OutputStage.h`,
  `MainCalibration.h`): Main drive with antiderivative antialiasing, Warmth tilt,
  calibrated Volume, an optional analog-modelled limiter and a 2 ms look-ahead
  headroom control on every output. Direct outputs bypass the Main stages.

## Known gaps

- Maremba is over the portfolio's CPU ceiling. At its default settings (1x)
  the worst 256-frame block of the README demos takes 12.1-15.3% of one core on
  the CI runner and the stress phrase 21.1-27.2% (Linux CI, 2026-11-15), against
  the 10% ceiling of standard U12; whole renders run at 0.09-0.14x real time.
  `Maremba.CpuBudget` warns and does not fail
  ([plan](Docs/plans/cpu-ceiling-plan-2026-11-16.md)). Development-machine
  figures, not Reason's.
- The plug-in has no sustain pedal and no MPE; the engine has neither.
- Close's head is a sphere: it has no pinnae, neck or torso, so it gives no
  elevation or front/back cues beyond the head's own shadow.
- The sympathetic halo radiates each octave from one point, its F, not each
  bar from its own key. It is an approximation for CPU, chosen by ear: at
  full Sympathetic it moves the halo's own level on C4 by -1.6 dB on rosewood,
  +2.7 dB on padauk and -4.3 dB on balafon.
- 1.6.5's vector kernels use GCC and Clang vector extensions. The Windows
  plug-in is built with MSVC, which has none, and runs the scalar loops: the
  same sound without that saving. Its CPU figures come from a Reason-like
  Clang build on a development machine, not from Reason's own toolchain,
  where the cost of the library calls it removed has not been measured.
- The render tier checks the screenshot's size and that it is not blank, not
  pixel identity with the committed image: the image is rendered on macOS, and
  fonts differ between platforms.
- On Bork et al.'s measured C3 bar the one-dimensional model predicts the fifth
  bending mode 13.8% high. The other nine tested modes are within 8.2% of their
  measured frequencies. The specimen test uses the published mass and scoop
  dimensions. [Bork et al., Tables I and II](https://www.dropbox.com/s/8wxzly02x81u7aq/marimba99AA.pdf)

## Build

Initialize the shared DSP dependency with `git submodule update --init --recursive` before building.

CMake 3.22+ and a C++20 compiler. Python 3 with NumPy, SciPy and mpmath adds
the generator and measurement checks. The plug-in build fetches JUCE 8.0.14 and
clap-juce-extensions at pinned commits (`MAREMBA_JUCE_PATH` and
`MAREMBA_CLAP_JUCE_EXTENSIONS_PATH` point at local checkouts instead); on Linux
it needs JUCE's usual ALSA, FreeType, fontconfig and X11 development packages.

The engine's [modelling research](Docs/research/) and [validation reports](Docs/validation/)
are included in this repository.

```sh
cmake -S . -B build-dsp -DCMAKE_BUILD_TYPE=Release -DMAREMBA_BUILD_PLUGIN=OFF -DBUILD_TESTING=ON
cmake --build build-dsp --parallel
ctest --test-dir build-dsp -L unit --output-on-failure    # also: audio, fuzz

cmake -S . -B build-plugin -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build-plugin --parallel
ctest --test-dir build-plugin -L 'unit|render' --output-on-failure
```

`scripts/build-macos.sh` builds the universal macOS plug-in, and the
`scripts/package-*` scripts write the distribution packages. Every test is a
`Maremba.<Suite>` CTest test with one tier label: `unit`, `audio` (every preset
demo renders 8–12 s, finite, below 0 dBFS and byte-identical on a second render),
`render` (the editor screenshot) or `fuzz` (the bounded parameter matrices and,
with `-DMAREMBA_ENABLE_SANITIZERS=ON` under Clang, a time-boxed libFuzzer run of
`Tests/DspFuzz.cpp`). `Tests/contracts.txt` lists the physics and behaviour
contracts. `EngineFuzzTest --extended` and `ExtremeRangeTest --full` run the
long matrices.

`Tools/write_preset_midi.py` writes the preset demo phrases in
`Docs/audio/midi/`; rerun it only to change a phrase on purpose.

`Tools/Demos/` holds the offline research tools, which drive the engine directly
(they need clang++, and some need ffmpeg). `run_benchmark.py` renders the repertoire, touch and idiom studies
behind [`Docs/audio/demo-player.html`](Docs/audio/demo-player.html). The
`build_*_review.py` and `compare_*.py` scripts build A/B listening and review
pages. `fit_modal_reference.py` measures single-strike recordings you supply; the
repository holds none. The CPU and optimization fixtures sit in `Tools/`. The
MIDI and events carry their own licences
([third-party notices](THIRD_PARTY_NOTICES.md#demo-and-reference-material)).

## Licensing

Maremba's source is available under the [PolyForm Noncommercial License
1.0.0](LICENSE): you may read, study, change and share it for any non-commercial
purpose, but not sell it or use it commercially. Official Protocodus builds
carry an additional permission in the same file to use them for any purpose,
including making music commercially. Commits made before this licence change
were published under MIT and remain so. The plug-in builds with JUCE (official
builds use a commercial JUCE 8 Starter licence) and clap-juce-extensions (MIT);
see
[`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).

# Maremba — decision log

Directions chosen by ear, recorded per the A–Z listening-test convention in
the repository's `CLAUDE.md`. A choice made by ear is recorded as made by ear:
it does not close a calibration question that only a measurement of a real
instrument would.

Most of Maremba's modelling rounds were decided by measurement and say so
(for example [round 6](research/physical-models-round6.md): "nothing here is
a listening test"). The one direction recorded as chosen by listening so far
predates this log.

## 1.4.0f7 — output calibration

The shipping output level follows **listening option 02**, then reduced from
its 80% calibration to 70% (a further −1.16 dB), as
[output calibration](research/output-level.md#140f7-70-output-calibration)
records. The option set and its key were kept with the Rack device's evidence,
not here, so this log cannot say what the other options were. What the choice
licensed: the 70% post-limiter trim on Main and every direct capture, and the
0.05 Drive and Limit cap on Init and the factory patches. It is a level and
balance choice, not a measured acoustic fact.

## 1.5.8 — upper overtones, mallet core, repeated notes

Three changes, each with an A/B set (A the 1.5.7 engine, B the change alone,
RMS-matched), sent for review and not committed:

- **Upper overtones** and **mallet core** were settled by measurement against
  the Iowa MIS 2012 concert marimba (`LossFactor` and `GetMalletSpec` in
  `Source/DSP/MarimbaModel.h` give the numbers). The A/B sets are review
  evidence, not a choice between defensible candidates.
- **Repeated notes** is a playing-model choice with no measurement behind it:
  a key struck again within the slowest roll's stroke interval alternates
  mallets at the roll's spacing. B ships under the project's standing rule that
  the candidate wins unless the owner objects; no one has listened yet. If the
  owner prefers A by ear, record it here and revert `MarembaEngine::NoteOn`.

Tried and dropped: re-pinning the dead stroke's hold force and grip to the
Iowa dead strokes. The model's bass dead strokes choke about 8× faster than
the recordings' and its treble about 1.5× slower, but no pair of the two
constants moved the register error steadily (grid 0–4 N s/m × 5–20 N), so
the 5 N and 4 N s/m inferences stand.

## 1.5.10 — forte strokes on centre; cord friction tried

**Position VEL at 0%** on thirteen bar presets is a preset change settled by
measurement (an A/B set, A 1.5.9 and B the change alone, RMS-matched, was
sent for review and not committed): with 10% a velocity-127 stroke landed
0.1 of the bar off centre, where the antisymmetric 4f mode is strongly
excited, and the ff 4f partial sat 15–30 dB above the Iowa players' at
G3–C5; at 0% it is 8–12 dB closer (C3 overshoots by 4–9 dB the other way).

Tried and dropped: letting the cords take energy only where a mode moves at
them, so a fundamental supported at its nodes loses nothing to them. Against
the Iowa ff fundamentals it moved seven keys closer (C2 3.9 → 4.75 s against
4.7, F2 3.3 → 3.7 against 3.9, D3 2.3 → 2.4 against 2.6), but the recorded A2
bar rings unusually short (2.26 s, between F2's 3.7 and C3's 3.0), and
`Maremba.TubeInSitu` then read A2 at 1.36× its recording against a 1.35× bound.
The bound stands; the change would need the owner's call.

Looked at and left: the bass 4f and 10f partials ring about twice as long as
the recordings' (C2–G2), but no support-friction law fitted C2, G2 and C3
together.

## 2026-10-30 — in-situ decays across the keyboard (nothing shipped)

Measured every key C2–C5 of the Iowa MIS 2012 concert marimba (cord, yarn and
rubber at ff; the three mallets agree within a few per cent per key) against
Concert Grand Rosewood at velocity 112, each partial band-passed and fitted
from −3 dB to −30 dB or 10 dB above the noise. Medians of model ÷ recording:
fundamental 0.86, 4f 1.26, 10f 1.24 (4f 1.5–1.7 at C2–G2).

Tried and dropped: a dashpot for the cords' felt that damps each mode by its
mean-square motion over the felt (the fundamental, whose nodes the cords sit
on, barely changes). At 5 N s/m it brought the 4f and 10f medians to 1.01 and
1.04, but the bar's own C4 4f then rings 0.19 of its fundamental, under the
0.2 floor `Round4Response` holds from bare-bar measurements (Chaigne &
Doutaut 1997; Hill 2011: 0.25–0.6). The shipping engine sits at 0.22, so any
in-situ loss on the bar's own modes large enough to matter crosses it.

Held for the owner: weaker tube coupling (κ 0.0071 → 0.0055) or a lossier
tube gap (`kTubeGapQ` 0.45 → 0.30) each bring the fundamental median to 1.0.
Both fail `TubeInSitu` on A2 only (1.48× against a 1.35× bound): the
recorded A2 rings 2.27 s by that test's own method, between Ab2's 3.18 s and
Bb2's 3.88 s, so the anchor sits on an unusually short key.

## 1.5.11 — the in-situ decays, shipped

The owner chose (2026-10-31) to re-anchor `TubeInSitu` on each key's
three-key mean of the MIS 2012 cord ff recordings, by that test's own
envelope method (A2 3.11 s, C3 2.92, F#3 2.29, A3 2.08, C4 1.55), instead of
the single recorded A2. That licensed the tube coupling 0.0071 → 0.0060
(fundamental median 0.87 → 0.96 of the recordings; the lossier-gap
alternative fit equally and was not taken). The cords' felt damping ships
at 3 N s/m, the most `Round4Response`'s bare-bar floor allows (4f median
1.33 → 1.15, 10f 1.24 → 1.08), on the rosewood marimba only: on the balafon
it flattened the stroke-to-stroke variation `Engine` holds. The rosewood
sympathetic bars take the same tube share (Q factor 1.35 instead of 2). An
A/B pair (A 1.5.10, B 1.5.11, RMS-matched) was sent for review and not
committed. The owner listened and chose B, the candidate (2026-10-31): chosen by
ear, which confirms the direction the recordings set; it fits no constant.

## 1.6.3 — the halo radiates per octave

What was decided: where each of the 61 sympathetic bars radiates from. Each
capture source runs its own binaural Close convolution and Room taps, so with
one source per bar a single note kept about 62 sources running: a held bar note
took about a quarter of a 64-frame Reason batch in a Reason-like build on a
development machine. The letters, the same in both sets, change only the
halo's radiation point; the struck bar, its resonator, the frame and the
halo's own resonators are identical:

- **A**, the shipping 1.6.2 engine: each bar from its own key (61 sources).
- **B**: one point per octave and keyboard row, the lower row's F and the
  upper row's F#; C7 its own (11 sources).
- **C**: one point per octave, its F; C7 its own (6 sources).

Both sets played one phrase written for the test (forte C3, G4 and E5 two
seconds apart, then a C3-G3-E4 chord left to ring, 8.8 s) through the Rack
adapter's patch-demo renderer at 48 kHz, seed 20261017, 256-frame blocks.
The first set used Concert Grand Rosewood and Ambient Cathedral Bloom; B and C
matched A's whole-file RMS within 0.003 dB without trims and nulled against it
at -41 to -48 dB. That set left out the Padauk and Balafon models, whose halo
is far more present, so a second set followed on Mandinka Bala Heptatonic,
Ancestral Balafon and Chiapas Folk Fiesta, trimmed to A's RMS (at most
+0.107 dB): C nulled at -17.6, -22.2 and -25.7 dB, and B was no closer.

The owner chose C on 2026-11-09, after reading the first set's key, so the
choice was not blind, and answered that C still sounds right on the second
set. What it licensed: `HaloSourceNote` in `Source/DSP/CaptureGeometry.h`,
and `PhysicalResponse`'s Rosewood halo floor at -40 dB instead of -38 (C4 at
full Sympathetic measures -39.3 dB, against -37.7 with per-bar sources). It is
a CPU approximation, not a measured acoustic fact: a real halo radiates from
every bar. At full Sympathetic on C4 the halo's own level moves by -1.6 dB on
rosewood, +2.7 dB on padauk and -4.3 dB on balafon; Kalimba is unchanged.

## 1.6.11 — Main drive's treble and aliases

What was decided: the antialiasing of the Main preamp's soft clipper
(`Source/DSP/AnalogPreamp.h`) above Drive 10%. First-order antiderivative
antialiasing has the linear response (1 + z^-1) / 2, a zero at Nyquist, so
the wet path lost treble the clean path keeps (`−16.7 dB` at 20 kHz at a
44.1 kHz host). Restoring it also lifts the aliases near Nyquist that the
low-pass hides, and the physics does not say which trade the preamp should
make. The letters, rendered at 44.1 kHz on a phrase written for the test
(5.4 s of hard strokes in C5–C7 and a 2.5 s tail) through Hard Acrylic
Virtuoso with Drive raised from 0.10 to 0.50, 256-frame blocks, trimmed to
A's whole-file RMS (B −0.106 dB, C +0.032 dB):

- **A**, the shipping 1.6.10 engine: first-order ADAA. Small-signal
  response re 1 kHz `−2.4`, `−7.6`, `−16.7 dB` at 10, 16, 20 kHz.
- **B**: second-order ADAA with the shared library's droop compensator
  (`DroopCompensator`, r = 2 − √3): flat to Nyquist, but 3–6 dB more
  aliasing near Nyquist than A. It also failed `Maremba.DriveBehavior`'s
  alias bound (1.6 dB below the plain waveshaper's fold-back against the
  2.5 dB required), so it was not eligible to ship whatever the ear said.
- **C**: the same second-order ADAA without the compensator: the triangular
  kernel's response (1 + 4z^-1 + z^-2) / 6, `−2.9`, `−6.9`, `−9.2 dB` at 10,
  16, 20 kHz, and the fewest aliases of the three. In the onset blend
  (Drive 0.10–0.22) it is the duller at 20 kHz: at Drive 0.16, `−10.2 dB`
  against A's `−6.1`.

The owner chose **C** by ear on 2026-12-10, after reading the set's key, so
the choice was not blind. What it licensed: second-order ADAA in
`AnalogPreamp::ProcessDrive` with no droop compensation, and
`Maremba.DriveBehavior`'s state check rewritten to hold the triangular-kernel
average instead of the first-order one; its alias bound is unchanged (C
reduces fold-back 8.9 dB against the plain waveshaper at 44.1 kHz, A 6.2 dB).
It is a choice between two defensible antialiasing forms, not a measured
property of an analog preamp: the curve is authored, not modelled on a
circuit. No factory preset reaches this path (all ship at Drive 0.10, where
the stage is bypassed).

## 1.6.12 — the Quality decimators' halfband

What was decided: the halfband in every 2x decimator stage
(`HalfbandDecimator2x`, `Source/DSP/Oversampler.h`) at Quality 2x, 4x and
8x. The 1 + 1 section polyphase pair rejected only 8.3 dB at 24.1 kHz, the
image of 20 kHz at a 44.1 kHz host, but Maremba's modes stop at 19 kHz, so
above the host's Nyquist a 2x render holds only contact and noise, and
whether a steep filter is an audible improvement worth its CPU is a question
for the ear. The letters, rendered at 44.1 kHz on a phrase written for the
test (5.4 s of hard strokes in C5–C7 and a 2.5 s tail) through Hard Acrylic
Virtuoso with Quality raised from 1x to 2x, 256-frame blocks, trimmed to A's
whole-file RMS (B +0.002 dB):

- **A**, the shipping 1.6.10 engine: the library's `Fast2Halfband2x`
  coefficients. Decimator alone at 44.1 kHz: passband `−0.70 dB` at 20 kHz,
  fold-back `−8.3 dB` onto 20 kHz, `−21.9` onto 16 kHz, `−33.5` onto 10 kHz.
- **B**: the library's `Hiir19Halfband2x` coefficients (5 + 4 sections) in
  every stage, in the same compact float decimator: passband flat to
  20 kHz, fold-back `−114` to `−118 dB` from 10 to 20 kHz, the float floor.
  On the phrase the top half-octave rises 0.2 to 1.1 dB; render time about
  11% more at 2x and 15% more at 4x in the set's measurement.

There was no C: the library's other steep halfband (`Elliptic12Halfband2x`)
costs more for depth a float decimator cannot deliver.

The owner chose **B** by ear on 2026-12-10, after reading the set's key, so
the choice was not blind. What it licensed: `Hiir19Halfband2x` coefficients
in every decimator stage at 2x, 4x and 8x, with their extra minimum-phase
group delay (no latency is reported at any Quality, before or after, and the
Close, Room, Piezo and Main paths share the decimator, so they stay aligned).
It did not license the cheaper variant the key named, Hiir19 on the
host-rate stage only, which would keep the sound and cut the 4x and 8x cost;
that remains open. 1x, where every factory preset ships, bypasses the
decimators and is unchanged.

## 1.6.13 — Wave 2 HallRoom complementary lattice (`RoomAlgorithms.h`)

What changed: `HallRoom` in `Source/DSP/RoomAlgorithms.h` replaced its four
series Schroeder input allpasses with a 10-stage non-allocating
`ProtocodusDSP::filters::ComplementaryLattice<10>` input diffuser configured via
`SetGeometric(...)`, with O(1) `Reset()` and `IsSilent()` state tracking.

`FeedbackNetwork` in `Source/DSP/AcousticRoom.h` retains its factory-calibrated
three-allpass + Householder/Hadamard voicing so the 21-preset factory bank stays
within its `0.35 dB` RMS calibration bound across 44.1 / 48 / 96 kHz, and
`AnalogPreamp` (`Source/DSP/AnalogPreamp.h`) keeps zero-latency `CubicRailAdaa2`.

## 1.6.14 — 2026-12-18 — the Kalimba's board sensor at the centre

What was decided. A continuity survey found the Kalimba piezo 18 dB down on G5-A5 (MIDI 78-81) against its neighbours. Cause: at the declared sensor point x = 0.38 every board mode's bridge projection times its sensor strain had the same sign, so modes 1 (640 Hz) and 2 (1120 Hz) left an antiresonance between them (KalimbaBody.h). The board is declared, not measured, so where its sensor sits is a choice. Across x = 0.30-0.70, the centre (0.50) gave the smallest note-to-note residual (7.0 dB against 11.8 at 0.38, analytic transfer, C4-E6) and the smallest span. There mode 2's curvature is zero and modes 1 and 3 arrive with opposite signs, so no zero falls between 400 Hz and 2 kHz; a centred contact pickup is also the common placement. In the engine's piezo (chromatic C4-E6, velocity 0.6) the largest residual falls from 8.3 dB (C#6 spike; G5-G#5 hole -5.6) to 6.6 dB, but the 640 Hz mode now lifts D#5-F5 more and the span grows from 18.7 to 23.5 dB. The post-ADC gain was re-pinned at C4 by its own protocol (PiezoPickup.h).

Listening. An A–B set (A = 1.6.13, B = 1.6.14; piezo direct output, chromatic C4-E6 at velocity 0.6, 48 kHz, whole-file RMS matched to A, B -5.51 dB) was sent with this change. The owner asked for all proposed fixes to be completed; per the project's rule the candidate ships unless the owner prefers A.

## 1.6.15 — 2026-12-19 — the Kalimba's piezo under the bridge (chosen by ear)

What was decided. After 1.6.14 the owner heard "still some peak" on the piezo. It was the board's own (1,1) resonance at 640 Hz, which any sensor reading the board's bending hears, wherever it sits: D#5-F5 stood 6.6 dB over their neighbours, and E5 18.6 dB over C4. A film under the bridge's foot, as kalimba contact pickups are commonly fitted, is squeezed by the bridge force before the board colours it. It converts by PVDF's |d33| = 33 pC/N (spec), with no fitted number.

Letters (piezo direct output, chromatic C4-E6 at velocity 0.6, 48 kHz, whole-file RMS matched to A, B +12.81 dB): A = 1.6.14, film on the board's centre; B = film under the bridge. Across the run (300 ms after each strike) A spans 23.5 dB, with a largest single-note residual of +6.6 dB at E5; B spans 7.7 dB with no residual over 1.6 dB.

Choice. The owner had found 1.6.14 better than 1.6.13 but heard the peak. Under the project's rule the candidate ships unless the owner prefers A. Chosen by ear; the board stays a declared one, and so does this placement. The post-ADC gain was re-pinned at C4 by its own protocol (x 0.72073). The board's modal pickup path is gone: its plate modes fed nothing else.

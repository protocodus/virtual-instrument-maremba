#pragma once

#include "ProtocodusDSP/Control/Temperament.h"

namespace maremba {

// Traditional mallet tunings delegated to ProtocodusDSP/Control/Temperament.h
// (Equal, Bala 7-equal, Chopi timbila, Pentatonic 5-equal, Sambla, Birifor
// kogyil, and Sena valimba with deterministic per-key scatter).
enum class ETuningScale : int {
    Equal = 0,
    BalaSevenEqual = 1,
    ChopiTimbila = 2,
    PentatonicFiveEqual = 3,
    Sambla = 4,
    Gyil = 5,
    Valimba = 6,
    Count = 7
};

// Absolute cents of each pitch class above C: the scale's own degrees, before
// any key's own deviation (the measured keyboards list their middle octave).
inline const double* TuningPitchClassCents(int scale) {
    return protocodus::dsp::control::MalletPitchClassCents(
        static_cast<protocodus::dsp::control::MalletScale>(scale)).data();
}

namespace detail {

inline bool IsDegreeKey(int scale, int noteNumber) {
    return protocodus::dsp::control::IsMalletDegreeKey(
        static_cast<protocodus::dsp::control::MalletScale>(scale), noteNumber);
}

inline double KeyScatter(int scale, int noteNumber) {
    return protocodus::dsp::control::KeyScatter(scale, noteNumber);
}

inline double KeyScatterCents(int scale) {
    return protocodus::dsp::control::MalletKeyScatterCents(
        static_cast<protocodus::dsp::control::MalletScale>(scale));
}

} // namespace detail

// Offset of a MIDI note from equal temperament under the given scale: a
// degree key's own tuning, or halfway along between the degree keys either
// side (so chromatic runs rise).
inline double TuningOffsetCents(int scale, int noteNumber) {
    return protocodus::dsp::control::MalletOffsetCents(
        static_cast<protocodus::dsp::control::MalletScale>(scale), noteNumber);
}

} // namespace maremba

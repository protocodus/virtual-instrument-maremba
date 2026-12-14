#pragma once

#include "DspMath.h"
#include "MarimbaModel.h"
#include "ProtocodusDSP/Modal/SurfaceRadiation.h"

namespace maremba {

// Mode shapes along the bar (x = 0..1) or tine (x = 0 at the bridge, 1 at the
// free end). Bars use the generated carved-bar shapes for their first modes
// and uniform free-free shapes above; both are normalized to max |phi| = 1 and
// positive at x = 0, the convention of the generated modal masses. Everything
// here runs at note-on only.

// Free-free Euler-Bernoulli bar, mode m (0 = fundamental). Delegated to
// ProtocodusDSP/Modal/SurfaceRadiation.h.
inline double UniformBarShape(int mode, double x) {
    return protocodus::dsp::modal::UniformBarShape(mode, x);
}

// Carved bar shape: Catmull-Rom interpolation of the half-bar samples.
inline double BarShape(const BarKey& key, int mode, double x) {
    if (mode >= kBarShapedModes) return UniformBarShape(mode, x);
    x = Clamp(x, 0.0, 1.0);
    double sign = 1.0;
    if (x > 0.5) {
        x = 1.0 - x;
        if (mode % 2) sign = -1.0;
    }
    const double* s = key.shape[mode];
    const double u = x / 0.5 * (kBarShapePoints - 1);
    const int i = Clamp(static_cast<int>(u), 0, kBarShapePoints - 2);
    const double t = u - i;
    // Mirror samples across x = 0.5 by parity; extrapolate linearly at x = 0.
    const auto at = [&](int k) {
        if (k < 0) return 2.0 * s[0] - s[1];
        if (k >= kBarShapePoints) {
            const int mirrored = 2 * (kBarShapePoints - 1) - k;
            return (mode % 2 ? -1.0 : 1.0) * s[Max(mirrored, 0)];
        }
        return s[k];
    };
    const double p0 = at(i - 1), p1 = at(i), p2 = at(i + 1), p3 = at(i + 2);
    const double value = p1 + 0.5 * t * (p2 - p0 + t * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3
                       + t * (3.0 * (p1 - p2) + p3 - p0)));
    return sign * value;
}

// Displacement shape of a mounted tine (rigid-bridge solution, integral of
// phi^2 over the whole two-span beam = 1 in free-length units).
inline double TineShape(int mode, double position) {
    return KalimbaFullModeShape(mode, Clamp(position, 0.0, 1.0));
}

// Force projection averaged over a contact patch of the given width
// (fraction of the length), five-point Gauss-Legendre.
template <typename Shape>
inline double FootprintAverage(Shape&& shape, double x, double width) {
    return protocodus::dsp::modal::FootprintAverage(shape, x, width);
}

// Mean square over the patch: the part of a mode the contact can damp even
// where opposite lobes cancel its force projection.
template <typename Shape>
inline double FootprintMeanSquare(Shape&& shape, double x, double width) {
    return protocodus::dsp::modal::FootprintMeanSquare(shape, x, width);
}

} // namespace maremba

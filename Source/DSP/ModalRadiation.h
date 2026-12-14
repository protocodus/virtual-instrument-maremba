#pragma once

#include "DspMath.h"
#include "MarimbaModel.h"
#include "ModalExcitation.h"
#include "ProtocodusDSP/Modal/SurfaceRadiation.h"

namespace maremba {

using ModalRadiationCoefficient = protocodus::dsp::modal::ModalRadiationCoefficient;
using ModalRadiationPoint = protocodus::dsp::modal::ModalRadiationPoint;

struct ModalRadiationGeometry {
    double length, width;
    ModalRadiationPoint close, far;
    double closeStrength, farStrength;
};

struct ModalRadiationReadout {
    ModalRadiationCoefficient close, far;
};

// Dimensions and microphone positions are deliberately voiced approximations,
// not measurements of four named specimens. L~1/sqrt(f0) is the uniform-beam
// scaling at fixed thickness; actual undercuts/tine supports modify that law.
// Rosewood's mid-register scale is consistent with the 0.373--0.423 m F#3 bars
// measured by Beaton & Scavone (ISMA 2019). Other families are not calibrated.
// Bars take their length and width from the generated carved-bar geometry.
inline ModalRadiationGeometry GetModalRadiationGeometry(EMarimbaModel model, double fundamentalHz,
                                                        double barLength = 0.0, double barWidth = 0.0) {
    const double scale = FastSqrt(261.625565 / Clamp(fundamentalHz, 16.0, 20000.0));
    if (model == EMarimbaModel::KalimbaArtisan) {
        const double length = Clamp(.061 * Pow(261.625565 / Clamp(fundamentalHz, 16.0, 20000.0), .55),
                                    .018, .120);
        return {length, .0045, {.88 * length, .008, .028},
                {.55 * length, .12, .60}, .12, .28};
    }
    const double length = barLength > 0.0 ? barLength : Clamp(.350 * scale, .115, .720);
    const double width = barWidth > 0.0 ? barWidth : Clamp(.055 * FastSqrt(scale), .030, .080);
    return {length, width, {.33 * length, .020, .080},
            {.55 * length, .25, .90}, 1.0, 1.0};
}

// Pressure from the moving bar face scales with its emitting area. The
// existing model-specific pressure calibration is the C4 bar reference;
// carrying its area to every key would make small treble bars unrealistically
// strong acceleration sources. Carving changes thickness/shapes, not the
// face's length and width. This relative conversion is not absolute SPL:
// the geometry and microphone positions remain voiced approximations.
inline double BarAcousticAreaScale(EMarimbaModel model, double length, double width) {
    // C4 is an exact generated anchor. Read only its face dimensions rather
    // than interpolating every mode and carving shape again on each strike.
    constexpr int referenceIndex = 12;
    static_assert(kRosewoodBars[referenceIndex].midi == 60.0
               && kHormigoBars[referenceIndex].midi == 60.0
               && kBalafonBars[referenceIndex].midi == 60.0, "C4 bar anchor moved");
    const auto& reference = BarAnchors(model)[referenceIndex];
    return length * width / (reference.lengthM * reference.widthM);
}

// 64-point Gauss-Legendre rule on [0, 1] and Rayleigh top-face surface
// radiation projection, delegated to ProtocodusDSP/Modal/SurfaceRadiation.h.
inline constexpr int kRadiationNodes = protocodus::dsp::modal::kSurfaceRadiationNodes;
using ModalRadiationNode = protocodus::dsp::modal::SurfaceRadiationNode;
inline constexpr const ModalRadiationNode (&kModalRadiationNodes)[kRadiationNodes] =
    protocodus::dsp::modal::kSurfaceRadiationTable;
using ModalRadiationPaths = protocodus::dsp::modal::ModalRadiationPaths;

inline ModalRadiationPaths PrepareModalRadiationPaths(const ModalRadiationGeometry& geometry,
                                                      const ModalRadiationPoint& microphone) {
    return protocodus::dsp::modal::PrepareModalRadiationPaths(geometry.length, geometry.width, microphone);
}

using protocodus::dsp::modal::ProjectModalSurface;

inline ModalRadiationCoefficient ProjectModalSurface(const double* shapeAtNodes, double frequencyHz,
        const ModalRadiationGeometry& geometry, const ModalRadiationPoint& microphone) {
    return protocodus::dsp::modal::ProjectModalSurface(
        shapeAtNodes, frequencyHz, PrepareModalRadiationPaths(geometry, microphone));
}

// Acoustically short-circuited bare-bar direct radiation dipole efficiency,
// normalized to C4's tuned 4:1 partial (1046.502261 Hz, 55 mm width).
inline double BarDirectRadiationScale(double frequencyHz, double width) {
    return protocodus::dsp::modal::BarDirectRadiationScale(frequencyHz, width);
}

// Both microphones' paths for one strike.
struct ModalRadiationSetup {
    ModalRadiationPaths close, far;
    double closeStrength, farStrength;
};

inline ModalRadiationSetup PrepareModalRadiation(const ModalRadiationGeometry& geometry) {
    return {PrepareModalRadiationPaths(geometry, geometry.close), PrepareModalRadiationPaths(geometry, geometry.far),
            geometry.closeStrength, geometry.farStrength};
}

inline ModalRadiationReadout ComputeModalRadiation(int mode, double frequencyHz,
        const ModalRadiationSetup& setup, const double* shapeAtNodes) {
    // The fundamental's direct field is carried by the dipole efficiency;
    // Upper bar modes use the complete signed surface field: retaining an
    // unprojected point-source share would bypass opposite-lobe cancellation
    // and add a coherent acceleration spike on hard strikes. Tines retain
    // their existing small correction; most of their sound leaves through
    // the bridge. Fixed quadrature keeps trigger work bounded.
    if (mode == 0) return {};
    const auto blend = [](ModalRadiationCoefficient field, double strength) {
        strength = Clamp(strength, 0.0, 1.0);
        return ModalRadiationCoefficient{1.0 - strength + strength * field.real,
                                         strength * field.imag};
    };
    return {blend(ProjectModalSurface(shapeAtNodes, frequencyHz, setup.close), setup.closeStrength),
            blend(ProjectModalSurface(shapeAtNodes, frequencyHz, setup.far), setup.farStrength)};
}

inline ModalRadiationReadout ComputeModalRadiation(int mode, double frequencyHz,
        const ModalRadiationGeometry& geometry, const double* shapeAtNodes) {
    if (mode == 0) return {};
    return ComputeModalRadiation(mode, frequencyHz, PrepareModalRadiation(geometry), shapeAtNodes);
}

} // namespace maremba

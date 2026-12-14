#pragma once

#include "DspMath.h"
#include "MarimbaModel.h"
#include "ProtocodusDSP/Circuits/PiezoChargeAmp.h"

namespace maremba {

struct ReferencePVDFPatch : protocodus::dsp::circuits::ReferencePVDFPatch {
    ReferencePVDFPatch(double l = 0.025, double w = 0.012) noexcept
        : protocodus::dsp::circuits::ReferencePVDFPatch{l, w} {}

    static ReferencePVDFPatch ForModel(EMarimbaModel model) {
        if (model == EMarimbaModel::KalimbaArtisan) return {0.0252, 0.024};
        const auto patch = kBarPickupPatches[Clamp(static_cast<int>(model), 0, 2)];
        return {patch.lengthM, patch.widthM};
    }
};

class ReferenceChargeAmp : public protocodus::dsp::circuits::ReferenceChargeAmp {
public:
    ReferenceChargeAmp() noexcept {
        Configure(kReferenceRate, ReferencePVDFPatch::ForModel(EMarimbaModel::ImperialRosewood), Components{});
    }
};

} // namespace maremba

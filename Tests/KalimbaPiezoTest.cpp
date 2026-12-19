// Independent SI pickup checks. A single film under the bridge follows the
// mechanical bridge force; nominal per-tine and acoustic feeds cannot bypass it.
#include "MarembaEngine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <memory>

namespace maremba {
struct MarembaVoiceTestAccess {
    static void ChargeLegacy(MarembaVoice& v) { v.mPickup.Process(100., 50., 20.); }
};
struct MarembaEngineTestAccess {
    static void PoisonLegacy(MarembaEngine& e) {
        for (auto& v : e.mVoices) if (v.IsActive()) MarembaVoiceTestAccess::ChargeLegacy(v);
    }
    static double SharedEnergy(const MarembaEngine& e) { return e.mKalimbaPickup.StateEnergy(); }
};
}
namespace {
using namespace maremba;
int checks = 0;
void require(bool ok, const char* text) {
    ++checks;
    if (!ok) { std::cerr << "FAIL " << text << '\n'; std::exit(1); }
}
// The film under the bridge (1.6.15): the bridge force squeezes it through
// its thickness, which converts by |d33| = 33 pC/N; the shared patch converts
// an in-plane strain by d31 E A = 23 pC/N x 2 GPa x 25.2 x 24 mm. Literal
// numbers, independent of production's constants.
constexpr double kStrainPerNewton = 33.e-12 / (23.e-12 * 2.e9 * (.0252 * .024));
double process(KalimbaBody& body, double force, double air = 0) {
    KalimbaBoxDrive drive; drive.board=force; drive.air=air;
    double close=0,far=0,plate=0,side=0,strain=0;
    body.Process(drive,.6,.8,close,far,plate,side,nullptr,&strain);
    return strain;
}
void geometryAndStatic() {
    const auto film=ReferencePVDFPatch::ForModel(EMarimbaModel::KalimbaArtisan);
    require(film.lengthM==KalimbaPlatePickup::kPatchLength && film.widthM==KalimbaPlatePickup::kPatchWidth,
            "film capacitance and mechanical footprint differ");
    require(std::abs(KalimbaPlatePickup::BridgeStrainPerNewton()/kStrainPerNewton-1)<1.e-12,
            "bridge film strain differs from |d33| F / (d31 E A)");
    // The charge the patch then gives is |d33| per newton.
    require(std::abs(film.ChargeFromStrain(KalimbaPlatePickup::BridgeStrainPerNewton())/33.e-12-1)<1.e-12,
            "bridge film does not convert by d33");
    for(double rate:{44100.,96000.,768000.}) {
        KalimbaBody body; body.Configure(rate);
        double strain=0;
        for(int i=0;i<int(rate);++i) strain=process(body,1);
        require(std::abs(strain/kStrainPerNewton-1)<1.e-12,"held bridge force does not give its film strain");
        body.Reset();
        for(int i=0;i<1000;++i) require(process(body,0,std::sin(.1*i))==0,
                "uncalibrated cavity audio is incorrectly converted into physical charge");
        body.Reset();
        require(body.Energy()==0 && process(body,0)==0,"body reset is not exact silence");
    }
    std::cout<<"STATIC strain_per_newton="<<kStrainPerNewton<<'\n';
}
// Under the bridge the film follows the force at every frequency: the board's
// resonances (640, 1120, 1900 Hz) must not reach it.
void frequencyAndLifecycle() {
    double maxError=0;
    for(double rate:{44100.,48000.,96000.,192000.,768000.}) for(double hz:{20.,100.,261.625565,640.,1120.,1900.,4000.}) {
        KalimbaBody body;body.Configure(rate);
        const int samples=int(std::ceil(rate*std::max(.05,8/hz)));
        for(int i=0;i<samples;++i){const double f=std::cos(kTwoPiD*hz*i/rate),y=process(body,f);
            maxError=std::max(maxError,std::abs(y-kStrainPerNewton*f)/kStrainPerNewton);}
        require(maxError<1.e-12,"bridge film strain does not follow the bridge force");
        for(int i=0;i<int(rate*2);++i){process(body,0);if(i%64==0)body.FlushTiny();}
        body.FlushTiny();
        require(body.Energy()==0 && body.HasNoSubnormalState(),"body did not drain cleanly");
    }
    std::cout<<"TRANSFER cases=35 max_relative_error="<<maxError<<'\n';
}
using Block=std::array<std::array<float,64>,7>;
void render(MarembaEngine& e,Block& b){e.RenderBatch(b[0].data(),b[1].data(),b[2].data(),b[3].data(),b[4].data(),b[5].data(),b[6].data(),64);}
void singleSensorEngine() {
    double maxDifference=0,energy=0;
    for(double rate:{44100.,96000.})for(int quality:{0,2}) {
        auto a=std::make_unique<MarembaEngine>(rate),b=std::make_unique<MarembaEngine>(rate);
        EngineParameters p;p.model=3;p.oversampling=quality;p.artifacts=p.strikeJitter=p.detune=0;
        p.preampDrive=p.compAmount=p.warmth=0;p.piezoLevel=1;
        a->SetParameters(p);b->SetParameters(p);a->Reset();b->Reset();
        for(int note:{48,60,67,84}){a->NoteOn(note,.8f);b->NoteOn(note,.8f);}
        MarembaEngineTestAccess::PoisonLegacy(*b);
        Block x{},y{};
        for(int block=0;block<48;++block){render(*a,x);render(*b,y);
            for(int ch=0;ch<7;++ch)for(int i=0;i<64;++i){
                const double diff=std::abs(double(x[ch][i])-y[ch][i]);maxDifference=std::max(maxDifference,diff);
                require(diff==0,"per-tine legacy pickup bypasses the shared board sensor");
                if(ch==6)energy+=x[ch][i]*x[ch][i];}}
        require(MarembaEngineTestAccess::SharedEnergy(*a)>0,"real tines do not excite the shared charge amplifier");
        a->Reset();render(*a,x);for(float v:x[6])require(v==0,"engine reset retains piezo output");
    }
    require(energy>1.e-6,"single-sensor isolation test rendered silence");
    std::cout<<"ENGINE cases=4 legacy_feed_difference="<<maxDifference<<" piezo_energy="<<energy<<'\n';
}
}
int main(){std::cout<<std::setprecision(12);geometryAndStatic();frequencyAndLifecycle();singleSensorEngine();std::cout<<"PASS KalimbaPiezoTest checks="<<checks<<'\n';}

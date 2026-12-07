#pragma once

#include "KalimbaBody.h"
#include "RoomAlgorithms.h"
#include <array>

namespace maremba {

class MicMixer {
public:
    // Master mix scale of the three mic buses (also applied to the direct outs).
    static constexpr float kMasterMixScale = 0.65f;

    MicMixer() {
        // Keyboard geometry is fixed. Evaluate the four trigonometric gains
        // once, not for every voice at every oversampled audio frame.
        for (int note = 0; note < 128; ++note) {
            const float position = Clamp((static_cast<float>(note) - 36.0f) / 60.0f, 0.0f, 1.0f);
            const float bipolar = (position - 0.5f) * 2.0f;
            const double closeAngle = (bipolar * 0.45 + 0.5) * dsp_math::kHalfPi;
            const double farAngle = (bipolar * 0.25 + 0.5) * dsp_math::kHalfPi;
            double sClose = 0.0, cClose = 1.0, sFar = 0.0, cFar = 1.0;
            SinCos(closeAngle, sClose, cClose);
            SinCos(farAngle, sFar, cFar);
            mPan[note] = {static_cast<float>(cClose), static_cast<float>(sClose),
                          static_cast<float>(cFar), static_cast<float>(sFar)};
            // A kalimba's tines lie across its bridge low in the middle,
            // rising outward to either side (KalimbaTineSide).
            const double side = KalimbaTineSide(note);
            const double tineClose = (side * 0.40 + 0.5) * dsp_math::kHalfPi;
            const double tineFar = (side * 0.25 + 0.5) * dsp_math::kHalfPi;
            double stClose = 0.0, ctClose = 1.0, stFar = 0.0, ctFar = 1.0;
            SinCos(tineClose, stClose, ctClose);
            SinCos(tineFar, stFar, ctFar);
            mTinePan[note] = {static_cast<float>(ctClose), static_cast<float>(stClose),
                              static_cast<float>(ctFar), static_cast<float>(stFar)};
        }
    }

    // Not realtime safe: reserve the room's delay memory (see AcousticRoom::Allocate).
    void Allocate(double maxSampleRate) {
        mRoom.Allocate(maxSampleRate);
    }

    // Realtime safe: changes the room's active delay lengths (clears the tail).
    void SetSampleRate(double sampleRate) {
        mRoom.SetSampleRate(sampleRate);
    }

    void Reset() {
        mRoom.Reset();
    }
    void SetRoomType(int type) { mRoom.SetType(type); }

    // Process a sample from a voice at a specific MIDI note: placed by the
    // keyboard for a bar, by the bridge layout for a tine.
    void MixVoiceSample(int noteNumber, bool tine, float closeIn, float farIn, float piezoIn,
                        float& accCloseL, float& accCloseR,
                        float& accFarL, float& accFarR,
                        float& accPiezo)
    {
        const auto& pan = (tine ? mTinePan : mPan)[Clamp(noteNumber, 0, 127)];
        accCloseL += closeIn * pan.closeL;
        accCloseR += closeIn * pan.closeR;
        // Far microphones use the same softer keyboard panning as before.
        accFarL += farIn * pan.farL;
        accFarR += farIn * pan.farR;

        // Piezo is direct contact (mono)
        accPiezo += piezoIn;
    }

    // Build each capture independently, then apply its coefficient once.
    // Direct taps are before all three coefficients and stereo width; Room
    // retains its complete acoustic response even when its mix coefficient is 0.
    void ProcessFrame(float inCloseL, float inCloseR,
                      float inFarL, float inFarR,
                      float inPiezo,
                      float closeLevel, float farLevel, float piezoLevel,
                      float stereoWidth,
                      float& outMainL, float& outMainR,
                      float& outDirectCloseL, float& outDirectCloseR,
                      float& outDirectFarL, float& outDirectFarR,
                      float& outDirectPiezo)
    {
        // 1. Close Mic — direct
        outDirectCloseL = inCloseL;
        outDirectCloseR = inCloseR;

        // 2. Far/Room Mic — through the selected Wood, Chamber or Hall algorithm
        float farDryL = 0.0f, farDryR = 0.0f, roomWetL = 0.0f, roomWetR = 0.0f;
        // A fixed acoustic wet/dry calibration near the factory Room range.
        // The former squared law hid an excessively hot unity reverb return;
        // removing that square must not also turn a typical small Room blend
        // into a reverb-dominated signal. Only farLevel below is user gain.
        constexpr float roomCaptureCalibration = 0.25f;
        mRoom.Process(inFarL, inFarR, roomCaptureCalibration, farDryL, farDryR, roomWetL, roomWetR);
        outDirectFarL = farDryL + roomWetL;
        outDirectFarR = farDryR + roomWetR;

        // 3. Piezo Contact Pickup — direct
        outDirectPiezo = inPiezo;

        // 4. Combined Master Stereo Outputs (scaled with clean headroom)
        // Strictly zero if all mic levels are turned down
        float dryL = ((outDirectCloseL * closeLevel) + (farDryL * farLevel) + (outDirectPiezo * piezoLevel * 0.707f)) * kMasterMixScale;
        float dryR = ((outDirectCloseR * closeLevel) + (farDryR * farLevel) + (outDirectPiezo * piezoLevel * 0.707f)) * kMasterMixScale;
        float wetL = roomWetL * farLevel * kMasterMixScale;
        float wetR = roomWetR * farLevel * kMasterMixScale;

        // 5. Stereo Width (Mid-Side) on the main bus: 0 = mono, 1 = natural, 2 = wide.
        // The decorrelated room return is never widened past natural (side gain
        // min(width, 1)), so wide settings do not turn it side-heavy.
        const float width = Clamp(stereoWidth, 0.0f, 2.0f);
        const float mid = (dryL + dryR + wetL + wetR) * 0.5f;
        const float side = (dryR - dryL) * 0.5f * width + (wetR - wetL) * 0.5f * Min(width, 1.0f);
        outMainL = mid - side;
        outMainR = mid + side;
    }

private:
    struct Pan { float closeL, closeR, farL, farR; };
    std::array<Pan, 128> mPan{}, mTinePan{};
    RoomBank mRoom;
};

} // namespace maremba

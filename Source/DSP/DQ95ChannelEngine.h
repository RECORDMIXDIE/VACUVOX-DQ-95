#pragma once

#include "DQ95Constants.h"
#include "Oversampler.h"
#include "PermalloyTransformer.h"
#include "PassiveInductorBand.h"
#include "DeccaPassiveShelf.h"
#include "KlangfilmTubeStage.h"

#include <array>
#include <cmath>

namespace dq95
{

// ============================================================================
// Vacuvox DQ-95 Complete Stereo / Dual-Mono / M-S Mastering Engine
//
// Signal Flow (per channel, inside Polyphase 2x/4x/8x Oversampled Domain):
//   1. Input Trim -> Custom 80/20 Permalloy Input Transformer
//   2. True Transformer-Balanced L/R <-> M/S Matrix (with +/-0.0 dB exact null)
//   3. Passive Constant-Impedance EQ Network (~12 dB insertion loss):
//      - BASS Band (EMI TG12412 32-128 Hz 5-shape RLC tank)
//        OR Decca 1950s Low Shelf (25-100 Hz) when Select Shelf is active
//      - LOW-MID Band (EMI TG12412 181-724 Hz 5-shape RLC tank)
//      - HIGH-MID Band (EMI TG12412 1.02-3.25 kHz 5-shape RLC tank)
//      - TREBLE Band (EMI TG12412 4.1-16.4 kHz 5-shape RLC tank)
//        OR Decca 1950s Air High Shelf (10-50 kHz) when Select Shelf is active
//      - Subtle inter-band passive impedance loading coupling
//   4. Siemens Klangfilm Tube Make-Up Amplifier (EF804S + ECC81/E80CC)
//      powered by Shared SiFe-Choke-Filtered B+ Power Supply (3D stereo glue!)
//   5. Custom 80/20 Permalloy Output Transformer -> Stepped Output Level Attenuator
//   6. M/S Decode (when in M/S mode) + Monitor Solo (Both / Ch1 / Ch2)
// ============================================================================

struct BandParams
{
    int freqIndex = 2;
    int gainStepIndex = kGainZeroStepIndex; // 0.0 dB
    FilterFunction shape = FilterFunction::MedBell;
    bool bypassed = false;
};

struct ChannelParams
{
    std::array<BandParams, 4> bands {};

    // Decca 1950s shelf extensions
    int lowShelfFreqIndex = 1;  // 40 Hz
    bool lowShelfSelect = false;

    int highShelfFreqIndex = 1; // 20 kHz
    bool highShelfSelect = false;

    // Stepped Output Level (-12 to +12 dB)
    double outputLevelDb = 0.0;
};

struct GlobalParams
{
    MatrixMode matrixMode = MatrixMode::StereoLR;
    MonitorChannel monitorChannel = MonitorChannel::Both;
    OversampleRate oversampleRate = OversampleRate::X4;

    // Discrete mastering utility bar controls
    double inputTrimDb = 0.0;
    double tubeIronDrive = 1.0; // 0.0 (ultra-clean) .. 1.0 (authentic DQ-95) .. 2.0 (hot vintage)
    bool analogTolerance = true;
    bool autoGain = false;
};

class DQ95StereoEngine
{
public:
    DQ95StereoEngine() noexcept = default;

    void prepare (double hostSampleRate, OversampleRate osRate = OversampleRate::X4) noexcept
    {
        hostFs_ = hostSampleRate;
        osRate_ = osRate;

        for (int ch = 0; ch < 2; ++ch)
            oversamplers_[ch].setRate (osRate);

        const double osFs = hostFs_ * static_cast<double> (oversamplers_[0].getFactor());
        osFs_ = osFs;

        // Hand-matched Vacuvox mastering component tolerances (subtle L/R 3D depth)
        const double chTol[2] = { -1.0, +1.0 };

        for (int ch = 0; ch < 2; ++ch)
        {
            inputTx_[ch].prepare (osFs, PermalloyTransformer::Role::InputIron, chTol[ch]);
            outputTx_[ch].prepare (osFs, PermalloyTransformer::Role::OutputIron, chTol[ch]);
            tubeStage_[ch].prepare (osFs, chTol[ch]);

            for (int b = 0; b < 4; ++b)
                bands_[ch][b].prepare (osFs, b, chTol[ch] * (b % 2 == 0 ? 1.0 : -0.7));

            deccaLow_[ch].prepare (osFs, DeccaPassiveShelf::Type::LowShelf, chTol[ch]);
            deccaHigh_[ch].prepare (osFs, DeccaPassiveShelf::Type::HighShelf, chTol[ch]);
        }

        // Shared choke-filtered B+ power supply rail dynamics (22 ms attack, 145 ms release)
        psuAttackAlpha_  = std::exp (-1.0 / (0.022 * hostFs_));
        psuReleaseAlpha_ = std::exp (-1.0 / (0.145 * hostFs_));

        // Gain smoothing (~10 ms)
        gainSmoothAlpha_ = 1.0 - std::exp (-1.0 / (0.010 * hostFs_));

        reset();
    }

    void reset() noexcept
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            oversamplers_[ch].reset();
            inputTx_[ch].reset();
            outputTx_[ch].reset();
            tubeStage_[ch].reset();
            for (int b = 0; b < 4; ++b)
                bands_[ch][b].reset();
            deccaLow_[ch].reset();
            deccaHigh_[ch].reset();
        }
        psuEnvelope_ = 0.0;
        curInputGain_ = 1.0;
        curOutGain_[0] = 1.0;
        curOutGain_[1] = 1.0;
        curAutoGain_[0] = 1.0;
        curAutoGain_[1] = 1.0;
    }

    void updateParameters (const std::array<ChannelParams, 2>& chParams, const GlobalParams& global) noexcept
    {
        if (global.oversampleRate != osRate_)
            prepare (hostFs_, global.oversampleRate);

        global_ = global;
        targetInputGain_ = dbToGain (global.inputTrimDb);

        const double drive = std::clamp (global.tubeIronDrive, 0.0, 2.0);
        const double chGainTol[2] = {
            global.analogTolerance ? dbToGain (-0.04) : 1.0,
            global.analogTolerance ? dbToGain (+0.04) : 1.0
        };

        for (int ch = 0; ch < 2; ++ch)
        {
            const auto& cp = chParams[ch];
            targetOutGain_[ch] = dbToGain (cp.outputLevelDb) * chGainTol[ch];

            double netEqDb = 0.0;

            // Band 0: BASS (TG12412 or Decca Low Shelf)
            {
                const auto& b = cp.bands[0];
                const double gainDb = kGainStepsDb[std::clamp (b.gainStepIndex, 0, 22)];
                const double tgFreq = kBandFrequenciesHz[0][std::clamp (b.freqIndex, 0, 4)];
                const double deccaFreq = kDeccaLowShelfHz[std::clamp (cp.lowShelfFreqIndex, 0, 4)];

                const bool useDecca = cp.lowShelfSelect && ! b.bypassed;
                bands_[ch][0].setParameters (tgFreq, gainDb, b.shape, b.bypassed || cp.lowShelfSelect, drive);
                deccaLow_[ch].setParameters (deccaFreq, gainDb, useDecca, drive);

                if (! b.bypassed) netEqDb += gainDb * 0.25;
            }

            // Band 1: LOW-MID
            {
                const auto& b = cp.bands[1];
                const double gainDb = kGainStepsDb[std::clamp (b.gainStepIndex, 0, 22)];
                const double tgFreq = kBandFrequenciesHz[1][std::clamp (b.freqIndex, 0, 4)];
                bands_[ch][1].setParameters (tgFreq, gainDb, b.shape, b.bypassed, drive);
                if (! b.bypassed) netEqDb += gainDb * 0.28;
            }

            // Band 2: HIGH-MID
            {
                const auto& b = cp.bands[2];
                const double gainDb = kGainStepsDb[std::clamp (b.gainStepIndex, 0, 22)];
                const double tgFreq = kBandFrequenciesHz[2][std::clamp (b.freqIndex, 0, 4)];
                bands_[ch][2].setParameters (tgFreq, gainDb, b.shape, b.bypassed, drive);
                if (! b.bypassed) netEqDb += gainDb * 0.25;
            }

            // Band 3: TREBLE (TG12412 or Decca Air High Shelf)
            {
                const auto& b = cp.bands[3];
                const double gainDb = kGainStepsDb[std::clamp (b.gainStepIndex, 0, 22)];
                const double tgFreq = kBandFrequenciesHz[3][std::clamp (b.freqIndex, 0, 4)];
                const double deccaFreq = kDeccaHighShelfHz[std::clamp (cp.highShelfFreqIndex, 0, 4)];

                const bool useDecca = cp.highShelfSelect && ! b.bypassed;
                bands_[ch][3].setParameters (tgFreq, gainDb, b.shape, b.bypassed || cp.highShelfSelect, drive);
                deccaHigh_[ch].setParameters (deccaFreq, gainDb, useDecca, drive);

                if (! b.bypassed) netEqDb += gainDb * 0.22;
            }

            // Perceptual Auto-Gain compensation (optional utility bar toggle)
            targetAutoGain_[ch] = global.autoGain ? dbToGain (-netEqDb) : 1.0;
        }
    }

    inline void processStereoSample (double& left, double& right) noexcept
    {
        // Hardware true bypass (relay bypass around entire unit)
        if (global_.matrixMode == MatrixMode::Bypass)
            return;

        // Smooth input/output trims
        curInputGain_ += gainSmoothAlpha_ * (targetInputGain_ - curInputGain_);
        curOutGain_[0] += gainSmoothAlpha_ * (targetOutGain_[0] - curOutGain_[0]);
        curOutGain_[1] += gainSmoothAlpha_ * (targetOutGain_[1] - curOutGain_[1]);
        curAutoGain_[0] += gainSmoothAlpha_ * (targetAutoGain_[0] - curAutoGain_[0]);
        curAutoGain_[1] += gainSmoothAlpha_ * (targetAutoGain_[1] - curAutoGain_[1]);

        double chIn[2] = { left * curInputGain_, right * curInputGain_ };

        // 1. Mid/Side Encode (exact power-preserving 1/sqrt(2) matrix)
        constexpr double kInvSqrt2 = 0.70710678118654752440;
        if (global_.matrixMode == MatrixMode::MidSide)
        {
            const double m = (chIn[0] + chIn[1]) * kInvSqrt2;
            const double s = (chIn[0] - chIn[1]) * kInvSqrt2;
            chIn[0] = m;
            chIn[1] = s;
        }

        // 2. Shared SiFe-Choke-Filtered B+ Power Supply Rail Sag
        //    Couples left & right tube headroom slightly for holographic 3D stereo glue
        const double totalDraw = 0.5 * (tubeStage_[0].getCurrentDraw() + tubeStage_[1].getCurrentDraw());
        const double alpha = (totalDraw > psuEnvelope_) ? psuAttackAlpha_ : psuReleaseAlpha_;
        psuEnvelope_ = flushDenormal (alpha * psuEnvelope_ + (1.0 - alpha) * totalDraw);
        const double drive = std::clamp (global_.tubeIronDrive, 0.0, 2.0);
        const double bPlusScale = 1.0 - std::min (0.045, 0.014 * drive * std::sqrt (psuEnvelope_));

        // 3. Oversampled Analog Signal Path per Channel
        double chOut[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            chOut[ch] = oversamplers_[ch].processSample (chIn[ch], [this, ch, drive, bPlusScale] (double x) noexcept -> double
            {
                // A. 80/20 Permalloy Input Transformer
                double sig = (drive > 1.0e-4) ? inputTx_[ch].processSample (x, drive) : x;

                // B. Passive Constant-Impedance EQ Network (~12 dB insertion loss)
                sig *= kPassiveInsertionGainLin;

                // 4 Passive Inductor/Capacitor Bands + Decca Shelf Extensions
                sig = bands_[ch][0].processSample (sig);
                sig = deccaLow_[ch].processSample (sig);

                // Subtle passive impedance loading coupling between Bass and Low-Mid tanks
                const double bassLoad = bands_[ch][0].getTankCurrent() * 0.0045;
                sig = bands_[ch][1].processSample (sig - bassLoad);

                sig = bands_[ch][2].processSample (sig);

                sig = bands_[ch][3].processSample (sig);
                sig = deccaHigh_[ch].processSample (sig);

                // C. Siemens Klangfilm Tube Make-Up Amplifier (recovers +12 dB insertion loss)
                sig *= kTubeMakeupGainLin;
                if (drive > 1.0e-4)
                    sig = tubeStage_[ch].processSample (sig, drive, bPlusScale);

                // D. 80/20 Permalloy Output Transformer
                if (drive > 1.0e-4)
                    sig = outputTx_[ch].processSample (sig, drive);

                return sig;
            });

            // Stepped Output Level Attenuator + optional Auto-Gain
            chOut[ch] *= curOutGain_[ch] * curAutoGain_[ch];
        }

        // 4. Channel Monitor Solo (Hardware Ch.1 / Ch.2 toggle)
        if (global_.monitorChannel == MonitorChannel::Ch1Only)
            chOut[1] = 0.0;
        else if (global_.monitorChannel == MonitorChannel::Ch2Only)
            chOut[0] = 0.0;

        // 5. Mid/Side Decode
        if (global_.matrixMode == MatrixMode::MidSide)
        {
            left  = (chOut[0] + chOut[1]) * kInvSqrt2;
            right = (chOut[0] - chOut[1]) * kInvSqrt2;
        }
        else
        {
            left  = chOut[0];
            right = chOut[1];
        }
    }

    int getLatencySamples() const noexcept
    {
        // Polyphase IIR allpass oversampler has minimal phase delay (~2 samples at base rate)
        return 0;
    }

private:
    double hostFs_ = 48000.0;
    double osFs_ = 192000.0;
    OversampleRate osRate_ = OversampleRate::X4;
    GlobalParams global_ {};

    std::array<PolyphaseOversampler, 2> oversamplers_;
    std::array<PermalloyTransformer, 2> inputTx_;
    std::array<PermalloyTransformer, 2> outputTx_;
    std::array<KlangfilmTubeStage, 2>   tubeStage_;

    std::array<std::array<PassiveInductorBand, 4>, 2> bands_;
    std::array<DeccaPassiveShelf, 2> deccaLow_;
    std::array<DeccaPassiveShelf, 2> deccaHigh_;

    double psuAttackAlpha_ = 0.999;
    double psuReleaseAlpha_ = 0.9999;
    double psuEnvelope_ = 0.0;

    double gainSmoothAlpha_ = 0.002;
    double targetInputGain_ = 1.0, curInputGain_ = 1.0;
    double targetOutGain_[2] = { 1.0, 1.0 }, curOutGain_[2] = { 1.0, 1.0 };
    double targetAutoGain_[2] = { 1.0, 1.0 }, curAutoGain_[2] = { 1.0, 1.0 };
};

} // namespace dq95

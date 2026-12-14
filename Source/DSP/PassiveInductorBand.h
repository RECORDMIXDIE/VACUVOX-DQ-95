#pragma once

#include "DQ95Constants.h"
#include <cmath>

namespace dq95
{

// ============================================================================
// EMI TG12412-Inspired Passive Inductor-Capacitor (RLC) Mastering EQ Band
//
// NO generic RBJ cookbook biquads!
// Implemented as an oversampled Zero-Delay Feedback (ZDF) Trapezoidal-Integrated
// State-Variable Passive Tank Network featuring:
//   1) Authentic proportional-Q passive bridged-T curvature (wider & silkier at
//      subtle +/-0.5..2 dB mastering moves; organically tighter at deeper boosts/cuts;
//      cuts slightly narrower than boosts just like passive shunt-RLC networks)
//   2) Nonlinear toroidal/pot-core inductor permeability modulation inside the
//      ZDF integrator state (flux B ~ integral(v_L dt) scales inversely with
//      frequency -> rich, chewy 3D bass/low-mid weight with silky highs)
//   3) Smooth per-sample coefficient interpolation for zipper-free stepped clicks
//   4) All 5 TG12412 shapes: H.SH, SH, MED, BL, L.SH
// ============================================================================

class PassiveInductorBand
{
public:
    PassiveInductorBand() noexcept = default;

    void prepare (double oversampledRate, int bandIdx, double toleranceOffset = 0.0) noexcept
    {
        fs_ = oversampledRate;
        bandIdx_ = bandIdx;
        // Subtle hand-matched mastering component tolerance (~+/-0.35% freq, +/-0.5% Q)
        freqTolerance_ = 1.0 + 0.0035 * toleranceOffset;
        qTolerance_    = 1.0 + 0.0050 * toleranceOffset;
        // Smooth parameter transitions (~8 ms mechanical switch + capacitor settle)
        smoothAlpha_ = 1.0 - std::exp (-1.0 / (0.008 * fs_));
        reset();
    }

    void reset() noexcept
    {
        ic1_ = 0.0;
        ic2_ = 0.0;
        fluxMemory_ = 0.0;
        initialized_ = false;
    }

    void setParameters (double freqHz, double gainDb, FilterFunction shape, bool bypassed, double ironDrive) noexcept
    {
        targetBypassed_ = bypassed;
        targetShape_ = shape;
        ironDrive_ = ironDrive;

        const double clampedFreq = std::min (freqHz * freqTolerance_, fs_ * 0.44);
        const double effectiveGainDb = bypassed ? 0.0 : gainDb;
        const double A = std::pow (10.0, effectiveGainDb / 40.0); // sqrt(linear gain)

        // Compute target ZDF passive network coefficients
        double g = std::tan (kPi * clampedFreq / fs_);
        double k = 1.0;
        double m0 = 1.0, m1 = 0.0, m2 = 0.0;

        switch (shape)
        {
            case FilterFunction::BluntBell:
            case FilterFunction::MedBell:
            case FilterFunction::SharpBell:
            {
                double baseQ = kQMedium;
                if (shape == FilterFunction::BluntBell) baseQ = kQBlunt;
                else if (shape == FilterFunction::SharpBell) baseQ = kQSharp;

                // Passive bridged-T proportional-Q law:
                // Broad & luscious at gentle mastering moves; tighter at deeper boost/cut;
                // cuts ~10% narrower than boosts (authentic passive shunt-LCR asymmetry).
                const double absDb = std::abs (effectiveGainDb);
                const double propScale = 0.56 + 0.44 * std::sqrt (std::min (absDb, 10.0) / 10.0);
                const double cutAsym = (effectiveGainDb < 0.0) ? 1.10 : 1.0;
                const double effQ = baseQ * propScale * cutAsym * qTolerance_;

                k = 1.0 / (effQ * A);
                m0 = 1.0;
                m1 = k * (A * A - 1.0);
                m2 = 0.0;
                break;
            }

            case FilterFunction::LowShelf:
            {
                // Passive 2nd-order damped RL/RC low shelf (ZDF form)
                g = std::tan (kPi * clampedFreq / fs_) / std::sqrt (A);
                k = 1.0 / (kShelfQ * qTolerance_);
                m0 = 1.0;
                m1 = k * (A - 1.0);
                m2 = A * A - 1.0;
                break;
            }

            case FilterFunction::HighShelf:
            {
                // Passive 2nd-order damped RL/RC high shelf (ZDF form)
                g = std::tan (kPi * clampedFreq / fs_) * std::sqrt (A);
                k = 1.0 / (kShelfQ * qTolerance_);
                m0 = A * A;
                m1 = k * (1.0 - A) * A;
                m2 = 1.0 - A * A;
                break;
            }
        }

        // Frequency-dependent inductor core flux weight:
        // Larger pot-core / toroidal inductors in Bass & Low-Mid bands carry much higher
        // magnetic flux density B ~ 1/f than small air/ferrite coils in Treble.
        const double lfWeight = std::clamp (std::sqrt (220.0 / std::max (clampedFreq, 20.0)), 0.18, 2.4);
        const double boostExcitation = 0.12 + 0.88 * (std::abs (effectiveGainDb) / 10.0);
        targetInductorSat_ = 0.032 * lfWeight * boostExcitation * ironDrive_;

        targetG_ = g;
        targetK_ = k;
        targetM0_ = m0;
        targetM1_ = m1;
        targetM2_ = m2;

        if (! initialized_)
        {
            curG_ = targetG_;
            curK_ = targetK_;
            curM0_ = targetM0_;
            curM1_ = targetM1_;
            curM2_ = targetM2_;
            curInductorSat_ = targetInductorSat_;
            initialized_ = true;
        }
    }

    inline double processSample (double v0) noexcept
    {
        // Smooth coefficient transitions
        curG_  += smoothAlpha_ * (targetG_  - curG_);
        curK_  += smoothAlpha_ * (targetK_  - curK_);
        curM0_ += smoothAlpha_ * (targetM0_ - curM0_);
        curM1_ += smoothAlpha_ * (targetM1_ - curM1_);
        curM2_ += smoothAlpha_ * (targetM2_ - curM2_);
        curInductorSat_ += smoothAlpha_ * (targetInductorSat_ - curInductorSat_);

        // Solve Zero-Delay Feedback (ZDF) passive RLC tank
        const double a1 = 1.0 / (1.0 + curG_ * (curG_ + curK_));
        const double a2 = curG_ * a1;
        const double a3 = curG_ * a2;

        const double v3 = v0 - ic2_;
        const double v1 = a1 * ic1_ + a2 * v3; // Bandpass / inductor current branch
        const double v2 = ic2_ + a2 * ic1_ + a3 * v3; // Lowpass / capacitor voltage branch

        // Nonlinear magnetic core permeability saturation on the inductor state (ic1)
        // Smooth odd-dominant + subtle even flux nonlinearity inside the tank:
        double nextIc1 = 2.0 * v1 - ic1_;
        if (curInductorSat_ > 1.0e-5)
        {
            const double flux = nextIc1 * curInductorSat_;
            // Soft core permeability droop: B(H) = H / sqrt(1 + H^2) with tiny even remanence
            const double satScale = 1.0 / std::sqrt (1.0 + flux * flux);
            const double coreHarmonic = 0.014 * curInductorSat_ * (nextIc1 * nextIc1);
            nextIc1 = nextIc1 * (0.85 + 0.15 * satScale) + coreHarmonic * (1.0 / (1.0 + std::abs (nextIc1)));
        }

        ic1_ = flushDenormal (nextIc1);
        ic2_ = flushDenormal (2.0 * v2 - ic2_);

        const double out = curM0_ * v0 + curM1_ * v1 + curM2_ * v2;
        return flushDenormal (out);
    }

    // Returns instantaneous bandpass tank energy for subtle cross-band passive loading
    inline double getTankCurrent() const noexcept { return ic1_; }

private:
    double fs_ = 192000.0;
    int bandIdx_ = 0;
    double freqTolerance_ = 1.0;
    double qTolerance_ = 1.0;
    double smoothAlpha_ = 0.001;
    double ironDrive_ = 1.0;

    bool targetBypassed_ = false;
    FilterFunction targetShape_ = FilterFunction::MedBell;
    bool initialized_ = false;

    double targetG_ = 0.1, curG_ = 0.1;
    double targetK_ = 1.0, curK_ = 1.0;
    double targetM0_ = 1.0, curM0_ = 1.0;
    double targetM1_ = 0.0, curM1_ = 0.0;
    double targetM2_ = 0.0, curM2_ = 0.0;
    double targetInductorSat_ = 0.0, curInductorSat_ = 0.0;

    double ic1_ = 0.0;
    double ic2_ = 0.0;
    double fluxMemory_ = 0.0;
};

} // namespace dq95

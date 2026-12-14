#pragma once

#include "DQ95Constants.h"
#include <cmath>

namespace dq95
{

// ============================================================================
// Siemens Klangfilm Tube Make-Up Amplifier Model
//
// Models the two-stage vacuum tube mastering make-up amplifier inspired by
// classic Siemens Klangfilm studio/cinema designs (RZ062 / KLV heritage):
//   Stage 1: EF804S Low-Noise Pentode Voltage Gain Stage
//     - Asymmetric plate-current transfer curve (Koren-inspired) producing
//       lush, euphonic 2nd-order even harmonic bloom
//     - Dynamic cathode-bias network (Rk || Ck, tau ~ 18 ms) that subtly
//       shifts operating point with program dynamics for 3D micro-breathing
//     - Miller capacitance high-frequency slew softening
//     - First-order ADAA waveshaping for zero digital aliasing
//   Stage 2: ECC81 / E80CC Triode Driver with Local Cathode Feedback
//     - Unbypassed cathode resistor local feedback (classic Klangfilm linearity)
//     - Soft-knee headroom with rich 2nd + 3rd harmonic glue
//     - Modulated by shared-rail SiFe choke-filtered B+ supply sag
// ============================================================================

class KlangfilmTubeStage
{
public:
    KlangfilmTubeStage() noexcept = default;

    void prepare (double oversampledRate, double toleranceOffset = 0.0) noexcept
    {
        fs_ = oversampledRate;

        // Cathode bypass capacitor time constant (~18 ms for EF804S)
        cathodeAlpha_ = std::exp (-1.0 / (0.018 * fs_));

        // Interstage coupling capacitor DC blocker (~3.8 Hz)
        couplingAlpha_ = std::exp (-kTwoPi * 3.8 / fs_);

        // Miller capacitance ultrasonic smoothing (~58 kHz nominal, subtly shifts with drive)
        const double millerHz = std::min (58000.0 * (1.0 + 0.02 * toleranceOffset), fs_ * 0.44);
        millerAlpha_ = std::exp (-kTwoPi * millerHz / fs_);

        // Matched NOS tube pair micro-tolerance (+/-0.8% bias/transconductance)
        tubeAsymScale_ = 1.0 + 0.008 * toleranceOffset;

        reset();
    }

    void reset() noexcept
    {
        cathodeBias_ = 0.0;
        couplingX1_ = 0.0;
        couplingY1_ = 0.0;
        millerState_ = 0.0;
        s1PrevX_ = 0.0;
        s1PrevF1_ = 0.0;
        s2PrevX_ = 0.0;
        s2PrevF1_ = 0.0;
        currentDraw_ = 0.0;
    }

    // Process one oversampled sample through EF804S -> Coupling Cap -> ECC81 driver.
    // bPlusScale is supplied by the shared choke-filtered B+ PSU (nominal ~1.0, sags slightly under load).
    inline double processSample (double in, double driveAmount, double bPlusScale) noexcept
    {
        // Recover the 12 dB passive EQ insertion loss into the tube grid
        const double gridDrive = (0.18 + 0.38 * driveAmount);
        const double vGrid = in * gridDrive;

        // --------------------------------------------------------------------
        // Stage 1: EF804S Pentode Voltage Amplifier
        // --------------------------------------------------------------------
        // Dynamic cathode bias shift (Rk || Ck) tracks positive grid current envelope
        const double gridRect = std::max (vGrid, 0.0);
        cathodeBias_ = flushDenormal (cathodeAlpha_ * cathodeBias_ + (1.0 - cathodeAlpha_) * gridRect);

        // Operating point shifts slightly negative with cathode voltage rise -> lush 2nd harmonic
        const double asym = (0.145 * tubeAsymScale_) + 0.08 * cathodeBias_;
        const double u1 = (vGrid - 0.12 * cathodeBias_) / std::max (bPlusScale, 0.75);

        // First-order ADAA on asymmetric pentode curve:
        // f(u) = tanh(u + a) - tanh(a) + 0.075 * (1 - sech^2(u)) * u  (smooth screen-grid bloom)
        // Here we use exact analytical antiderivative of f1(u) = tanh(u + a) - tanh(a)
        const double f1_1 = pentodeF1 (u1, asym);
        double p1;
        const double du1 = u1 - s1PrevX_;
        if (std::abs (du1) > 1.0e-6)
            p1 = (f1_1 - s1PrevF1_) / du1;
        else
            p1 = pentodeDirect (0.5 * (u1 + s1PrevX_), asym);

        s1PrevX_ = u1;
        s1PrevF1_ = f1_1;

        // Normalize small-signal slope back to unity before coupling cap
        const double sech2a = 1.0 - std::tanh (asym) * std::tanh (asym);
        double stage1Out = (p1 / std::max (sech2a, 0.5)) * bPlusScale;

        // Miller capacitance high-frequency slew softening
        millerState_ = flushDenormal (millerAlpha_ * millerState_ + (1.0 - millerAlpha_) * stage1Out);
        stage1Out = 0.86 * stage1Out + 0.14 * millerState_;

        // Interstage polypropylene coupling capacitor (removes tube DC bias shift)
        const double coupled = stage1Out - couplingX1_ + couplingAlpha_ * couplingY1_;
        couplingX1_ = stage1Out;
        couplingY1_ = flushDenormal (coupled);

        // --------------------------------------------------------------------
        // Stage 2: ECC81 / E80CC Triode Driver with Local Cathode Feedback
        // --------------------------------------------------------------------
        // Local negative feedback linearizes the triode for mastering clarity while
        // keeping warm 2nd/3rd harmonic richness at higher drive levels.
        const double fbRatio = 0.28; // Unbypassed cathode resistor feedback
        const double u2 = (coupled * (0.62 * (1.0 - fbRatio))) / std::max (bPlusScale, 0.75);
        const double asym2 = -0.065 * tubeAsymScale_; // Opposite polarity balances even-order phase!

        const double f1_2 = pentodeF1 (u2, asym2);
        double p2;
        const double du2 = u2 - s2PrevX_;
        if (std::abs (du2) > 1.0e-6)
            p2 = (f1_2 - s2PrevF1_) / du2;
        else
            p2 = pentodeDirect (0.5 * (u2 + s2PrevX_), asym2);

        s2PrevX_ = u2;
        s2PrevF1_ = f1_2;

        const double sech2a2 = 1.0 - std::tanh (asym2) * std::tanh (asym2);
        const double openLoop2 = (p2 / std::max (sech2a2, 0.5)) * bPlusScale;

        // Combine open-loop triode + local cathode feedback linear path
        const double normStage2 = (openLoop2 / (0.62 * (1.0 - fbRatio))) * (1.0 - fbRatio) + coupled * fbRatio;

        // Undo gridDrive so stage maintains calibrated unity gain (0 dB reference)
        const double out = normStage2 / std::max (gridDrive, 1.0e-5);

        // Track instantaneous plate current draw for shared B+ choke PSU sag
        currentDraw_ = out * out;

        return flushDenormal (out);
    }

    inline double getCurrentDraw() const noexcept { return currentDraw_; }

private:
    static inline double logCoshStable (double z) noexcept
    {
        const double az = std::abs (z);
        return az + std::log1p (std::exp (-2.0 * az)) - 0.6931471805599453;
    }

    static inline double pentodeF1 (double u, double bias) noexcept
    {
        return logCoshStable (u + bias) - u * std::tanh (bias);
    }

    static inline double pentodeDirect (double u, double bias) noexcept
    {
        return std::tanh (u + bias) - std::tanh (bias);
    }

    double fs_ = 192000.0;
    double cathodeAlpha_ = 0.999;
    double couplingAlpha_ = 0.9998;
    double millerAlpha_ = 0.5;
    double tubeAsymScale_ = 1.0;

    double cathodeBias_ = 0.0;
    double couplingX1_ = 0.0;
    double couplingY1_ = 0.0;
    double millerState_ = 0.0;

    double s1PrevX_ = 0.0;
    double s1PrevF1_ = 0.0;
    double s2PrevX_ = 0.0;
    double s2PrevF1_ = 0.0;
    double currentDraw_ = 0.0;
};

} // namespace dq95

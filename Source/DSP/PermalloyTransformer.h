#pragma once

#include "DQ95Constants.h"
#include <cmath>

namespace dq95
{

// ============================================================================
// Vacuvox Custom 80% Nickel / 20% Iron Permalloy Audio Transformer Model
//
// Models the physical magnetics of wideband permalloy input & output iron:
//   1) Frequency-dependent magnetic flux density B(t) via leaky flux integration
//      (low frequencies accumulate higher flux -> warm, weighty bass bloom)
//   2) Smooth B-H saturation curve with First-Order ADAA (Anti-Derivative
//      Antialiasing) using F1(x) = ln(cosh(x)) for zero aliasing
//   3) Subtle hysteresis remanence (memory state) adding 3D micro-depth and
//      velvety odd + subtle even harmonic sheen
//   4) Ultrasonic inter-winding capacitance resonance ("permalloy silk halo"
//      around ~38 kHz) + leakage inductance smooth roll-off
// ============================================================================

class PermalloyTransformer
{
public:
    enum class Role
    {
        InputIron,
        OutputIron
    };

    PermalloyTransformer() noexcept = default;

    void prepare (double oversampledRate, Role role, double toleranceOffset = 0.0) noexcept
    {
        fs_ = oversampledRate;
        role_ = role;

        // Core corner frequency where magnetic flux peaks (lower for larger output iron)
        const double baseFluxCorner = (role == Role::InputIron) ? 95.0 : 125.0;
        const double fluxCornerHz = baseFluxCorner * (1.0 + 0.015 * toleranceOffset);
        fluxAlpha_ = std::exp (-kTwoPi * fluxCornerHz / fs_);

        // Subtle sub-sonic DC blocking (transformer primary/secondary cannot pass DC)
        const double dcCornerHz = (role == Role::InputIron) ? 4.2 : 5.5;
        dcAlpha_ = std::exp (-kTwoPi * dcCornerHz / fs_);

        // Ultrasonic inter-winding resonance (ZDF 2nd-order SVF for permalloy halo)
        const double baseHaloHz = (role == Role::InputIron) ? 42000.0 : 36000.0;
        const double haloHz = std::min (baseHaloHz * (1.0 + 0.02 * toleranceOffset), fs_ * 0.42);
        haloG_ = std::tan (kPi * haloHz / fs_);
        haloK_ = (role == Role::InputIron) ? 1.18 : 1.05; // Gentle damped resonance (~+0.25 dB halo)
        haloA1_ = 1.0 / (1.0 + haloG_ * (haloG_ + haloK_));
        haloA2_ = haloG_ * haloA1_;
        haloA3_ = haloG_ * haloA2_;

        // Hysteresis memory decay (~1.8 kHz eddy-current relaxation)
        hystAlpha_ = std::exp (-kTwoPi * 1800.0 / fs_);

        // Drive & asymmetry scaling (80/20 permalloy is cleaner & silkier than steel)
        baseDrive_ = (role == Role::InputIron) ? 0.32 : 0.48;
        asymBias_  = (role == Role::InputIron) ? 0.022 : 0.036;

        reset();
    }

    void reset() noexcept
    {
        fluxState_ = 0.0;
        hystState_ = 0.0;
        dcX1_ = 0.0;
        dcY1_ = 0.0;
        secDcX1_ = 0.0;
        secDcY1_ = 0.0;
        prevAdaaX_ = 0.0;
        prevAdaaF1_ = 0.0;
        haloIc1_ = 0.0;
        haloIc2_ = 0.0;
    }

    inline double processSample (double x, double driveScale) noexcept
    {
        // 1. Primary DC rejection (transformers are purely AC-coupled)
        const double ac = x - dcX1_ + dcAlpha_ * dcY1_;
        dcX1_ = x;
        dcY1_ = flushDenormal (ac);

        // 2. Frequency-dependent magnetic flux integration (B ~ integral of V dt)
        fluxState_ = flushDenormal (fluxAlpha_ * fluxState_ + (1.0 - fluxAlpha_) * ac);

        // 3. Coupled magnetic drive: instantaneous signal + LF flux buildup + hysteresis memory
        const double effDrive = baseDrive_ * driveScale;
        const double fluxContribution = (role_ == Role::OutputIron) ? 0.72 : 0.55;
        const double magField = (ac + fluxContribution * fluxState_ + 0.09 * hystState_) * effDrive;

        // 4. First-Order ADAA on smooth asymmetric permalloy B-H curve
        //    f(u) = tanh(u + b) - tanh(b),  F1(u) = ln(cosh(u + b)) - u * tanh(b)
        const double u = magField;
        const double f1 = adaaAntiderivative (u, asymBias_);
        double sat;
        const double du = u - prevAdaaX_;
        if (std::abs (du) > 1.0e-6)
            sat = (f1 - prevAdaaF1_) / du;
        else
            sat = adaaDirect (0.5 * (u + prevAdaaX_), asymBias_);

        prevAdaaX_ = u;
        prevAdaaF1_ = f1;

        // Normalize back to unity small-signal gain while preserving LF iron saturation
        const double normGain = 1.0 / (std::max (effDrive, 1.0e-5) * (1.0 - asymBias_ * asymBias_));
        const double coreOut = ac + 0.82 * ((sat * normGain) - (ac + fluxContribution * fluxState_ + 0.09 * hystState_));

        // Update magnetic hysteresis memory state
        hystState_ = flushDenormal (hystAlpha_ * hystState_ + (1.0 - hystAlpha_) * (sat - u * 0.85));

        // 5. Ultrasonic inter-winding capacitance halo + leakage inductance roll-off (ZDF SVF)
        const double v3 = coreOut - haloIc2_;
        const double v1 = haloA1_ * haloIc1_ + haloA2_ * v3;
        const double v2 = haloIc2_ + haloA2_ * haloIc1_ + haloA3_ * v3;
        haloIc1_ = flushDenormal (2.0 * v1 - haloIc1_);
        haloIc2_ = flushDenormal (2.0 * v2 - haloIc2_);

        // Subtle blend of low-pass + tiny resonant sheen (permalloy silky top end)
        const double rawOut = v2 + 0.045 * haloK_ * v1;
        // Secondary winding AC coupling (physical transformer secondary blocks any asymmetric DC shift)
        const double secOut = rawOut - secDcX1_ + dcAlpha_ * secDcY1_;
        secDcX1_ = rawOut;
        secDcY1_ = flushDenormal (secOut);
        return flushDenormal (secOut);
    }

private:
    static inline double logCoshStable (double z) noexcept
    {
        const double az = std::abs (z);
        // Numerically exact ln(cosh(z)) = |z| + ln(1 + exp(-2|z|)) - ln(2)
        return az + std::log1p (std::exp (-2.0 * az)) - 0.6931471805599453;
    }

    static inline double adaaAntiderivative (double u, double bias) noexcept
    {
        return logCoshStable (u + bias) - u * std::tanh (bias);
    }

    static inline double adaaDirect (double u, double bias) noexcept
    {
        return std::tanh (u + bias) - std::tanh (bias);
    }

    double fs_ = 192000.0;
    Role role_ = Role::InputIron;

    double fluxAlpha_ = 0.999;
    double dcAlpha_ = 0.9998;
    double hystAlpha_ = 0.94;
    double baseDrive_ = 0.35;
    double asymBias_ = 0.025;

    // ZDF ultrasonic halo filter coefficients
    double haloG_ = 0.5;
    double haloK_ = 1.1;
    double haloA1_ = 0.5;
    double haloA2_ = 0.25;
    double haloA3_ = 0.125;

    // States
    double fluxState_ = 0.0;
    double hystState_ = 0.0;
    double dcX1_ = 0.0;
    double dcY1_ = 0.0;
    double secDcX1_ = 0.0;
    double secDcY1_ = 0.0;
    double prevAdaaX_ = 0.0;
    double prevAdaaF1_ = 0.0;
    double haloIc1_ = 0.0;
    double haloIc2_ = 0.0;
};

} // namespace dq95

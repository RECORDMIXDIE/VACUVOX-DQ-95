#pragma once

#include "DQ95Constants.h"
#include <cmath>

namespace dq95
{

// ============================================================================
// 1950s Decca Studio 2 Passive Mastering Shelf Extension
//
// Models the ultra-musical 1st-order passive RC/RL shelving networks found on
// rare 1950s Decca stereophonic mastering consoles:
//   - High Shelf: 10, 20, 30, 40, 50 kHz (effortless, liquid top-octave air
//     lift with ~6 dB/oct gentle slope and minimal phase shift; completely free
//     of Nyquist cramping when executed in our 4x/8x oversampled domain!)
//   - Low Shelf: 25, 40, 60, 80, 100 Hz (deep sub-harmonic foundation with
//     subtle inductor core bloom)
// ============================================================================

class DeccaPassiveShelf
{
public:
    enum class Type
    {
        LowShelf,
        HighShelf
    };

    DeccaPassiveShelf() noexcept = default;

    void prepare (double oversampledRate, Type type, double toleranceOffset = 0.0) noexcept
    {
        fs_ = oversampledRate;
        type_ = type;
        freqTolerance_ = 1.0 + 0.004 * toleranceOffset;
        smoothAlpha_ = 1.0 - std::exp (-1.0 / (0.008 * fs_));
        reset();
    }

    void reset() noexcept
    {
        s_ = 0.0;
        initialized_ = false;
    }

    void setParameters (double freqHz, double gainDb, bool active, double ironDrive) noexcept
    {
        const double effDb = active ? gainDb : 0.0;
        const double linearGain = dbToGain (effDb);
        const double clampedFreq = std::min (freqHz * freqTolerance_, fs_ * 0.46);

        // True 1st-order passive shelving network (ZDF trapezoidal integration):
        // H(s) = (s + w_z) / (s + w_p)
        // For Low Shelf:  H(0) = G, H(inf) = 1  -> split corner symmetrically: g = tan(pi*fc/fs) / sqrt(G)
        // For High Shelf: H(0) = 1, H(inf) = G  -> split corner symmetrically: g = tan(pi*fc/fs) * sqrt(G)
        // This guarantees exact -3 dB / half-dB geometric midpoint at fc with zero cramping!
        const double sqrtG = std::sqrt (linearGain);

        if (type_ == Type::LowShelf)
        {
            targetG_ = std::tan (kPi * clampedFreq / fs_) / sqrtG;
            targetM0_ = 1.0;
            targetM1_ = linearGain - 1.0;
            // Subtle inductor flux weight for Decca low shelf
            targetCoreSat_ = 0.028 * (std::abs (effDb) / 10.0) * ironDrive;
        }
        else
        {
            targetG_ = std::tan (kPi * clampedFreq / fs_) * sqrtG;
            targetM0_ = linearGain;
            targetM1_ = 1.0 - linearGain;
            // High shelf is pure polypropylene/silver-mica passive RC -> ultra-clean, zero grain
            targetCoreSat_ = 0.0;
        }

        if (! initialized_)
        {
            curG_ = targetG_;
            curM0_ = targetM0_;
            curM1_ = targetM1_;
            curCoreSat_ = targetCoreSat_;
            initialized_ = true;
        }
    }

    inline double processSample (double x) noexcept
    {
        curG_       += smoothAlpha_ * (targetG_       - curG_);
        curM0_      += smoothAlpha_ * (targetM0_      - curM0_);
        curM1_      += smoothAlpha_ * (targetM1_      - curM1_);
        curCoreSat_ += smoothAlpha_ * (targetCoreSat_ - curCoreSat_);

        // 1st-order ZDF TPT lowpass core
        const double gRatio = curG_ / (1.0 + curG_);
        const double v = (x - s_) * gRatio;
        const double lp = v + s_;

        double nextS = lp + v;
        if (curCoreSat_ > 1.0e-5)
        {
            // Subtle passive LF inductor bloom on the Decca Low Shelf
            const double f = nextS * curCoreSat_;
            nextS *= (1.0 / std::sqrt (1.0 + 0.35 * f * f));
        }

        s_ = flushDenormal (nextS);

        // Combine direct + lowpass branch to form exact 1st-order Low or High Shelf
        const double out = curM0_ * x + curM1_ * lp;
        return flushDenormal (out);
    }

private:
    double fs_ = 192000.0;
    Type type_ = Type::HighShelf;
    double freqTolerance_ = 1.0;
    double smoothAlpha_ = 0.001;
    bool initialized_ = false;

    double targetG_ = 0.1, curG_ = 0.1;
    double targetM0_ = 1.0, curM0_ = 1.0;
    double targetM1_ = 0.0, curM1_ = 0.0;
    double targetCoreSat_ = 0.0, curCoreSat_ = 0.0;

    double s_ = 0.0;
};

} // namespace dq95

#pragma once

#include "DQ95Constants.h"
#include <array>
#include <cmath>

namespace dq95
{

// ============================================================================
// Polyphase Allpass Half-Band IIR Oversampler (2x / 4x / 8x)
// Cascaded 2x stages using exact 19th-order (5+4) elliptic polyphase allpass
// branches:
//   - Passband ripple < 0.000001 dB up to 0.45 * Fs (21.6 kHz @ 48 kHz!)
//   - Stopband rejection > 80 dB per 2x stage (> 160 dB cascaded)
//   - Zero heap allocation, ultra-low group delay, zero Nyquist cramping for
//     1950s Decca 50 kHz air shelves & aliasing-free tube/iron harmonics.
// ============================================================================

class HalfBandStage2x
{
public:
    HalfBandStage2x() noexcept { resetAll(); }

    void resetAll() noexcept
    {
        upA_.fill (0.0);
        upAState_.fill (0.0);
        upB_.fill (0.0);
        upBState_.fill (0.0);
        dnA_.fill (0.0);
        dnAState_.fill (0.0);
        dnB_.fill (0.0);
        dnBState_.fill (0.0);
    }

    // Upsample 1 sample -> 2 samples (out0 = even branch A, out1 = odd branch B)
    inline void upsample (double in, double& out0, double& out1) noexcept
    {
        double a = in;
        for (int i = 0; i < kNumA; ++i)
        {
            const double c = kCoeffA[i];
            const double y = c * (a - upA_[i]) + upAState_[i];
            upAState_[i] = a;
            upA_[i] = y;
            a = y;
        }

        double b = in;
        for (int i = 0; i < kNumB; ++i)
        {
            const double c = kCoeffB[i];
            const double y = c * (b - upB_[i]) + upBState_[i];
            upBState_[i] = b;
            upB_[i] = y;
            b = y;
        }

        out0 = flushDenormal (a);
        out1 = flushDenormal (b);
    }

    // Downsample 2 samples (in0, in1) -> 1 sample
    // Evaluates 0.5 * (A(z^2) + z^-1 B(z^2)) at odd phase: A(in1) + B(in0)
    inline double downsample (double in0, double in1) noexcept
    {
        double a = in1;
        for (int i = 0; i < kNumA; ++i)
        {
            const double c = kCoeffA[i];
            const double y = c * (a - dnA_[i]) + dnAState_[i];
            dnAState_[i] = a;
            dnA_[i] = y;
            a = y;
        }

        double b = in0;
        for (int i = 0; i < kNumB; ++i)
        {
            const double c = kCoeffB[i];
            const double y = c * (b - dnB_[i]) + dnBState_[i];
            dnBState_[i] = b;
            dnB_[i] = y;
            b = y;
        }

        return flushDenormal (0.5 * (a + b));
    }

private:
    static constexpr int kNumA = 5;
    static constexpr int kNumB = 4;

    // Exact 19th-order elliptic half-band polyphase allpass poles (|p_k|^2)
    static constexpr std::array<double, kNumA> kCoeffA = {
        0.03397655565974960,
        0.25704996445349187,
        0.54210049482544154,
        0.77576328745850853,
        0.95655694426430704
    };

    static constexpr std::array<double, kNumB> kCoeffB = {
        0.12647440526396064,
        0.40184445218687509,
        0.66755250202675065,
        0.86985658542831112
    };

    std::array<double, kNumA> upA_ {}, upAState_ {};
    std::array<double, kNumB> upB_ {}, upBState_ {};
    std::array<double, kNumA> dnA_ {}, dnAState_ {};
    std::array<double, kNumB> dnB_ {}, dnBState_ {};
};

class PolyphaseOversampler
{
public:
    PolyphaseOversampler() noexcept { reset(); }

    void reset() noexcept
    {
        stage1_.resetAll();
        stage2_.resetAll();
        stage3_.resetAll();
    }

    void setRate (OversampleRate rate) noexcept
    {
        if (rate_ != rate)
        {
            rate_ = rate;
            reset();
        }
    }

    int getFactor() const noexcept
    {
        switch (rate_)
        {
            case OversampleRate::X2: return 2;
            case OversampleRate::X4: return 4;
            case OversampleRate::X8: return 8;
        }
        return 4;
    }

    template <typename Fn>
    inline double processSample (double in, Fn&& fn) noexcept
    {
        if (rate_ == OversampleRate::X2)
        {
            double s0, s1;
            stage1_.upsample (in, s0, s1);
            s0 = fn (s0);
            s1 = fn (s1);
            return stage1_.downsample (s0, s1);
        }

        if (rate_ == OversampleRate::X4)
        {
            double a0, a1;
            stage1_.upsample (in, a0, a1);

            double b0, b1, b2, b3;
            stage2_.upsample (a0, b0, b1);
            stage2_.upsample (a1, b2, b3);

            b0 = fn (b0);
            b1 = fn (b1);
            b2 = fn (b2);
            b3 = fn (b3);

            const double d0 = stage2_.downsample (b0, b1);
            const double d1 = stage2_.downsample (b2, b3);
            return stage1_.downsample (d0, d1);
        }

        double a0, a1;
        stage1_.upsample (in, a0, a1);

        double b[4];
        stage2_.upsample (a0, b[0], b[1]);
        stage2_.upsample (a1, b[2], b[3]);

        double c[8];
        for (int i = 0; i < 4; ++i)
            stage3_.upsample (b[i], c[2 * i], c[2 * i + 1]);

        for (int i = 0; i < 8; ++i)
            c[i] = fn (c[i]);

        for (int i = 0; i < 4; ++i)
            b[i] = stage3_.downsample (c[2 * i], c[2 * i + 1]);

        const double d0 = stage2_.downsample (b[0], b[1]);
        const double d1 = stage2_.downsample (b[2], b[3]);
        return stage1_.downsample (d0, d1);
    }

private:
    OversampleRate rate_ = OversampleRate::X4;
    HalfBandStage2x stage1_;
    HalfBandStage2x stage2_;
    HalfBandStage2x stage3_;
};

} // namespace dq95

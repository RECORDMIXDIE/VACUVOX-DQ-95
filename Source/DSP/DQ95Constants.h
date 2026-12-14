#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace dq95
{
constexpr double kPi = 3.14159265358979323846264338327950288;
constexpr double kTwoPi = 2.0 * kPi;

// ============================================================================
// Vacuvox DQ-95 Exact Hardware Calibration Tables
// Rooted in:
//   1) EMI TG12412 Passive Mastering EQ (20 frequencies rooted in Middle C = 256 Hz)
//   2) 1950s Decca Studio 2 Passive Mastering Shelf Extensions
//   3) Siemens Klangfilm EF804S / ECC81 Tube Make-Up Amplifier + 80/20 Permalloy Iron
// ============================================================================

enum class BandIndex : int
{
    Bass = 0,
    LowMid = 1,
    HighMid = 2,
    Treble = 3
};

// Exact order on the Vacuvox DQ-95 Function rotary switch (left to right)
enum class FilterFunction : int
{
    HighShelf = 0, // H.SH
    SharpBell = 1, // SH
    MedBell = 2,   // MED
    BluntBell = 3, // BL
    LowShelf = 4   // L.SH
};

enum class MatrixMode : int
{
    StereoLR = 0,
    Bypass = 1,
    MidSide = 2
};

enum class MonitorChannel : int
{
    Both = 0,
    Ch1Only = 1, // Left or Mid
    Ch2Only = 2  // Right or Side
};

enum class OversampleRate : int
{
    X2 = 0,
    X4 = 1,
    X8 = 2
};

// EMI TG12412 4-band frequency centers (Hz), spaced in half/third octaves around C = 256 Hz
inline constexpr std::array<std::array<double, 5>, 4> kBandFrequenciesHz = {{
    // Band 0: BASS
    { 32.0, 45.0, 64.0, 91.0, 128.0 },
    // Band 1: LOW-MID
    { 181.0, 256.0, 362.0, 512.0, 724.0 },
    // Band 2: HIGH-MID
    { 1024.0, 1450.0, 2050.0, 2600.0, 3250.0 },
    // Band 3: TREBLE
    { 4100.0, 5800.0, 8100.0, 11500.0, 16400.0 }
}};

// 1950s Decca-inspired dedicated shelf extension frequencies (Hz)
inline constexpr std::array<double, 5> kDeccaLowShelfHz  = { 25.0, 40.0, 60.0, 80.0, 100.0 };
inline constexpr std::array<double, 5> kDeccaHighShelfHz = { 10000.0, 20000.0, 30000.0, 40000.0, 50000.0 };

// 23-step mastering Gain rotary switch (fine 0.5 dB steps in the +/-3 dB sweet spot,
// expanding to 1 dB and 2 dB steps at +/-10 dB extremes)
inline constexpr std::array<double, 23> kGainStepsDb = {
    -10.0, -8.0, -6.0, -5.0, -4.0, -3.0, -2.5, -2.0, -1.5, -1.0, -0.5,
      0.0,
     +0.5, +1.0, +1.5, +2.0, +2.5, +3.0, +4.0, +5.0, +6.0, +8.0, +10.0
};

inline constexpr int kGainZeroStepIndex = 11;

// Nominal Q factors for EMI TG12412 passive RLC bell shapes (before proportional-Q bridge scaling)
inline constexpr double kQBlunt  = 0.68;
inline constexpr double kQMedium = 1.48;
inline constexpr double kQSharp  = 3.15;

// Nominal shelf damping (Butterworth-to-Bessel musical damping for passive RL/RC shelves)
inline constexpr double kShelfQ = 0.66;

// Passive network insertion loss (~12 dB) recovered by Klangfilm tube make-up stage
inline constexpr double kPassiveInsertionLossDb = -12.0;
inline constexpr double kPassiveInsertionGainLin = 0.251188643150958;  // 10^(-12/20)
inline constexpr double kTubeMakeupGainLin       = 3.9810717055349722; // 10^(+12/20)

// Utility helpers
inline double dbToGain (double db) noexcept
{
    return std::pow (10.0, db * 0.05);
}

inline double gainToDb (double gain) noexcept
{
    return 20.0 * std::log10 (std::max (gain, 1.0e-12));
}

inline double flushDenormal (double x) noexcept
{
    return (std::abs (x) < 1.0e-24) ? 0.0 : x;
}

} // namespace dq95

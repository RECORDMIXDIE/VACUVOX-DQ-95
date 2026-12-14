# Vacuvox DQ-95 — Circuit-Modeled Stereo Passive Tube Mastering Equalizer (VST3 / AU)

A C++20 / JUCE 8 emulation of the **Vacuvox DQ-95** stereo passive tube mastering equalizer, uniting the three vintage European circuits behind the hardware:

1. **EMI TG12412 Passive Mastering Equalizer (1972)** — 4 passive inductor-capacitor (RLC) bands per channel across 20 frequencies rooted in Middle C (256 Hz), each with 5 selectable shapes (`H.SH`, `SH`, `MED`, `BL`, `L.SH`), 23 mastering gain detents (`±10 dB` with `0.5 dB` resolution in the `±3 dB` sweet spot), and per-band bypass.
2. **1950s Decca Studio 2 Passive Shelf Extensions** — Dedicated ultra-broad 1st-order passive **High Shelf** (`10, 20, 30, 40, 50 kHz`) and **Low Shelf** (`25, 40, 60, 80, 100 Hz`) networks engaged via `Select Shelf` switches on the Treble and Bass rows.
3. **Siemens Klangfilm Tube Make-Up Amplifier + 80/20 Permalloy Iron** — Two-stage vacuum tube output amplifier (`EF804S` pentode + `ECC81/E80CC` triode with local cathode feedback) powered by a shared SiFe-choke-filtered B+ rail, bookended by custom 80% nickel / 20% iron permalloy input and output transformers.

## Non-Cookbook Physics-Based DSP Architecture

- **Zero RBJ Cookbook Biquads**: Every EQ band is solved as a **Zero-Delay Feedback (ZDF) Trapezoidal-Integrated Passive RLC Tank** inside a **19th-order Elliptic Polyphase Allpass Oversampler** (`2x / 4x / 8x`, `4x` default).
- **Zero Nyquist Cramping**: Even the 50 kHz Decca Air Shelf renders its true analog phase and gentle 6 dB/oct lift cleanly at 44.1 / 48 kHz base sample rates.
- **Proportional-Q Passive Bridged-T Curvature**: Q widens organically for subtle mastering moves (`±0.5–2 dB`) and tightens musically at deeper boosts/cuts, with authentic passive cut-vs-boost asymmetry.
- **Nonlinear Inductor Core Permeability**: Frequency-weighted magnetic flux (`B ~ ∫ v_L dt`) gently saturates the ZDF inductor state on low-end boosts, adding 3D bass/low-mid chestiness without clouding highs.
- **12 dB Passive Insertion Loss + Klangfilm Tube Recovery**: Even at 0 dB EQ, signal passes through the permalloy input iron, passive network impedance, EF804S/ECC81 tube make-up stage (ADAA-antialiased, H2-dominant euphonic bloom), shared B+ choke sag, and permalloy output iron.
- **True M/S Matrix & Channel Monitor**: Hardware-accurate `L/R | Bypass | M/S` and `Ch. 1 | Both | Ch. 2` 3-way switches, plus a discrete bottom mastering utility bar (`LINK`, `ANALOG TOL`, `AUTO GAIN`, `IN TRIM`, `TUBE/IRON DRIVE`, `OVERSAMPLE`, `PRESETS`).

## Building a Ready-to-Install Universal macOS `.pkg` (Apple Silicon + Intel)

### Option A: Browser-Based Cloud Build (GitHub Actions — No Local Terminal Needed)
1. Upload the contents of `VacuvoxDQ95/` to a new GitHub repository.
2. Open the **Actions** tab → select **Build Vacuvox DQ-95 Universal macOS Installer (.pkg)** → click **Run workflow**.
3. Download the **`Vacuvox-DQ95-Universal-macOS-Installer`** artifact and double-click `Vacuvox-DQ95-Universal-macOS.pkg` to install both VST3 and AU into `/Library/Audio/Plug-Ins/`.

### Option B: Local macOS Build
```bash
chmod +x build_macos.sh
./build_macos.sh
```

## Hardware Reference Sources
- Vintage King Audio — Vacuvox DQ-95 Stereo Mastering Equalizer: https://vintageking.com/products/vacuvox-dq95-passive-mastering-equalizer
- Vacuvox Official (Permalloy 80/20 Iron & SiFe Chokes): https://vacuvox.com/vacuvox-u23-tube-compressor-limiter/
- EMI TG12412 Mastering EQ Technical Reference (20 C-rooted frequencies & 5 shapes): https://vintageking.com/products/chandler-mastering-pack-plug-in-native
- Siemens Klangfilm RZ062 / EF804S + ECC81 Documentation: https://www.klangfilm.org/data/documentations/electronics/equalizers/kl-rz062/kl-rz062.pdf

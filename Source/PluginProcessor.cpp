#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
const std::array<const char*, 4> kBandKeys = { "bass", "lowmid", "highmid", "treble" };
const std::array<const char*, 4> kBandNames = { "Bass", "Low-Mid", "High-Mid", "Treble" };

juce::StringArray makeGainStepChoices()
{
    juce::StringArray arr;
    for (double db : dq95::kGainStepsDb)
    {
        if (std::abs (db) < 0.01)
            arr.add ("0 dB");
        else if (std::abs (db - std::round (db)) < 0.01)
            arr.add ((db > 0 ? "+" : "") + juce::String (static_cast<int> (std::round (db))) + " dB");
        else
            arr.add ((db > 0 ? "+" : "") + juce::String (db, 1) + " dB");
    }
    return arr;
}

juce::StringArray makeFreqChoices (int band)
{
    juce::StringArray arr;
    for (double f : dq95::kBandFrequenciesHz[static_cast<size_t> (band)])
    {
        if (f >= 1000.0)
            arr.add (juce::String (f / 1000.0, (std::fmod (f, 100.0) > 1.0 ? 2 : 1)) + " kHz");
        else
            arr.add (juce::String (static_cast<int> (std::round (f))) + " Hz");
    }
    return arr;
}

} // namespace

juce::String VacuvoxDQ95AudioProcessor::bandParamId (int ch, int band, const juce::String& suffix)
{
    return "ch" + juce::String (ch + 1) + "_" + kBandKeys[static_cast<size_t> (band)] + "_" + suffix;
}

juce::String VacuvoxDQ95AudioProcessor::chParamId (int ch, const juce::String& suffix)
{
    return "ch" + juce::String (ch + 1) + "_" + suffix;
}

juce::AudioProcessorValueTreeState::ParameterLayout VacuvoxDQ95AudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    const auto gainChoices = makeGainStepChoices();
    const juce::StringArray shapeChoices { "H.SH", "SH", "MED", "BL", "L.SH" };
    const juce::StringArray deccaLowChoices { "25 Hz", "40 Hz", "60 Hz", "80 Hz", "100 Hz" };
    const juce::StringArray deccaHighChoices { "10 kHz", "20 kHz", "30 kHz", "40 kHz", "50 kHz" };

    for (int ch = 0; ch < 2; ++ch)
    {
        const juce::String chLabel = (ch == 0) ? "Ch1 " : "Ch2 ";

        for (int b = 0; b < 4; ++b)
        {
            const juce::String prefix = chLabel + kBandNames[static_cast<size_t> (b)] + " ";
            params.push_back (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { bandParamId (ch, b, "freq"), 1 },
                prefix + "Frequency",
                makeFreqChoices (b),
                2));

            params.push_back (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { bandParamId (ch, b, "gain"), 1 },
                prefix + "Gain",
                gainChoices,
                dq95::kGainZeroStepIndex));

            // Default shape: LowShelf for Bass, MedBell for LowMid/HighMid, HighShelf for Treble
            const int defaultShape = (b == 0) ? 4 : (b == 3 ? 0 : 2);
            params.push_back (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { bandParamId (ch, b, "func"), 1 },
                prefix + "Function",
                shapeChoices,
                defaultShape));

            params.push_back (std::make_unique<juce::AudioParameterBool> (
                juce::ParameterID { bandParamId (ch, b, "bypass"), 1 },
                prefix + "Bypass",
                false));
        }

        // 1950s Decca Shelf Extensions
        params.push_back (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { chParamId (ch, "low_shelf_freq"), 1 },
            chLabel + "Low Shelf Freq",
            deccaLowChoices,
            1));

        params.push_back (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { chParamId (ch, "low_shelf_sel"), 1 },
            chLabel + "Select Low Shelf",
            false));

        params.push_back (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { chParamId (ch, "high_shelf_freq"), 1 },
            chLabel + "High Shelf Freq",
            deccaHighChoices,
            2)); // 30 kHz default

        params.push_back (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { chParamId (ch, "high_shelf_sel"), 1 },
            chLabel + "Select High Shelf",
            false));

        // Stepped Output Level Attenuator (-12 to +12 dB in 0.5 dB steps)
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { chParamId (ch, "out_level"), 1 },
            chLabel + "Output Level",
            juce::NormalisableRange<float> (-12.0f, 12.0f, 0.5f),
            0.0f));
    }

    // Center Hardware Matrix & Monitor Controls
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "matrix_mode", 1 },
        "Matrix Mode",
        juce::StringArray { "L/R", "Bypass", "M/S" },
        0));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "monitor_ch", 1 },
        "Channel Monitor",
        juce::StringArray { "Both", "Ch. 1", "Ch. 2" },
        0));

    // Discrete Bottom Mastering Utility Bar
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "stereo_link", 1 },
        "Stereo Link",
        true));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "input_trim", 1 },
        "Input Trim",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f),
        0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "tube_drive", 1 },
        "Tube & Iron Drive",
        juce::NormalisableRange<float> (0.0f, 200.0f, 1.0f),
        100.0f));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "oversampling", 1 },
        "Oversampling",
        juce::StringArray { "2x", "4x", "8x" },
        1)); // 4x default

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "analog_tol", 1 },
        "Analog Tolerance",
        true));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "auto_gain", 1 },
        "Auto Gain",
        false));

    return { params.begin(), params.end() };
}

VacuvoxDQ95AudioProcessor::VacuvoxDQ95AudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_ (*this, nullptr, "VACUVOX_DQ95_STATE", createParameterLayout())
{
    // Register parameter listener for Stereo Link mirroring
    for (int ch = 0; ch < 2; ++ch)
    {
        for (int b = 0; b < 4; ++b)
        {
            apvts_.addParameterListener (bandParamId (ch, b, "freq"), this);
            apvts_.addParameterListener (bandParamId (ch, b, "gain"), this);
            apvts_.addParameterListener (bandParamId (ch, b, "func"), this);
            apvts_.addParameterListener (bandParamId (ch, b, "bypass"), this);
        }
        apvts_.addParameterListener (chParamId (ch, "low_shelf_freq"), this);
        apvts_.addParameterListener (chParamId (ch, "low_shelf_sel"), this);
        apvts_.addParameterListener (chParamId (ch, "high_shelf_freq"), this);
        apvts_.addParameterListener (chParamId (ch, "high_shelf_sel"), this);
        apvts_.addParameterListener (chParamId (ch, "out_level"), this);
    }
}

VacuvoxDQ95AudioProcessor::~VacuvoxDQ95AudioProcessor()
{
    for (int ch = 0; ch < 2; ++ch)
    {
        for (int b = 0; b < 4; ++b)
        {
            apvts_.removeParameterListener (bandParamId (ch, b, "freq"), this);
            apvts_.removeParameterListener (bandParamId (ch, b, "gain"), this);
            apvts_.removeParameterListener (bandParamId (ch, b, "func"), this);
            apvts_.removeParameterListener (bandParamId (ch, b, "bypass"), this);
        }
        apvts_.removeParameterListener (chParamId (ch, "low_shelf_freq"), this);
        apvts_.removeParameterListener (chParamId (ch, "low_shelf_sel"), this);
        apvts_.removeParameterListener (chParamId (ch, "high_shelf_freq"), this);
        apvts_.removeParameterListener (chParamId (ch, "high_shelf_sel"), this);
        apvts_.removeParameterListener (chParamId (ch, "out_level"), this);
    }
}

void VacuvoxDQ95AudioProcessor::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (isSyncingLink_.load (std::memory_order_relaxed))
        return;

    const bool linked = apvts_.getRawParameterValue ("stereo_link")->load() > 0.5f;
    const int matrixMode = static_cast<int> (apvts_.getRawParameterValue ("matrix_mode")->load());
    // Auto-unlink mirroring in M/S mode so Mid and Side remain independently sculpted
    if (! linked || matrixMode == static_cast<int> (dq95::MatrixMode::MidSide))
        return;

    juce::String mirrorId;
    if (parameterID.startsWith ("ch1_"))
        mirrorId = "ch2_" + parameterID.substring (4);
    else if (parameterID.startsWith ("ch2_"))
        mirrorId = "ch1_" + parameterID.substring (4);
    else
        return;

    if (auto* target = apvts_.getParameter (mirrorId))
    {
        isSyncingLink_.store (true, std::memory_order_relaxed);
        target->setValueNotifyingHost (target->convertTo0to1 (newValue));
        isSyncingLink_.store (false, std::memory_order_relaxed);
    }
}

void VacuvoxDQ95AudioProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    const auto osIdx = static_cast<dq95::OversampleRate> (
        static_cast<int> (apvts_.getRawParameterValue ("oversampling")->load()));
    engine_.prepare (sampleRate, osIdx);
    syncEngineParameters();
    setLatencySamples (engine_.getLatencySamples());
}

void VacuvoxDQ95AudioProcessor::releaseResources()
{
    engine_.reset();
}

bool VacuvoxDQ95AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    const auto& in  = layouts.getMainInputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono())
           && (in == out);
}

void VacuvoxDQ95AudioProcessor::syncEngineParameters()
{
    std::array<dq95::ChannelParams, 2> ch {};

    for (int c = 0; c < 2; ++c)
    {
        for (int b = 0; b < 4; ++b)
        {
            ch[c].bands[b].freqIndex     = static_cast<int> (apvts_.getRawParameterValue (bandParamId (c, b, "freq"))->load());
            ch[c].bands[b].gainStepIndex = static_cast<int> (apvts_.getRawParameterValue (bandParamId (c, b, "gain"))->load());
            ch[c].bands[b].shape         = static_cast<dq95::FilterFunction> (
                static_cast<int> (apvts_.getRawParameterValue (bandParamId (c, b, "func"))->load()));
            ch[c].bands[b].bypassed      = apvts_.getRawParameterValue (bandParamId (c, b, "bypass"))->load() > 0.5f;
        }

        ch[c].lowShelfFreqIndex  = static_cast<int> (apvts_.getRawParameterValue (chParamId (c, "low_shelf_freq"))->load());
        ch[c].lowShelfSelect     = apvts_.getRawParameterValue (chParamId (c, "low_shelf_sel"))->load() > 0.5f;
        ch[c].highShelfFreqIndex = static_cast<int> (apvts_.getRawParameterValue (chParamId (c, "high_shelf_freq"))->load());
        ch[c].highShelfSelect    = apvts_.getRawParameterValue (chParamId (c, "high_shelf_sel"))->load() > 0.5f;
        ch[c].outputLevelDb      = static_cast<double> (apvts_.getRawParameterValue (chParamId (c, "out_level"))->load());
    }

    dq95::GlobalParams gl {};
    gl.matrixMode      = static_cast<dq95::MatrixMode> (static_cast<int> (apvts_.getRawParameterValue ("matrix_mode")->load()));
    gl.monitorChannel  = static_cast<dq95::MonitorChannel> (static_cast<int> (apvts_.getRawParameterValue ("monitor_ch")->load()));
    gl.oversampleRate  = static_cast<dq95::OversampleRate> (static_cast<int> (apvts_.getRawParameterValue ("oversampling")->load()));
    gl.inputTrimDb     = static_cast<double> (apvts_.getRawParameterValue ("input_trim")->load());
    gl.tubeIronDrive   = static_cast<double> (apvts_.getRawParameterValue ("tube_drive")->load()) * 0.01;
    gl.analogTolerance = apvts_.getRawParameterValue ("analog_tol")->load() > 0.5f;
    gl.autoGain        = apvts_.getRawParameterValue ("auto_gain")->load() > 0.5f;

    engine_.updateParameters (ch, gl);
}

void VacuvoxDQ95AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    syncEngineParameters();

    const int numChannels = buffer.getNumChannels();
    const int numSamples  = buffer.getNumSamples();

    float peakL = 0.0f;
    float peakR = 0.0f;

    if (numChannels >= 2)
    {
        auto* left  = buffer.getWritePointer (0);
        auto* right = buffer.getWritePointer (1);

        for (int i = 0; i < numSamples; ++i)
        {
            double l = static_cast<double> (left[i]);
            double r = static_cast<double> (right[i]);
            engine_.processStereoSample (l, r);
            left[i]  = static_cast<float> (l);
            right[i] = static_cast<float> (r);
            peakL = std::max (peakL, std::abs (left[i]));
            peakR = std::max (peakR, std::abs (right[i]));
        }
    }
    else if (numChannels == 1)
    {
        auto* mono = buffer.getWritePointer (0);
        for (int i = 0; i < numSamples; ++i)
        {
            double l = static_cast<double> (mono[i]);
            double r = l;
            engine_.processStereoSample (l, r);
            mono[i] = static_cast<float> (l);
            peakL = std::max (peakL, std::abs (mono[i]));
            peakR = peakL;
        }
    }

    outPeak_[0].store (peakL, std::memory_order_relaxed);
    outPeak_[1].store (peakR, std::memory_order_relaxed);
}

const juce::StringArray& VacuvoxDQ95AudioProcessor::getFactoryPresetNames()
{
    static const juce::StringArray names {
        "Init (Klangfilm + Iron Only)",
        "Abbey Road Mastering Glue",
        "Decca 1950s Liquid Air",
        "M/S Holographic Wide Master",
        "Warm Permalloy Low-End Weight",
        "Vocal & Midrange Presence Silk"
    };
    return names;
}

int VacuvoxDQ95AudioProcessor::getNumPrograms() { return getFactoryPresetNames().size(); }
int VacuvoxDQ95AudioProcessor::getCurrentProgram() { return currentPresetIndex_.load(); }
void VacuvoxDQ95AudioProcessor::setCurrentProgram (int index) { loadFactoryPreset (index); }
const juce::String VacuvoxDQ95AudioProcessor::getProgramName (int index) { return getFactoryPresetNames()[index]; }
void VacuvoxDQ95AudioProcessor::changeProgramName (int, const juce::String&) {}

void VacuvoxDQ95AudioProcessor::loadFactoryPreset (int presetIndex)
{
    currentPresetIndex_.store (juce::jlimit (0, getNumPrograms() - 1, presetIndex));

    auto setParam = [this] (const juce::String& id, float value)
    {
        if (auto* p = apvts_.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    };

    isSyncingLink_.store (true, std::memory_order_relaxed);

    // Reset to clean flat defaults first
    setParam ("matrix_mode", 0.0f);
    setParam ("monitor_ch", 0.0f);
    setParam ("stereo_link", 1.0f);
    setParam ("input_trim", 0.0f);
    setParam ("tube_drive", 100.0f);
    setParam ("analog_tol", 1.0f);
    setParam ("auto_gain", 0.0f);

    for (int ch = 0; ch < 2; ++ch)
    {
        for (int b = 0; b < 4; ++b)
        {
            setParam (bandParamId (ch, b, "freq"), 2.0f);
            setParam (bandParamId (ch, b, "gain"), static_cast<float> (dq95::kGainZeroStepIndex));
            setParam (bandParamId (ch, b, "func"), (b == 0) ? 4.0f : (b == 3 ? 0.0f : 2.0f));
            setParam (bandParamId (ch, b, "bypass"), 0.0f);
        }
        setParam (chParamId (ch, "low_shelf_freq"), 1.0f);
        setParam (chParamId (ch, "low_shelf_sel"), 0.0f);
        setParam (chParamId (ch, "high_shelf_freq"), 2.0f);
        setParam (chParamId (ch, "high_shelf_sel"), 0.0f);
        setParam (chParamId (ch, "out_level"), 0.0f);
    }

    switch (presetIndex)
    {
        case 1: // Abbey Road Mastering Glue
            for (int ch = 0; ch < 2; ++ch)
            {
                setParam (bandParamId (ch, 0, "freq"), 2.0f); // 64 Hz
                setParam (bandParamId (ch, 0, "gain"), 14.0f); // +1.5 dB
                setParam (bandParamId (ch, 0, "func"), 3.0f); // BL
                setParam (bandParamId (ch, 1, "freq"), 1.0f); // 256 Hz
                setParam (bandParamId (ch, 1, "gain"), 9.0f); // -1.0 dB
                setParam (bandParamId (ch, 1, "func"), 2.0f); // MED
                setParam (bandParamId (ch, 3, "freq"), 3.0f); // 11.5 kHz
                setParam (bandParamId (ch, 3, "gain"), 14.0f); // +1.5 dB
                setParam (bandParamId (ch, 3, "func"), 0.0f); // H.SH
            }
            setParam ("tube_drive", 115.0f);
            break;

        case 2: // Decca 1950s Liquid Air
            for (int ch = 0; ch < 2; ++ch)
            {
                setParam (chParamId (ch, "low_shelf_sel"), 1.0f);
                setParam (chParamId (ch, "low_shelf_freq"), 1.0f); // 40 Hz Decca Low Shelf
                setParam (bandParamId (ch, 0, "gain"), 15.0f); // +2.0 dB

                setParam (chParamId (ch, "high_shelf_sel"), 1.0f);
                setParam (chParamId (ch, "high_shelf_freq"), 3.0f); // 40 kHz Decca Air Shelf
                setParam (bandParamId (ch, 3, "gain"), 18.0f); // +4.0 dB
            }
            setParam ("tube_drive", 120.0f);
            break;

        case 3: // M/S Holographic Wide Master
            setParam ("matrix_mode", 2.0f); // M/S
            setParam ("stereo_link", 0.0f);
            // Mid (Ch 1): Punchy 64 Hz +1.5 dB, clean 256 Hz -1 dB, warm 1.45 kHz +0.5 dB
            setParam (bandParamId (0, 0, "freq"), 2.0f);
            setParam (bandParamId (0, 0, "gain"), 14.0f); // +1.5 dB
            setParam (bandParamId (0, 0, "func"), 3.0f);  // BL
            setParam (bandParamId (0, 1, "freq"), 1.0f);  // 256 Hz
            setParam (bandParamId (0, 1, "gain"), 9.0f);  // -1.0 dB
            // Side (Ch 2): Subtle sub tightening + lush Decca 30 kHz air bloom!
            setParam (bandParamId (1, 0, "freq"), 1.0f);  // 45 Hz
            setParam (bandParamId (1, 0, "gain"), 8.0f);  // -1.5 dB
            setParam (bandParamId (1, 0, "func"), 4.0f);  // L.SH
            setParam (chParamId (1, "high_shelf_sel"), 1.0f);
            setParam (chParamId (1, "high_shelf_freq"), 2.0f); // 30 kHz
            setParam (bandParamId (1, 3, "gain"), 17.0f); // +3.0 dB
            setParam ("tube_drive", 125.0f);
            break;

        case 4: // Warm Permalloy Low-End Weight
            for (int ch = 0; ch < 2; ++ch)
            {
                setParam (bandParamId (ch, 0, "freq"), 2.0f); // 64 Hz
                setParam (bandParamId (ch, 0, "gain"), 17.0f); // +3.0 dB
                setParam (bandParamId (ch, 0, "func"), 3.0f); // BL
                setParam (bandParamId (ch, 1, "freq"), 0.0f); // 181 Hz
                setParam (bandParamId (ch, 1, "gain"), 13.0f); // +1.0 dB
                setParam (bandParamId (ch, 1, "func"), 3.0f); // BL
                setParam (bandParamId (ch, 3, "freq"), 4.0f); // 16.4 kHz
                setParam (bandParamId (ch, 3, "gain"), 13.0f); // +1.0 dB
                setParam (bandParamId (ch, 3, "func"), 0.0f); // H.SH
            }
            setParam ("tube_drive", 150.0f);
            break;

        case 5: // Vocal & Midrange Presence Silk
            for (int ch = 0; ch < 2; ++ch)
            {
                setParam (bandParamId (ch, 1, "freq"), 2.0f); // 362 Hz
                setParam (bandParamId (ch, 1, "gain"), 8.0f); // -1.5 dB
                setParam (bandParamId (ch, 1, "func"), 2.0f); // MED
                setParam (bandParamId (ch, 2, "freq"), 3.0f); // 2.6 kHz
                setParam (bandParamId (ch, 2, "gain"), 15.0f); // +2.0 dB
                setParam (bandParamId (ch, 2, "func"), 3.0f); // BL
                setParam (chParamId (ch, "high_shelf_sel"), 1.0f);
                setParam (chParamId (ch, "high_shelf_freq"), 2.0f); // 30 kHz
                setParam (bandParamId (ch, 3, "gain"), 16.0f); // +2.5 dB
            }
            setParam ("tube_drive", 130.0f);
            break;

        default: // 0: Init
            break;
    }

    isSyncingLink_.store (false, std::memory_order_relaxed);
}

void VacuvoxDQ95AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts_.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VacuvoxDQ95AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts_.state.getType()))
        apvts_.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessorEditor* VacuvoxDQ95AudioProcessor::createEditor()
{
    return new VacuvoxDQ95AudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VacuvoxDQ95AudioProcessor();
}

#include "PluginEditor.h"

namespace
{
constexpr int kEditorWidth     = 1260;
constexpr int kFaceplateHeight = 598;
constexpr int kUtilityHeight   = 54;
constexpr int kEditorHeight    = kFaceplateHeight + kUtilityHeight;

juce::StringArray getFreqTickLabels (int band)
{
    switch (band)
    {
        case 0: return { "32", "45", "64", "91", "128" };
        case 1: return { "181", "256", "362", "512", "724" };
        case 2: return { "1.0", "1.45", "2.05", "2.6", "3.25" };
        case 3: return { "4.1", "5.8", "8.1", "11.5", "16.4" };
        default: return {};
    }
}

juce::StringArray getGainTickLabels()
{
    // 23 steps: label key dB landmarks cleanly without crowding
    return {
        "-10", "", "-6", "", "-4", "", "", "-2", "", "", "",
        "0",
        "", "", "", "+2", "", "", "+4", "", "+6", "", "+10"
    };
}

juce::StringArray getOutLevelTickLabels()
{
    // -12 to +12 dB in 0.5 dB steps (49 positions): show key cardinal markings
    juce::StringArray arr;
    for (int i = 0; i <= 24; ++i)
    {
        const int db = -12 + i;
        if (db == -12 || db == -6 || db == 0 || db == 6 || db == 12)
            arr.add ((db > 0 ? "+" : "") + juce::String (db));
        else if (db % 3 == 0)
            arr.add ("");
    }
    return { "-12", "", "-6", "", "0", "", "+6", "", "+12" };
}

} // namespace

VacuvoxDQ95AudioProcessorEditor::VacuvoxDQ95AudioProcessorEditor (VacuvoxDQ95AudioProcessor& p)
    : AudioProcessorEditor (&p), processor_ (p)
{
    setLookAndFeel (&lnf_);
    setSize (kEditorWidth, kEditorHeight);

    auto& apvts = processor_.getAPVTS();

    const juce::StringArray funcLabels { "H.SH", "SH", "MED", "BL", "L.SH" };
    const juce::StringArray deccaHighLabels { "10", "20", "30", "40", "50" };
    const juce::StringArray deccaLowLabels  { "25", "40", "60", "80", "100" };
    const auto gainLabels = getGainTickLabels();
    const auto outLabels  = getOutLevelTickLabels();

    for (int ch = 0; ch < 2; ++ch)
    {
        auto& cc = chControls_[ch];

        for (int b = 0; b < 4; ++b)
        {
            auto& bc = cc.bands[b];
            bc.freqDial = std::make_unique<dq95ui::SteppedDialControl> ("Frequency", getFreqTickLabels (b), -1.75f, 1.75f);
            bc.gainDial = std::make_unique<dq95ui::SteppedDialControl> ("Gain",      gainLabels,           -2.35f, 2.35f);
            bc.funcDial = std::make_unique<dq95ui::SteppedDialControl> ("Function",  funcLabels,           -1.75f, 1.75f);
            bc.bypassToggle = std::make_unique<dq95ui::HardwareToggle> ("Bypass", "", false);

            addAndMakeVisible (*bc.freqDial);
            addAndMakeVisible (*bc.gainDial);
            addAndMakeVisible (*bc.funcDial);
            addAndMakeVisible (*bc.bypassToggle);

            bc.freqAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, VacuvoxDQ95AudioProcessor::bandParamId (ch, b, "freq"),   bc.freqDial->getSlider());
            bc.gainAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, VacuvoxDQ95AudioProcessor::bandParamId (ch, b, "gain"),   bc.gainDial->getSlider());
            bc.funcAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, VacuvoxDQ95AudioProcessor::bandParamId (ch, b, "func"),   bc.funcDial->getSlider());
            bc.bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, VacuvoxDQ95AudioProcessor::bandParamId (ch, b, "bypass"), bc.bypassToggle->getButton());
        }

        // Decca 1950s High & Low Shelf Extensions
        cc.highShelfDial = std::make_unique<dq95ui::SteppedDialControl> ("High Shelf", deccaHighLabels, -1.75f, 1.75f);
        cc.highShelfToggle = std::make_unique<dq95ui::HardwareToggle> ("Select", "", true, dq95ui::Colors::kAmberLedOn);
        cc.lowShelfDial  = std::make_unique<dq95ui::SteppedDialControl> ("Low Shelf",  deccaLowLabels,  -1.75f, 1.75f);
        cc.lowShelfToggle = std::make_unique<dq95ui::HardwareToggle> ("Select", "", true, dq95ui::Colors::kAmberLedOn);
        cc.outLevelDial  = std::make_unique<dq95ui::SteppedDialControl> ("Output Level", outLabels,     -2.30f, 2.30f);

        addAndMakeVisible (*cc.highShelfDial);
        addAndMakeVisible (*cc.highShelfToggle);
        addAndMakeVisible (*cc.lowShelfDial);
        addAndMakeVisible (*cc.lowShelfToggle);
        addAndMakeVisible (*cc.outLevelDial);

        cc.highShelfFreqAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, VacuvoxDQ95AudioProcessor::chParamId (ch, "high_shelf_freq"), cc.highShelfDial->getSlider());
        cc.highShelfSelAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, VacuvoxDQ95AudioProcessor::chParamId (ch, "high_shelf_sel"),  cc.highShelfToggle->getButton());
        cc.lowShelfFreqAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, VacuvoxDQ95AudioProcessor::chParamId (ch, "low_shelf_freq"),  cc.lowShelfDial->getSlider());
        cc.lowShelfSelAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, VacuvoxDQ95AudioProcessor::chParamId (ch, "low_shelf_sel"),   cc.lowShelfToggle->getButton());
        cc.outLevelAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, VacuvoxDQ95AudioProcessor::chParamId (ch, "out_level"),       cc.outLevelDial->getSlider());
    }

    // Pilot lamp + Center hardware 3-way switches
    addAndMakeVisible (pilotLamp_);
    matrixSwitch_.attachToParameter (apvts, "matrix_mode");
    monitorSwitch_.attachToParameter (apvts, "monitor_ch");
    addAndMakeVisible (matrixSwitch_);
    addAndMakeVisible (monitorSwitch_);

    // Discrete Bottom Mastering Utility Bar
    linkBtn_.getProperties().set ("isUtility", true);
    tolBtn_.getProperties().set ("isUtility", true);
    autoGainBtn_.getProperties().set ("isUtility", true);
    addAndMakeVisible (linkBtn_);
    addAndMakeVisible (tolBtn_);
    addAndMakeVisible (autoGainBtn_);

    linkAtt_     = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "stereo_link", linkBtn_);
    tolAtt_      = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "analog_tol",  tolBtn_);
    autoGainAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "auto_gain",   autoGainBtn_);

    auto setupUtilSlider = [this] (juce::Slider& s, juce::Label& lbl, const juce::String& name, const juce::String& suffix)
    {
        s.getProperties().set ("isUtility", true);
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        s.setTextValueSuffix (suffix);
        s.setColour (juce::Slider::textBoxTextColourId, dq95ui::Colors::kSilkscreenWhite);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (s);

        lbl.setText (name, juce::dontSendNotification);
        lbl.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        lbl.setColour (juce::Label::textColourId, dq95ui::Colors::kSilkscreenDim);
        lbl.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (lbl);
    };

    setupUtilSlider (inputTrimSlider_, inputTrimLabel_, "IN TRIM", " dB");
    setupUtilSlider (tubeDriveSlider_, tubeDriveLabel_, "TUBE / IRON", "%");
    inputTrimAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "input_trim", inputTrimSlider_);
    tubeDriveAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "tube_drive", tubeDriveSlider_);

    osLabel_.setText ("OVERSAMPLE", juce::dontSendNotification);
    osLabel_.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    osLabel_.setColour (juce::Label::textColourId, dq95ui::Colors::kSilkscreenDim);
    addAndMakeVisible (osLabel_);

    osBox_.addItemList ({ "2x", "4x", "8x" }, 1);
    addAndMakeVisible (osBox_);
    osAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "oversampling", osBox_);

    presetLabel_.setText ("PRESET", juce::dontSendNotification);
    presetLabel_.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    presetLabel_.setColour (juce::Label::textColourId, dq95ui::Colors::kSilkscreenDim);
    addAndMakeVisible (presetLabel_);

    presetBox_.addItemList (VacuvoxDQ95AudioProcessor::getFactoryPresetNames(), 1);
    presetBox_.setSelectedId (processor_.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox_.onChange = [this]
    {
        const int idx = presetBox_.getSelectedId() - 1;
        if (idx >= 0)
            processor_.loadFactoryPreset (idx);
    };
    addAndMakeVisible (presetBox_);

    startTimerHz (15);
}

VacuvoxDQ95AudioProcessorEditor::~VacuvoxDQ95AudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VacuvoxDQ95AudioProcessorEditor::timerCallback()
{
    auto& apvts = processor_.getAPVTS();
    const bool bypassed = static_cast<int> (apvts.getRawParameterValue ("matrix_mode")->load()) == 1;
    pilotLamp_.setLit (! bypassed);

    // Visually dim inactive TG12412 frequency/function dials when Decca Shelf or Band Bypass is active
    for (int ch = 0; ch < 2; ++ch)
    {
        const bool hiShelf = apvts.getRawParameterValue (VacuvoxDQ95AudioProcessor::chParamId (ch, "high_shelf_sel"))->load() > 0.5f;
        const bool loShelf = apvts.getRawParameterValue (VacuvoxDQ95AudioProcessor::chParamId (ch, "low_shelf_sel"))->load() > 0.5f;

        chControls_[ch].highShelfDial->setDimmed (! hiShelf);
        chControls_[ch].lowShelfDial->setDimmed  (! loShelf);

        for (int b = 0; b < 4; ++b)
        {
            const bool bandByp = apvts.getRawParameterValue (VacuvoxDQ95AudioProcessor::bandParamId (ch, b, "bypass"))->load() > 0.5f;
            const bool shelfOverride = (b == 0 && loShelf) || (b == 3 && hiShelf);
            chControls_[ch].bands[b].freqDial->setDimmed (bandByp || shelfOverride);
            chControls_[ch].bands[b].funcDial->setDimmed (bandByp || shelfOverride);
            chControls_[ch].bands[b].gainDial->setDimmed (bandByp);
        }
    }
}

void VacuvoxDQ95AudioProcessorEditor::drawRackEarsAndFaceplate (juce::Graphics& g, juce::Rectangle<int> fp)
{
    // Matte-black brushed anodized aluminum gradient
    juce::ColourGradient bg (dq95ui::Colors::kFaceplateTop, 0.0f, 0.0f,
                             dq95ui::Colors::kFaceplateBottom, 0.0f, static_cast<float> (fp.getHeight()), false);
    g.setGradientFill (bg);
    g.fillRect (fp);

    // Subtle horizontal brushed-metal grain
    g.setColour (juce::Colours::white.withAlpha (0.014f));
    for (int y = 0; y < fp.getHeight(); y += 3)
        g.drawHorizontalLine (y, 0.0f, static_cast<float> (fp.getWidth()));

    // Rack-mount ear slots (left & right edges)
    auto drawRackSlot = [&g] (float x, float y)
    {
        g.setColour (juce::Colour (0xFF040506));
        g.fillRoundedRectangle (x, y, 22.0f, 12.0f, 6.0f);
        g.setColour (juce::Colour (0xFF33353B));
        g.drawRoundedRectangle (x, y, 22.0f, 12.0f, 6.0f, 1.0f);
    };
    drawRackSlot (10.0f, 52.0f);
    drawRackSlot (10.0f, static_cast<float> (fp.getHeight()) - 64.0f);
    drawRackSlot (static_cast<float> (fp.getWidth()) - 32.0f, 52.0f);
    drawRackSlot (static_cast<float> (fp.getWidth()) - 32.0f, static_cast<float> (fp.getHeight()) - 64.0f);

    // Center VACUVOX DQ-95 silkscreen badge
    const float midX = fp.getWidth() * 0.5f;
    const float midY = fp.getHeight() * 0.5f;
    g.setColour (dq95ui::Colors::kSilkscreenWhite);
    g.setFont (juce::FontOptions (15.5f, juce::Font::bold));
    g.drawText ("VACUVOX", juce::Rectangle<float> (midX - 52.0f, midY - 19.0f, 104.0f, 18.0f), juce::Justification::centred);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText ("DQ-95",   juce::Rectangle<float> (midX - 52.0f, midY - 1.0f,  104.0f, 18.0f), juce::Justification::centred);

    // Row section headers & crisp silkscreen hairlines on both Channel 1 & Channel 2
    const std::array<const char*, 4> rowTitles = { "TREBLE", "HIGH-MID", "LOW-MID", "BASS" };
    const int topPad = 14;
    const int rowH   = (fp.getHeight() - 24) / 4;

    for (int ch = 0; ch < 2; ++ch)
    {
        const int xStart = (ch == 0) ? 54 : 656;
        const int xEnd   = (ch == 0) ? 586 : 1206;
        const int labelCenterX = xStart + 345; // Centered over Frequency/Gain/Function columns

        for (int r = 0; r < 4; ++r)
        {
            const int ry = topPad + r * rowH;
            g.setColour (dq95ui::Colors::kDividerLine);
            g.drawHorizontalLine (ry + 7, static_cast<float> (xStart + 115), static_cast<float> (labelCenterX - 42));
            g.drawHorizontalLine (ry + 7, static_cast<float> (labelCenterX + 42), static_cast<float> (xEnd));

            g.setColour (dq95ui::Colors::kSilkscreenWhite.withAlpha (0.94f));
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (rowTitles[static_cast<size_t> (r)],
                        labelCenterX - 42, ry, 84, 15, juce::Justification::centred, false);
        }
    }
}

void VacuvoxDQ95AudioProcessorEditor::paint (juce::Graphics& g)
{
    drawRackEarsAndFaceplate (g, { 0, 0, getWidth(), kFaceplateHeight });

    // Discrete Bottom Mastering Utility Bar
    const juce::Rectangle<int> utilBar (0, kFaceplateHeight, getWidth(), kUtilityHeight);
    g.setColour (dq95ui::Colors::kUtilityBarBg);
    g.fillRect (utilBar);
    g.setColour (juce::Colour (0xFF2A2C32));
    g.drawHorizontalLine (kFaceplateHeight, 0.0f, static_cast<float> (getWidth()));
}

void VacuvoxDQ95AudioProcessorEditor::resized()
{
    const int topPad = 24;
    const int rowH   = (kFaceplateHeight - 24) / 4;
    const int dialW  = 118;
    const int dialH  = 118;

    // Exact 1:1 hardware faceplate column geometry:
    // Row 0 = TREBLE (Band 3), Row 1 = HIGH-MID (Band 2), Row 2 = LOW-MID (Band 1), Row 3 = BASS (Band 0)
    const std::array<int, 4> rowToBand = { 3, 2, 1, 0 };

    for (int ch = 0; ch < 2; ++ch)
    {
        auto& cc = chControls_[ch];
        const int baseX = (ch == 0) ? 54 : 656;

        const int col0X = baseX;        // Shelf Freq / Pilot or Matrix / Output Level
        const int col1X = baseX + 148;  // Frequency
        const int col2X = baseX + 276;  // Gain
        const int col3X = baseX + 414;  // Function

        for (int r = 0; r < 4; ++r)
        {
            const int bandIdx = rowToBand[static_cast<size_t> (r)];
            const int ry = topPad + r * rowH + 6;
            auto& bc = cc.bands[static_cast<size_t> (bandIdx)];

            bc.freqDial->setBounds (col1X, ry, dialW, dialH);
            bc.gainDial->setBounds (col2X, ry, dialW, dialH);
            bc.funcDial->setBounds (col3X, ry, dialW, dialH);

            // Per-band Bypass toggle nestled between Gain and Function
            bc.bypassToggle->setBounds (col2X + dialW - 4, ry + 54, 42, 48);
        }

        // Col 0 Row 0: Decca High Shelf Freq + Select Shelf toggle
        cc.highShelfDial->setBounds   (col0X, topPad + 6, dialW, dialH);
        cc.highShelfToggle->setBounds (col0X + dialW - 4, topPad + 54, 40, 56);

        // Col 0 Row 1: Emerald Power Pilot (Ch 1) OR Center Matrix + Monitor switches (Ch 2)
        if (ch == 0)
        {
            pilotLamp_.setBounds (col0X + 18, topPad + rowH + 22, 82, 86);
        }
        else
        {
            matrixSwitch_.setBounds  (col0X + 6,  topPad + rowH + 28, 52, 68);
            monitorSwitch_.setBounds (col0X + 64, topPad + rowH + 28, 56, 68);
        }

        // Col 0 Row 2: Stepped Output Level Attenuator
        cc.outLevelDial->setBounds (col0X, topPad + 2 * rowH + 6, dialW, dialH);

        // Col 0 Row 3: Decca Low Shelf Freq + Select Shelf toggle
        cc.lowShelfDial->setBounds   (col0X, topPad + 3 * rowH + 6, dialW, dialH);
        cc.lowShelfToggle->setBounds (col0X + dialW - 4, topPad + 3 * rowH + 54, 40, 56);
    }

    // Discrete Bottom Mastering Utility Bar Layout
    const int uy = kFaceplateHeight + 11;
    const int uh = 32;

    linkBtn_.setBounds     (28,  uy + 3, 72, 26);
    tolBtn_.setBounds      (110, uy + 3, 96, 26);
    autoGainBtn_.setBounds (216, uy + 3, 88, 26);

    inputTrimLabel_.setBounds  (324, uy + 6, 60, 20);
    inputTrimSlider_.setBounds (388, uy - 2, 108, uh + 4);

    tubeDriveLabel_.setBounds  (514, uy + 6, 86, 20);
    tubeDriveSlider_.setBounds (604, uy - 2, 108, uh + 4);

    osLabel_.setBounds (736, uy + 6, 82, 20);
    osBox_.setBounds   (820, uy + 3, 66, 26);

    presetLabel_.setBounds (910, uy + 6, 56, 20);
    presetBox_.setBounds   (968, uy + 3, 264, 26);
}

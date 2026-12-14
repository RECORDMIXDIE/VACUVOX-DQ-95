#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DQ95LookAndFeel.h"

namespace dq95ui
{

// ============================================================================
// Stepped Hardware Rotary Knob with Radial Silkscreen Labels & Tick Marks
// ============================================================================
class SteppedDialControl : public juce::Component
{
public:
    SteppedDialControl (const juce::String& title,
                        const juce::StringArray& tickLabels,
                        float startAngleRad = -2.18f,
                        float endAngleRad   =  2.18f)
        : title_ (title),
          tickLabels_ (tickLabels),
          startAngle_ (startAngleRad),
          endAngle_ (endAngleRad)
    {
        slider_.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider_.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider_.setRotaryParameters (startAngle_, endAngle_, true);
        slider_.setDoubleClickReturnValue (true, 0.0);
        addAndMakeVisible (slider_);
    }

    juce::Slider& getSlider() noexcept { return slider_; }

    void setDimmed (bool dimmed) noexcept
    {
        if (dimmed_ != dimmed)
        {
            dimmed_ = dimmed;
            setAlpha (dimmed_ ? 0.42f : 1.0f);
            repaint();
        }
    }

    void resized() override
    {
        // Leave bottom margin for title label and outer ring for radial silkscreen ticks
        auto area = getLocalBounds();
        area.removeFromBottom (16);
        area.removeFromTop (6);
        slider_.setBounds (area.reduced (10, 4));
    }

    void paint (juce::Graphics& g) override
    {
        const auto sBounds = slider_.getBounds().toFloat();
        const float cx = sBounds.getCentreX();
        const float cy = sBounds.getCentreY();
        const float knobR = std::min (sBounds.getWidth(), sBounds.getHeight()) * 0.36f;
        const float tickInnerR = knobR + 4.0f;
        const float tickOuterR = knobR + 8.0f;
        const float labelR     = knobR + 16.5f;

        const int numTicks = tickLabels_.size();
        if (numTicks > 1)
        {
            g.setFont (juce::FontOptions (9.0f, juce::Font::plain));
            for (int i = 0; i < numTicks; ++i)
            {
                const float norm = static_cast<float> (i) / static_cast<float> (numTicks - 1);
                const float a = startAngle_ + norm * (endAngle_ - startAngle_);
                const float sinA = std::sin (a);
                const float cosA = -std::cos (a);

                const bool hasLabel = tickLabels_[i].isNotEmpty();
                g.setColour (hasLabel ? Colors::kSilkscreenWhite.withAlpha (0.85f)
                                      : Colors::kSilkscreenDim.withAlpha (0.55f));
                g.drawLine (cx + sinA * tickInnerR, cy + cosA * tickInnerR,
                            cx + sinA * (hasLabel ? tickOuterR : tickInnerR + 2.8f),
                            cy + cosA * (hasLabel ? tickOuterR : tickInnerR + 2.8f),
                            hasLabel ? 1.15f : 0.85f);

                if (hasLabel)
                {
                    const float lx = cx + sinA * labelR;
                    const float ly = cy + cosA * labelR;
                    g.setColour (Colors::kSilkscreenWhite.withAlpha (0.90f));
                    g.drawText (tickLabels_[i],
                                juce::Rectangle<float> (lx - 18.0f, ly - 6.0f, 36.0f, 12.0f),
                                juce::Justification::centred, false);
                }
            }
        }

        // Bottom silkscreen title
        g.setColour (Colors::kSilkscreenWhite.withAlpha (0.92f));
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (title_, 0, getHeight() - 16, getWidth(), 15, juce::Justification::centred, false);
    }

private:
    juce::String title_;
    juce::StringArray tickLabels_;
    float startAngle_;
    float endAngle_;
    bool dimmed_ = false;
    juce::Slider slider_;
};

// ============================================================================
// Hardware Toggle Switch with Silkscreen Caption + Optional Status LED
// ============================================================================
class HardwareToggle : public juce::Component
{
public:
    HardwareToggle (const juce::String& topLabel,
                    const juce::String& bottomLabel = {},
                    bool showLed = false,
                    juce::Colour ledColour = Colors::kAmberLedOn)
        : topLabel_ (topLabel),
          bottomLabel_ (bottomLabel),
          showLed_ (showLed),
          ledColour_ (ledColour)
    {
        button_.setClickingTogglesState (true);
        button_.onClick = [this] { repaint(); };
        addAndMakeVisible (button_);
    }

    juce::ToggleButton& getButton() noexcept { return button_; }

    void resized() override
    {
        auto b = getLocalBounds();
        b.removeFromTop (topLabel_.isNotEmpty() ? 14 : 2);
        if (showLed_) b.removeFromBottom (12);
        else if (bottomLabel_.isNotEmpty()) b.removeFromBottom (13);
        button_.setBounds (b.withSizeKeepingCentre (26, 30));
    }

    void paint (juce::Graphics& g) override
    {
        g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
        g.setColour (Colors::kSilkscreenWhite.withAlpha (0.88f));

        if (topLabel_.isNotEmpty())
            g.drawText (topLabel_, 0, 0, getWidth(), 14, juce::Justification::centred, false);

        if (bottomLabel_.isNotEmpty() && ! showLed_)
            g.drawText (bottomLabel_, 0, getHeight() - 13, getWidth(), 12, juce::Justification::centred, false);

        if (showLed_)
        {
            const bool on = button_.getToggleState();
            const float cx = getWidth() * 0.5f;
            const float cy = getHeight() - 6.0f;
            const float r  = 3.4f;

            if (on)
            {
                juce::ColourGradient glow (ledColour.withAlpha (0.65f), cx, cy,
                                           ledColour.withAlpha (0.0f), cx + 9.0f, cy, true);
                g.setGradientFill (glow);
                g.fillEllipse (cx - 9.0f, cy - 9.0f, 18.0f, 18.0f);
            }

            g.setColour (on ? ledColour : juce::Colour (0xFF2A2B30));
            g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
            g.setColour (juce::Colours::white.withAlpha (on ? 0.55f : 0.15f));
            g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, 0.8f);
        }
    }

private:
    juce::String topLabel_;
    juce::String bottomLabel_;
    bool showLed_;
    juce::Colour ledColour_;
    juce::ToggleButton button_;
};

// ============================================================================
// 3-Position Hardware Chrome Toggle Switch (L/R | Bypass | M/S and Ch1 | Both | Ch2)
// ============================================================================
class ThreeWayHardwareSwitch : public juce::Component
{
public:
    ThreeWayHardwareSwitch (const juce::String& label0,
                            const juce::String& label1,
                            const juce::String& label2)
        : labels_ { label0, label1, label2 }
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void attachToParameter (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId)
    {
        if (auto* param = apvts.getParameter (paramId))
        {
            attachment_ = std::make_unique<juce::ParameterAttachment> (
                *param,
                [this] (float v)
                {
                    currentState_ = juce::jlimit (0, 2, static_cast<int> (std::round (v)));
                    repaint();
                });
            attachment_->sendInitialUpdate();
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        // Click top/mid/bottom or cycle on click
        int nextState = currentState_;
        const float relY = static_cast<float> (e.y) / static_cast<float> (std::max (1, getHeight()));
        if (relY < 0.34f)      nextState = 0;
        else if (relY < 0.66f) nextState = 1;
        else                   nextState = 2;

        if (nextState == currentState_)
            nextState = (currentState_ + 1) % 3;

        if (attachment_ != nullptr)
            attachment_->setValueAsCompleteGesture (static_cast<float> (nextState));
    }

    void paint (juce::Graphics& g) override
    {
        const float w = static_cast<float> (getWidth());
        const float h = static_cast<float> (getHeight());
        const float cx = w * 0.5f;
        const float cy = h * 0.5f;

        g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
        for (int i = 0; i < 3; ++i)
        {
            const bool active = (currentState_ == i);
            g.setColour (active ? Colors::kSilkscreenWhite : Colors::kSilkscreenDim.withAlpha (0.65f));
            const float yPos = (i == 0) ? 0.0f : (i == 1 ? cy - 6.0f : h - 13.0f);
            if (i == 1)
                g.drawText (labels_[1], 0, static_cast<int> (yPos), static_cast<int> (w), 12,
                            juce::Justification::centredRight, false);
            else
                g.drawText (labels_[i], 0, static_cast<int> (yPos), static_cast<int> (w), 12,
                            juce::Justification::centred, false);
        }

        // Mounting bushing
        const float nutR = 7.5f;
        juce::ColourGradient nutGrad (Colors::kChromeLight, cx - nutR, cy - nutR,
                                      Colors::kChromeDark,  cx + nutR, cy + nutR, false);
        g.setGradientFill (nutGrad);
        g.fillEllipse (cx - nutR, cy - nutR, nutR * 2.0f, nutR * 2.0f);
        g.setColour (juce::Colour (0xFF181A1E));
        g.fillEllipse (cx - 3.8f, cy - 3.8f, 7.6f, 7.6f);

        // Chrome bat handle (up / center / down)
        const float dir = (currentState_ == 0) ? -1.0f : (currentState_ == 2 ? 1.0f : 0.0f);
        if (std::abs (dir) < 0.1f)
        {
            juce::ColourGradient capGrad (juce::Colour (0xFFF4F5F7), cx - 3.0f, cy - 3.0f,
                                          juce::Colour (0xFF6B6E75), cx + 3.0f, cy + 3.0f, true);
            g.setGradientFill (capGrad);
            g.fillEllipse (cx - 4.2f, cy - 4.2f, 8.4f, 8.4f);
        }
        else
        {
            const float tipY = cy + dir * 11.5f;
            juce::Path bat;
            bat.startNewSubPath (cx - 2.1f, cy);
            bat.lineTo (cx - 3.6f, tipY);
            bat.quadraticTo (cx, tipY + dir * 3.8f, cx + 3.6f, tipY);
            bat.lineTo (cx + 2.1f, cy);
            bat.closeSubPath();

            juce::ColourGradient batGrad (
                juce::Colour (0xFFF4F5F7), cx - 3.5f, std::min (cy, tipY),
                juce::Colour (0xFF686B72), cx + 3.5f, std::max (cy, tipY), false);
            g.setGradientFill (batGrad);
            g.fillPath (bat);
        }
    }

private:
    std::array<juce::String, 3> labels_;
    int currentState_ = 0;
    std::unique_ptr<juce::ParameterAttachment> attachment_;
};

// ============================================================================
// Iconic Emerald-Green Faceted Jewel Pilot Lamp ("Power On")
// ============================================================================
class EmeraldPilotLamp : public juce::Component
{
public:
    void setLit (bool lit) noexcept
    {
        if (lit_ != lit)
        {
            lit_ = lit;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const float cx = getWidth() * 0.5f;
        const float cy = getHeight() * 0.44f;
        const float r  = 14.5f;

        // Ambient emerald glow onto black faceplate
        if (lit_)
        {
            juce::ColourGradient glow (Colors::kEmeraldCore.withAlpha (0.42f), cx, cy,
                                       Colors::kEmeraldCore.withAlpha (0.0f), cx + r * 2.6f, cy, true);
            g.setGradientFill (glow);
            g.fillEllipse (cx - r * 2.6f, cy - r * 2.6f, r * 5.2f, r * 5.2f);
        }

        // Knurled chrome bezel ring
        juce::ColourGradient bezelGrad (juce::Colour (0xFF565960), cx - r, cy - r,
                                        juce::Colour (0xFF1A1B1F), cx + r, cy + r, false);
        g.setGradientFill (bezelGrad);
        g.fillEllipse (cx - r - 3.0f, cy - r - 3.0f, (r + 3.0f) * 2.0f, (r + 3.0f) * 2.0f);

        // Faceted green glass jewel
        juce::ColourGradient jewelGrad (
            lit_ ? juce::Colour (0xFF8CFFBE) : juce::Colour (0xFF1F422D), cx - r * 0.28f, cy - r * 0.28f,
            lit_ ? Colors::kEmeraldEdge      : juce::Colour (0xFF0A1710), cx + r * 0.7f,  cy + r * 0.7f, true);
        g.setGradientFill (jewelGrad);
        g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);

        // Subtle diamond facet lines
        g.setColour (juce::Colours::white.withAlpha (lit_ ? 0.26f : 0.08f));
        g.drawEllipse (cx - r * 0.58f, cy - r * 0.58f, r * 1.16f, r * 1.16f, 0.9f);
        g.fillEllipse (cx - r * 0.48f, cy - r * 0.52f, r * 0.42f, r * 0.28f);

        // Silkscreen "Power On" label below
        g.setColour (Colors::kSilkscreenWhite.withAlpha (0.90f));
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText ("Power On", 0, getHeight() - 18, getWidth(), 16, juce::Justification::centred, false);
    }

private:
    bool lit_ = true;
};

} // namespace dq95ui

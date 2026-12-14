#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace dq95ui
{

// Authentic Vacuvox DQ-95 Matte-Black Faceplate Palette
namespace Colors
{
    inline const juce::Colour kFaceplateTop    = juce::Colour (0xFF17181B);
    inline const juce::Colour kFaceplateBottom = juce::Colour (0xFF0E0F11);
    inline const juce::Colour kUtilityBarBg    = juce::Colour (0xFF0A0B0D);
    inline const juce::Colour kSilkscreenWhite = juce::Colour (0xFFECEAE4);
    inline const juce::Colour kSilkscreenDim   = juce::Colour (0xFF9A9890);
    inline const juce::Colour kDividerLine     = juce::Colour (0xFF3E3F44);
    inline const juce::Colour kEmeraldCore     = juce::Colour (0xFF2CE87A);
    inline const juce::Colour kEmeraldEdge     = juce::Colour (0xFF094F26);
    inline const juce::Colour kAmberLedOn      = juce::Colour (0xFFFFB84D);
    inline const juce::Colour kChromeLight     = juce::Colour (0xFFDCDDE0);
    inline const juce::Colour kChromeDark      = juce::Colour (0xFF54575E);
}

class DQ95LookAndFeel : public juce::LookAndFeel_V4
{
public:
    DQ95LookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xFF181A1E));
        setColour (juce::ComboBox::outlineColourId,    juce::Colour (0xFF3A3C42));
        setColour (juce::ComboBox::textColourId,       Colors::kSilkscreenWhite);
        setColour (juce::ComboBox::arrowColourId,      Colors::kSilkscreenDim);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xFF16181C));
        setColour (juce::PopupMenu::textColourId,       Colors::kSilkscreenWhite);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xFF2B3038));
        setColour (juce::TextButton::buttonColourId,   juce::Colour (0xFF1B1D22));
        setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xFF1E4D32));
        setColour (juce::TextButton::textColourOffId,  Colors::kSilkscreenDim);
        setColour (juce::TextButton::textColourOnId,   Colors::kSilkscreenWhite);
    }

    // Draws an authentic vintage fluted Bakelite teardrop/pointer rotary knob
    // matching the Vacuvox DQ-95 hardware front panel
    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<float> (
            static_cast<float> (x), static_cast<float> (y),
            static_cast<float> (width), static_cast<float> (height));

        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float radius = std::min (bounds.getWidth(), bounds.getHeight()) * 0.36f;
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        const bool isUtility = slider.getProperties().getWithDefault ("isUtility", false);

        // Soft cast drop shadow
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillEllipse (cx - radius * 1.05f, cy - radius * 0.94f + 3.0f, radius * 2.10f, radius * 2.10f);

        // Outer skirt ring (glossy Bakelite base)
        juce::ColourGradient skirtGrad (
            juce::Colour (0xFF2B2D32), cx - radius * 0.4f, cy - radius * 0.5f,
            juce::Colour (0xFF070809), cx + radius * 0.5f, cy + radius * 0.6f, true);
        g.setGradientFill (skirtGrad);
        g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

        g.setColour (juce::Colour (0xFF3A3C42).withAlpha (0.65f));
        g.drawEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.0f);

        if (isUtility)
        {
            // Clean machined matte knob for discrete utility bar
            const float innerR = radius * 0.78f;
            juce::ColourGradient capGrad (
                juce::Colour (0xFF2A2C30), cx - innerR * 0.3f, cy - innerR * 0.4f,
                juce::Colour (0xFF101114), cx + innerR * 0.4f, cy + innerR * 0.5f, false);
            g.setGradientFill (capGrad);
            g.fillEllipse (cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f);

            juce::Path ptr;
            ptr.addRoundedRectangle (-1.2f, -innerR * 0.9f, 2.4f, innerR * 0.55f, 1.0f);
            g.setColour (Colors::kSilkscreenWhite);
            g.fillPath (ptr, juce::AffineTransform::rotation (angle).translated (cx, cy));
            return;
        }

        // Authentic Bakelite fluted teardrop pointer bar (classic German/British studio switch)
        juce::Graphics::ScopedSaveState state (g);
        g.addTransform (juce::AffineTransform::rotation (angle, cx, cy));

        // Subtle scalloped flutes around the Bakelite skirt
        const int numFlutes = 8;
        g.setColour (juce::Colour (0xFF1C1E22).withAlpha (0.8f));
        for (int i = 0; i < numFlutes; ++i)
        {
            const float fa = static_cast<float> (i) * juce::MathConstants<float>::twoPi / static_cast<float> (numFlutes);
            const float fx = cx + std::sin (fa) * radius * 0.78f;
            const float fy = cy - std::cos (fa) * radius * 0.78f;
            g.fillEllipse (fx - radius * 0.14f, fy - radius * 0.14f, radius * 0.28f, radius * 0.28f);
        }

        // Teardrop raised ridge across the knob face
        juce::Path ridge;
        const float topW = radius * 0.22f;
        const float botW = radius * 0.40f;
        const float topY = cy - radius * 0.96f;
        const float botY = cy + radius * 0.84f;

        ridge.startNewSubPath (cx - topW, topY + topW);
        ridge.quadraticTo (cx, topY - topW * 0.6f, cx + topW, topY + topW);
        ridge.lineTo (cx + botW, botY - botW * 0.5f);
        ridge.quadraticTo (cx, botY + botW * 0.45f, cx - botW, botY - botW * 0.5f);
        ridge.closeSubPath();

        juce::ColourGradient ridgeGrad (
            juce::Colour (0xFF3E4046), cx - botW, cy - radius * 0.3f,
            juce::Colour (0xFF0B0C0E), cx + botW, cy + radius * 0.4f, false);
        g.setGradientFill (ridgeGrad);
        g.fillPath (ridge);

        // Specular highlight along left edge of Bakelite ridge
        g.setColour (juce::Colours::white.withAlpha (0.20f));
        g.strokePath (ridge, juce::PathStrokeType (1.0f));

        // Engraved white pointer line on tip
        g.setColour (Colors::kSilkscreenWhite);
        g.fillRoundedRectangle (cx - 1.3f, topY + 2.0f, 2.6f, radius * 0.62f, 1.0f);
    }

    // Draws a realistic brushed-chrome bat-handle mini toggle switch
    void drawToggleButton (juce::Graphics& g,
                           juce::ToggleButton& button,
                           bool /*shouldDrawButtonAsHighlighted*/,
                           bool /*shouldDrawButtonAsDown*/) override
    {
        const bool isUtility = button.getProperties().getWithDefault ("isUtility", false);
        if (isUtility)
        {
            const auto b = button.getLocalBounds().toFloat().reduced (1.5f);
            const bool on = button.getToggleState();
            g.setColour (on ? juce::Colour (0xFF1A462C) : juce::Colour (0xFF181A1F));
            g.fillRoundedRectangle (b, 3.0f);
            g.setColour (on ? Colors::kEmeraldCore.withAlpha (0.8f) : juce::Colour (0xFF3A3C42));
            g.drawRoundedRectangle (b, 3.0f, 1.0f);

            g.setColour (on ? Colors::kSilkscreenWhite : Colors::kSilkscreenDim);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (button.getButtonText(), b, juce::Justification::centred, false);
            return;
        }

        const auto bounds = button.getLocalBounds().toFloat();
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const bool on = button.getToggleState();

        // Hex mounting nut & washer
        const float nutR = 7.5f;
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillEllipse (cx - nutR - 1.0f, cy - nutR + 1.5f, (nutR + 1.0f) * 2.0f, (nutR + 1.0f) * 2.0f);

        juce::ColourGradient nutGrad (Colors::kChromeLight, cx - nutR, cy - nutR,
                                      Colors::kChromeDark,  cx + nutR, cy + nutR, false);
        g.setGradientFill (nutGrad);
        g.fillEllipse (cx - nutR, cy - nutR, nutR * 2.0f, nutR * 2.0f);

        g.setColour (juce::Colour (0xFF181A1E));
        g.fillEllipse (cx - nutR * 0.52f, cy - nutR * 0.52f, nutR * 1.04f, nutR * 1.04f);

        // Chrome bat-handle lever (points UP when ON, DOWN when OFF)
        const float dir = on ? -1.0f : 1.0f;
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

        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.strokePath (bat, juce::PathStrokeType (0.7f));
    }
};

} // namespace dq95ui

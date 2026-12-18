#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
// Palette Braise : bois sombre, ambre, braise
//==============================================================================
namespace Feu
{
    const juce::Colour woodDark   { 0xff1c120b };
    const juce::Colour woodMid    { 0xff2e1e12 };
    const juce::Colour woodLight  { 0xff4a301b };
    const juce::Colour panel      { 0xcc140d08 };
    const juce::Colour amber      { 0xffff9a2e };
    const juce::Colour ember      { 0xffff5a1f };
    const juce::Colour glow       { 0xffffd27a };
    const juce::Colour cream      { 0xfff3e2c4 };
    const juce::Colour creamDim   { 0xff9c876a };
    const juce::Colour ledOff     { 0xff3a2a1c };

    inline juce::Font font (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }
}

//==============================================================================
class FeuLookAndFeel : public juce::LookAndFeel_V4
{
public:
    FeuLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId,       Feu::cream);
        setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId,  Feu::amber.withAlpha (0.4f));
        setColour (juce::Label::textColourId,               Feu::cream);
        setColour (juce::ComboBox::backgroundColourId,      Feu::woodDark);
        setColour (juce::ComboBox::textColourId,            Feu::glow);
        setColour (juce::ComboBox::outlineColourId,         Feu::amber.withAlpha (0.5f));
        setColour (juce::ComboBox::arrowColourId,           Feu::amber);
        setColour (juce::PopupMenu::backgroundColourId,     Feu::woodDark);
        setColour (juce::PopupMenu::textColourId,           Feu::cream);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Feu::amber.withAlpha (0.35f));
        setColour (juce::PopupMenu::highlightedTextColourId, Feu::glow);
        setColour (juce::TextButton::buttonColourId,        Feu::woodDark);
        setColour (juce::TextButton::buttonOnColourId,      Feu::amber.darker (0.3f));
        setColour (juce::TextButton::textColourOffId,       Feu::creamDim);
        setColour (juce::TextButton::textColourOnId,        Feu::woodDark);
    }

    // Potard : corps bombe sombre + arc ambre lumineux
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        const bool enabled = s.isEnabled();
        auto bounds  = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto  c = bounds.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);
        const float arcR = radius - 3.0f;

        // piste
        juce::Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (Feu::ledOff);
        g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // arc de valeur (avec halo)
        if (enabled && pos > 0.001f)
        {
            juce::Path val;
            val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, angle, true);
            g.setColour (Feu::ember.withAlpha (0.25f));
            g.strokePath (val, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setGradientFill (juce::ColourGradient (Feu::ember, c.x - radius, c.y + radius,
                                                     Feu::glow,  c.x + radius, c.y - radius, false));
            g.strokePath (val, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // corps du bouton
        const float kr = arcR - 7.0f;
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillEllipse (c.x - kr + 1.5f, c.y - kr + 3.0f, kr * 2, kr * 2);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5b4330), c.x - kr * 0.4f, c.y - kr * 0.6f,
                                                 juce::Colour (0xff160e08), c.x + kr * 0.5f, c.y + kr, true));
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
        g.setColour (juce::Colour (0xff6e5238).withAlpha (0.8f));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.2f);

        // repere
        juce::Path ptr;
        ptr.addRoundedRectangle (-1.6f, -kr + 4.0f, 3.2f, kr * 0.45f, 1.6f);
        g.setColour (enabled ? Feu::glow : Feu::creamDim);
        g.fillPath (ptr, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    }

    // Interrupteur : LED ronde
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (3.0f);
        const float d = juce::jmin (r.getWidth(), r.getHeight());
        auto led = juce::Rectangle<float> (d, d).withCentre (r.getCentre());
        if (b.getToggleState())
        {
            g.setColour (Feu::amber.withAlpha (0.35f));
            g.fillEllipse (led.expanded (3.0f));
            g.setGradientFill (juce::ColourGradient (Feu::glow, led.getCentreX(), led.getCentreY() - 2,
                                                     Feu::ember, led.getCentreX(), led.getBottom(), true));
        }
        else
            g.setColour (over ? Feu::ledOff.brighter (0.3f) : Feu::ledOff);
        g.fillEllipse (led);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawEllipse (led, 1.0f);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<int> (w, h).toFloat().reduced (0.5f);
        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (box.findColour (juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        juce::Path arrow;
        const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour (Feu::amber);
        g.fillPath (arrow);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override        { return Feu::font (14.0f, true); }
    juce::Font getPopupMenuFont() override                         { return Feu::font (14.0f); }
    juce::Font getLabelFont (juce::Label& l) override              { return l.getFont(); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return Feu::font (12.0f, true); }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 26, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (Feu::font (12.0f));
        l->setColour (juce::Label::textColourId, Feu::creamDim);
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        return l;
    }
};

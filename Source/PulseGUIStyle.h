/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#pragma once

#include "PulseUILayout.h"
#include "PulseGUITheme.h"
#include "PulseControlSpec.h"
#include <cmath>
#include <functional>

namespace pulseui
{
class Fonts final
{
public:
    explicit Fonts (juce::Typeface::Ptr embeddedManrope) : face (std::move (embeddedManrope)) {}

    juce::Font at (float height, bool bold = false) const
    {
        jassert (face != nullptr); // Missing Manrope is an integration error.
        auto font = face != nullptr ? juce::Font (juce::FontOptions (face).withHeight (height))
                                    : juce::Font (juce::FontOptions (height));
        if (bold)
            font.setTypefaceStyle ("Bold");
        return font;
    }

    static int naturalWidth (const juce::Font& font, const juce::String& text)
    {
        return juce::jmax (1, juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, text)) + 2);
    }

    // One size for both count labels; SUBWOOFERS occupies 100 design px.
    juce::Font countLabel (float scale) const
    {
        const auto reference = at (12.0f);
        const auto width = juce::GlyphArrangement::getStringWidth (reference, "SUBWOOFERS");
        return at ((width > 0.0f ? 1200.0f / width : 12.0f) * scale);
    }

private:
    juce::Typeface::Ptr face;
};

class SquareLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    SquareLookAndFeel (const Theme& theme, const Fonts& fontSet) : fonts (fontSet)
    {
        setColour (juce::PopupMenu::backgroundColourId, theme.primary);
        setColour (juce::PopupMenu::textColourId, theme.secondary);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, theme.secondary);
        setColour (juce::PopupMenu::highlightedTextColourId, theme.primary);
    }

    juce::Font getComboBoxFont (juce::ComboBox& combo) override
    {
        return fonts.at (combo.getHeight() * 0.7f);
    }

    void setUiScale (float scale) noexcept { uiScale = scale; }
    juce::Font getPopupMenuFont() override { return fonts.at (LayoutModel::baseUiPointSize * uiScale); }

    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
    {
        g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
        g.setColour (findColour (juce::PopupMenu::textColourId).withAlpha (0.55f));
        g.drawRect (0, 0, width, height, 1);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int height) override
    {
        return fonts.at (juce::jmax (9.0f, height * 0.78f), true);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool,
                       int buttonX, int buttonY, int buttonWidth, int buttonHeight,
                       juce::ComboBox& combo) override
    {
        const juce::Rectangle<float> bounds (0.0f, 0.0f, (float) width, (float) height);
        g.setColour (combo.findColour (juce::ComboBox::backgroundColourId));
        g.fillRect (bounds);
        g.setColour (combo.findColour (juce::ComboBox::outlineColourId));
        g.drawRect (bounds, 1.0f);
        const float x = buttonX + buttonWidth * 0.5f;
        const float y = buttonY + buttonHeight * 0.5f;
        juce::Path arrow;
        arrow.startNewSubPath (x - 3.5f, y - 1.5f);
        arrow.lineTo (x + 3.5f, y - 1.5f);
        arrow.lineTo (x, y + 2.5f);
        arrow.closeSubPath();
        g.setColour (combo.findColour (juce::ComboBox::arrowColourId));
        g.fillPath (arrow);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& background, bool, bool) override
    {
        const auto bounds = button.getLocalBounds().toFloat();
        g.setColour (background);
        g.fillRect (bounds);
        if (! button.getToggleState())
        {
            g.setColour (button.findColour (juce::TextButton::textColourOffId).withAlpha (0.55f));
            g.drawRect (bounds, 1.0f);
        }
    }

private:
    const Fonts& fonts;
    float uiScale = 1.0f;
};

inline void configureKnob (juce::Slider& knob)
{
    knob.setSliderStyle (juce::Slider::Rotary);
    knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                              juce::MathConstants<float>::pi * 2.75f, false);
    knob.setColour (juce::Slider::rotarySliderFillColourId, juce::Colours::transparentBlack);
    knob.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colours::transparentBlack);
    knob.setColour (juce::Slider::thumbColourId, juce::Colours::transparentBlack);
}

inline void configureButton (juce::TextButton& button, const Theme& theme, bool toggles = false)
{
    button.setClickingTogglesState (toggles);
    button.setColour (juce::TextButton::buttonColourId, theme.primary);
    button.setColour (juce::TextButton::buttonOnColourId, theme.secondary);
    button.setColour (juce::TextButton::textColourOffId, theme.secondary);
    button.setColour (juce::TextButton::textColourOnId, theme.primary);
}

inline void configureCombo (juce::ComboBox& combo, const Theme& theme)
{
    combo.setColour (juce::ComboBox::backgroundColourId, theme.primary);
    combo.setColour (juce::ComboBox::textColourId, theme.secondary);
    combo.setColour (juce::ComboBox::outlineColourId, theme.secondary.withAlpha (0.55f));
    combo.setColour (juce::ComboBox::arrowColourId, theme.secondary);
}

inline void configureBottomLabel (juce::Label& label, const Theme& theme, const juce::Font& font)
{
    label.setColour (juce::Label::textColourId, theme.secondary);
    label.setFont (font);
    label.setJustificationType (juce::Justification::bottomLeft);
    label.setBorderSize ({});
    label.setMinimumHorizontalScale (1.0f);
}

inline void configureRoutingViewport (juce::Viewport& viewport, const Theme& theme)
{
    viewport.setScrollBarsShown (true, false);
    viewport.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, theme.secondary);
    viewport.getVerticalScrollBar().setColour (juce::ScrollBar::backgroundColourId, theme.secondary);
}

inline juce::String formatValue (const juce::Slider& knob, ValueFormat format)
{
    const auto range = knob.getMaximum() - knob.getMinimum();
    const auto normalized = range > 0.0 ? (knob.getValue() - knob.getMinimum()) / range : 0.0;
    if (format == ValueFormat::percent)
        return juce::String (juce::roundToInt (normalized * 100.0)) + "%";
    if (format == ValueFormat::decibels)
        return knob.getValue() <= -99.0 ? "-inf" : juce::String (knob.getValue(), 1) + " dB";
    return juce::String (knob.getValue(), 1);
}

inline void drawKnob (juce::Graphics& g, const juce::Slider& knob, const KnobSpec& spec,
                      const LayoutModel::Metrics& metrics, const Theme& theme,
                      const Fonts& fonts, float scale)
{
    const auto bounds = knob.getBounds();
    const float cx = (float) bounds.getCentreX(), cy = (float) bounds.getCentreY();
    const float diameter = (float) bounds.getWidth(), radius = diameter * 0.5f;
    const auto range = knob.getMaximum() - knob.getMinimum();
    const float normalized = range > 0.0
        ? (float) ((knob.getValue() - knob.getMinimum()) / range) : 0.0f;
    const float angle = juce::jmap (normalized, 1.25f * juce::MathConstants<float>::pi,
                                   2.75f * juce::MathConstants<float>::pi)
                      - juce::MathConstants<float>::halfPi;
    g.setColour (theme.secondary);
    g.fillEllipse (bounds.toFloat());
    g.setColour (theme.primary.withAlpha (0.6f));
    for (const float marker : { 1.25f, 2.75f })
    {
        const auto a = marker * juce::MathConstants<float>::pi - juce::MathConstants<float>::halfPi;
        g.drawLine (cx, cy, cx + std::cos (a) * radius, cy + std::sin (a) * radius, 2.0f * scale);
    }
    juce::Path arrow;
    arrow.startNewSubPath (cx + std::cos (angle) * radius, cy + std::sin (angle) * radius);
    arrow.lineTo (cx + std::cos (angle + 1.8f) * radius * 0.4f,
                  cy + std::sin (angle + 1.8f) * radius * 0.4f);
    arrow.lineTo (cx + std::cos (angle - 1.8f) * radius * 0.4f,
                  cy + std::sin (angle - 1.8f) * radius * 0.4f);
    arrow.closeSubPath();
    g.setColour (theme.primary);
    g.fillPath (arrow);
    const float inner = juce::jmap (normalized, diameter, diameter * 0.75f) - diameter * 0.2f;
    g.setColour (theme.secondary);
    g.fillEllipse (cx - inner * 0.5f, cy - inner * 0.5f, inner, inner);
    auto labelFont = fonts.at (metrics.knobPointSize, true);
    labelFont.setExtraKerningFactor (0.02f);
    g.setColour (theme.primary);
    g.setFont (labelFont);
    g.drawText (spec.label, bounds, juce::Justification::centred);
    g.setColour (theme.secondary);
    g.setFont (fonts.at (metrics.valuePointSize));
    g.drawText (formatValue (knob, spec.valueFormat),
                juce::Rectangle<int> (bounds.getX(), bounds.getBottom() + metrics.valueOffset,
                                       bounds.getWidth(), metrics.labelHeight), juce::Justification::centred);
}

inline void drawAsset (juce::Graphics& g, const juce::Image& image, juce::Rectangle<int> bounds)
{
    if (image.isNull()) return;
    g.saveState();
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageWithin (image, bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight(),
                       juce::RectanglePlacement::centred);
    g.restoreState();
}

inline void drawFooter (juce::Graphics& g, const LayoutModel::Geometry& layout,
                        const LayoutModel::FooterGeometry& footer,
                        const LayoutModel::Metrics& metrics, const Theme& theme,
                        const Fonts& fonts, float steamAlpha = 0.0f)
{
    drawAsset (g, theme.logo, layout.logo);
    drawAsset (g, theme.cup, footer.cup);
    g.saveState();
    g.setOpacity (juce::jlimit (0.0f, 1.0f, steamAlpha));
    drawAsset (g, theme.steam, footer.cup);
    g.restoreState();
    g.setColour (theme.secondary);
    g.setFont (fonts.at (metrics.valuePointSize));
    g.drawText (theme.versionText, footer.version, juce::Justification::centredRight, false);
    g.setFont (fonts.at (metrics.donationPointSize, true));
    g.drawText (theme.donationText, footer.donationText, juce::Justification::centredLeft, false);
    g.setColour (theme.secondary.withAlpha (0.9f));
    g.setFont (fonts.at (metrics.websitePointSize));
    g.drawText (theme.websiteText, footer.website, juce::Justification::centredLeft, false);
}

class LinkHitTarget final : public juce::Component
{
public:
    std::function<void()> onClick;
    void paint (juce::Graphics&) override {}
    void mouseUp (const juce::MouseEvent& event) override
    {
        if (event.mouseWasClicked() && onClick != nullptr) onClick();
    }
};
} // namespace pulseui

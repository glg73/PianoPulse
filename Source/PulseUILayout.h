/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#pragma once

#include <JuceHeader.h>

// Common geometry for future plug-ins. Reference: CineWind 1.0.0, 2026-11-24.
// Product labels, parameter bindings and audio behaviour stay outside this file.
namespace pulseui
{
struct LayoutModel final
{
    static constexpr int baseWidth  = 810;
    static constexpr int baseHeight = 670;
    static constexpr float minimumScale = 0.6f;
    static constexpr float maximumScale = 2.0f;
    static constexpr float baseUiPointSize    = 20.0f;
    static constexpr float baseValuePointSize = 14.0f;
    static constexpr float baseKnobPointSize  = 30.0f;
    static constexpr float baseDonationPointSize = 22.0f;
    static constexpr float baseWebsitePointSize = 18.0f;
    static constexpr float baseRoutingPointSize = 18.0f;

    struct Metrics
    {
        int margin, gap, knob, labelHeight, comboHeight, thumbnailHeight;
        int zoomHeight, resetWidth, zoomLabelWidth;
        int donationWidth, donationIconWidth, donationTextGap, donationTextWidth;
        int leftComboWidth, rightComboWidth, bottomGap;
        int verticalLift, secondRowLift, valueOffset, logoSpacing;
        int comboBorderCorrection, comboVisualLift;
        float uiPointSize, valuePointSize, knobPointSize, donationPointSize;
        float websitePointSize, routingPointSize;
    };

    struct FooterGeometry
    {
        juce::Rectangle<int> pageButton, version, cup, donationText, donationHit, website;
    };

    // Optional main-page routing profile. Rectangles use editor coordinates.
    struct RoutingGeometry
    {
        juce::Rectangle<int> firstCountRow, secondCountRow, start, stop, viewport;
        juce::Rectangle<int> layerButtons[3];
        int nameWidth = 0, outputOffset = 0, outputWidth = 0, rowHeight = 0, rowGap = 0;
    };

    struct Geometry
    {
        juce::Rectangle<int> thumbnail;
        juce::Rectangle<int> zoomLabel;
        juce::Rectangle<int> zoomSlider;
        juce::Rectangle<int> logo;
        juce::Rectangle<int> donation;
        juce::Rectangle<int> tuning;
        juce::Rectangle<int> impulse;
        juce::Rectangle<int> reset;
        int donationIconAndGap = 0;
        int donationTextWidth = 0;
    };

    static float scaleFor (int width, int height) noexcept
    {
        const float sx = width  > 0 ? width  / (float) baseWidth  : 1.0f;
        const float sy = height > 0 ? height / (float) baseHeight : 1.0f;
        return juce::jlimit (minimumScale, maximumScale, juce::jmin (sx, sy));
    }

    static Metrics metrics (float scale) noexcept
    {
        const auto px = [scale] (float value) { return juce::roundToInt (value * scale); };
        Metrics m {};
        m.margin = px (30.0f);             m.gap = px (30.0f);
        m.knob = px (100.0f);              m.labelHeight = px (20.0f);
        m.comboHeight = px (20.0f);        m.thumbnailHeight = px (300.0f);
        m.zoomHeight = px (18.0f);         m.resetWidth = px (60.0f);
        m.zoomLabelWidth = px (60.0f);     m.donationWidth = px (360.0f);
        m.donationIconWidth = px (44.0f);  m.donationTextGap = px (6.0f);
        m.donationTextWidth = juce::jmax (0, m.donationWidth - m.donationIconWidth - m.donationTextGap);
        m.leftComboWidth = px (120.0f);    m.rightComboWidth = px (125.0f);
        m.bottomGap = px (30.0f);          m.verticalLift = px (10.0f);
        m.secondRowLift = px (10.0f);      m.valueOffset = px (2.0f);
        m.logoSpacing = px (30.0f);        m.comboBorderCorrection = juce::jmax (1, px (1.0f));
        m.comboVisualLift = px (5.0f);
        m.uiPointSize = baseUiPointSize * scale;
        m.valuePointSize = baseValuePointSize * scale;
        m.knobPointSize = baseKnobPointSize * scale;
        m.donationPointSize = baseDonationPointSize * scale;
        m.websitePointSize = baseWebsitePointSize * scale;
        m.routingPointSize = baseRoutingPointSize * scale;
        return m;
    }

    static int columnX (const Metrics& m, int column) noexcept
    {
        return m.margin + column * (m.knob + m.gap);
    }

    static int firstRowTop (const Metrics& m) noexcept
    {
        return m.margin + m.thumbnailHeight + m.gap / 2 + m.zoomHeight + m.gap - m.verticalLift;
    }

    static int secondRowTop (const Metrics& m) noexcept
    {
        return m.margin + m.thumbnailHeight + m.gap / 2 + m.zoomHeight + m.gap
             + m.knob + m.labelHeight + m.gap - m.secondRowLift - m.verticalLift;
    }

    static juce::Rectangle<int> knobSlot (const Metrics& m, int row, int column) noexcept
    {
        return { columnX (m, column), row == 0 ? firstRowTop (m) : secondRowTop (m), m.knob, m.knob };
    }

    static juce::Rectangle<int> valueSlot (const Metrics& m, int row, int column) noexcept
    {
        const auto knob = knobSlot (m, row, column);
        return { knob.getX(), knob.getBottom() + m.valueOffset, m.knob, m.labelHeight };
    }

    static Geometry geometry (int width, int height, const Metrics& m,
                              int donationHeight) noexcept
    {
        juce::ignoreUnused (height);
        Geometry g {};
        const int contentWidth = width - 2 * m.margin;
        const int zoomY = m.margin + m.thumbnailHeight + m.gap / 2;
        g.thumbnail = { m.margin, m.margin, contentWidth, m.thumbnailHeight };
        g.zoomLabel = { m.margin, zoomY, m.zoomLabelWidth, m.zoomHeight };
        g.zoomSlider = { m.margin + m.zoomLabelWidth, zoomY,
                         contentWidth - m.zoomLabelWidth, m.zoomHeight };

        const int logoX = juce::jlimit (m.margin, width - m.margin - m.knob,
                                        columnX (m, 4) + m.knob + m.logoSpacing);
        g.logo = { logoX, firstRowTop (m), m.knob, m.knob };

        g.donationIconAndGap = m.donationIconWidth + m.donationTextGap;
        const int donationX = columnX (m, 3);
        const int donationRight = juce::jmin (g.logo.getRight(), width - m.margin);
        g.donationTextWidth = juce::jmax (1, donationRight - donationX - g.donationIconAndGap);
        const int donationY = secondRowTop (m) + m.knob / 2 - donationHeight / 2;
        g.donation = { donationX, donationY,
                       g.donationIconAndGap + g.donationTextWidth, donationHeight };

        const int valueBottom = valueSlot (m, 1, 0).getBottom();
        const int controlsY = valueBottom - m.comboHeight - m.comboBorderCorrection;
        const int tuningCenter = columnX (m, 3) + m.knob / 2;
        const int impulseCenter = columnX (m, 4) + m.knob / 2;
        g.tuning = { tuningCenter - m.leftComboWidth / 2,
                     controlsY - m.comboVisualLift, m.leftComboWidth, m.comboHeight };
        g.impulse = { impulseCenter - m.rightComboWidth / 2,
                      controlsY - m.comboVisualLift, m.rightComboWidth, m.comboHeight };
        const int minimumResetX = juce::jmax (m.margin,
                                              g.impulse.getRight() + m.gap);
        const int resetX = juce::jmax (minimumResetX, g.logo.getRight() - m.resetWidth);
        g.reset = { resetX, controlsY, m.resetWidth, m.comboHeight };
        return g;
    }

    static juce::Rectangle<int> pageButtonSlot (int width, int height, const Metrics& m) noexcept
    {
        return { width - m.margin - m.knob, height - m.margin - m.comboHeight,
                 m.knob, m.comboHeight };
    }

    // Measure text with the embedded font before calling; no fitted/squeezed text.
    static FooterGeometry footer (int width, int height, const Metrics& m,
                                  const Geometry& g, int donationTextWidth,
                                  int websiteTextWidth, float scale) noexcept
    {
        FooterGeometry f {};
        f.pageButton = pageButtonSlot (width, height, m);
        f.version = { g.logo.getX(), g.logo.getBottom() + m.valueOffset,
                      g.logo.getWidth(), m.labelHeight };
        f.cup = { g.donation.getX(), g.donation.getY(), m.donationIconWidth, m.donationIconWidth };
        const int textWidth = juce::jmax (1, donationTextWidth);
        const int textX = juce::jmax (g.donation.getX() + g.donationIconAndGap,
                                     g.logo.getRight() - textWidth);
        f.donationText = { textX, g.donation.getY(), textWidth, g.donation.getHeight() };
        f.donationHit = g.donation.getUnion (f.donationText);
        const int websiteHeight = juce::jmax (1, juce::roundToInt (22.0f * scale));
        f.website = { g.donation.getX(), juce::jmax (0, f.pageButton.getBottom() - websiteHeight),
                      juce::jmax (1, websiteTextWidth), websiteHeight };
        return f;
    }

    static RoutingGeometry routing (int width, int height, const Metrics& m, float scale) noexcept
    {
        RoutingGeometry r {};
        const int top = firstRowTop (m);
        const int countX = columnX (m, 3);
        const int buttonY = top + m.knob - m.comboHeight;
        const int rowGap = juce::roundToInt (2.0f * scale);
        r.firstCountRow = { countX, top, 2 * m.knob + m.gap, m.comboHeight };
        r.secondCountRow = r.firstCountRow.translated (0, m.comboHeight + rowGap);
        r.start = { countX, buttonY, m.knob, m.comboHeight };
        r.stop = { columnX (m, 4), buttonY, m.knob, m.comboHeight };
        // The reference uses a fixed 4 logical px gap after the value label.
        const int layerY = valueSlot (m, 0, 0).getBottom() + 4;
        for (int column = 0; column < 3; ++column)
            r.layerButtons[column] = { columnX (m, column), layerY, m.knob, m.comboHeight };
        const int viewportY = layerY + juce::roundToInt (30.0f * scale) + m.comboHeight;
        r.viewport = { m.margin, viewportY,
                       juce::jmax (0, juce::jmin (width - 2 * m.margin, 3 * m.knob + 2 * m.gap)),
                       juce::jmax (0, height - m.margin - viewportY) };
        r.nameWidth = juce::roundToInt (72.0f * scale);
        r.outputOffset = m.knob + m.gap; // Same rounded grid edge as the second knob.
        r.outputWidth = juce::roundToInt (180.0f * scale);
        r.rowHeight = m.comboHeight;
        r.rowGap = rowGap;
        return r;
    }

    static juce::Rectangle<int> countComboSlot (juce::Rectangle<int> row, const Metrics& m) noexcept
    {
        return { row.getX() + m.knob + m.gap, row.getY(), m.knob, row.getHeight() };
    }

    static juce::Rectangle<int> countLabelSlot (juce::Rectangle<int> row, const Metrics& m,
                                              float fontHeight) noexcept
    {
        const int height = juce::jlimit (1, row.getHeight(), juce::roundToInt (fontHeight));
        return { row.getX(), row.getBottom() - height, m.knob, height };
    }

    static juce::Rectangle<int> routingNameSlot (const RoutingGeometry& r, int y,
                                               float fontHeight) noexcept
    {
        const int lift = juce::jmax (0, juce::roundToInt ((fontHeight - r.rowHeight * 0.7f) * 0.5f));
        return { 0, y - lift, r.nameWidth, r.rowHeight };
    }

    static juce::Rectangle<int> routingOutputSlot (const RoutingGeometry& r, int y) noexcept
    {
        return { r.outputOffset, y, r.outputWidth, r.rowHeight };
    }
};
} // namespace pulseui

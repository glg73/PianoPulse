/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#pragma once

#include <JuceHeader.h>
#include <utility>

namespace pulseui
{
struct Theme final
{
    juce::Colour primary { 0xff8a3b4a };   // COLOR1, CineWind reference.
    juce::Colour secondary { 0xffd8d2cb }; // COLOR2, CineWind reference.
    juce::String productName;
    juce::String versionText { "VER. 1.0.1" };
    juce::String donationText { "click here and buy me a cappuccino! :)" };
    juce::String donationUrl { "https://www.paypal.com/ncp/payment/6MXKL776A3N6U" };
    juce::String websiteText { "gianluigiantonelli.eu" };
    juce::String websiteUrl { "https://gianluigiantonelli.eu" };
    juce::Typeface::Ptr manropeTypeface;
    juce::Image logo, icon, cup, steam;
};

inline Theme makePulseTheme (juce::Colour primary,
                             juce::Colour secondary,
                             juce::String productName,
                             juce::String donationText = {})
{
    Theme theme;
    theme.primary = primary;
    theme.secondary = secondary;
    theme.productName = std::move (productName);
    if (donationText.isNotEmpty())
        theme.donationText = std::move (donationText);
    return theme;
}

// Load once during editor construction, from the unchanged supplied resources.
inline void setManropeResource (Theme& theme, const void* data, size_t size)
{
    jassert (data != nullptr && size > 0);
    theme.manropeTypeface = juce::Typeface::createSystemTypefaceFor (data, size);
}
} // namespace pulseui

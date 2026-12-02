/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#pragma once

#include <JuceHeader.h>

namespace pulseui
{
enum class ValueFormat { plain, percent, decibels };

struct KnobSpec final
{
    const char* parameterId = "";
    const char* label = "";
    int row = 0;
    int column = 0;
    int page = 0;
    ValueFormat valueFormat = ValueFormat::plain;
};

struct ComboSpec final
{
    const char* parameterId = "";
    const char* label = "";
    enum class Slot
    {
        tuning,
        impulse,
        custom
    };

    Slot slot = Slot::custom;
};

struct ButtonSpec final
{
    const char* commandId = "";
    const char* text = "";
    bool togglesState = false;
};
} // namespace pulseui


/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

/*
=====================================================
 
 This file contains the basic framework code for PianoPulse.
 
=====================================================
 */

#pragma once

#include <JuceHeader.h>
#include "PianoPulseProcessor.h"
#include "PianoPulsePresets.h"
#include "PulseUILayout.h"
#include "PulseGUIStyle.h"

using namespace juce;

inline Colour getUIColourIfAvailable (LookAndFeel_V4::ColourScheme::UIColour uiColour, Colour fallback = Colour (0xff4d4d4d)) noexcept
{
    if (auto* v4 = dynamic_cast<LookAndFeel_V4*> (&LookAndFeel::getDefaultLookAndFeel()))
        return v4->getCurrentColourScheme().getUIColour (uiColour);
    
    return fallback;
}

// Definizione della classe TransparentKnob
class TransparentKnob : public juce::Slider
{
public:
    TransparentKnob()
    {
        setSliderStyle(juce::Slider::Rotary);
        
        // Imposta i colori su trasparente per rimuovere il punto di riferimento
        setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0x00000000));
        setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0x00000000));
    }

    void paint(juce::Graphics& g) override
    {
        // Override senza chiamare il metodo paint della classe base per evitare la grafica predefinita.
    }
};

class DonationComponent;
class LogoComponent;

class DemoThumbnailComp  : public Component,
public ChangeListener,
public FileDragAndDropTarget,
public ChangeBroadcaster,
private ScrollBar::Listener,
private Timer
{
public:
    DemoThumbnailComp (AudioFormatManager& formatManager,
                       Slider& slider,
                       AudioTransportSource& source);
    
    ~DemoThumbnailComp() override;
    
    void clearThumbnail();
    void setCursorPosition (double seconds);
    
    void setURL (const URL& url);
    const URL& getCurrentURL() const noexcept { return currentURL; }
    
    URL getLastDroppedFile() const noexcept;
    
    void setZoomFactor (double amount);
    
    void setRange (Range<double> newRange);
    
    void setFollowsTransport (bool shouldFollow);
    
    // Durata della finestra selezionata (visual) in secondi
    void setWindowDurationSec (double seconds);

    std::function<void(double /*secondsPos*/, double /*totalLength*/)> onCursorChanged;
    
    void paint (Graphics& g) override;
    
    void resized() override;
    
    void changeListenerCallback (ChangeBroadcaster*) override;
    
    bool isInterestedInFileDrag (const StringArray& /*files*/) override;
    
    void filesDropped (const StringArray& files, int /*x*/, int /*y*/) override;
    
    void mouseDown (const MouseEvent& e) override;
    
    void mouseDrag (const MouseEvent& e) override;
    
    void mouseUp (const MouseEvent&) override;
    
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& wheel) override;

    // Durata totale del file mostrato (s)
    double getTotalLengthSeconds() const { return thumbnail.getTotalLength(); }


private:
    std::unique_ptr<juce::Slider> knobLP, knobHP, knobD, knobP, knobV;
    
    AudioTransportSource& transportSource;
    Slider& zoomSlider;
    ScrollBar scrollbar  { false };
    
    AudioThumbnailCache thumbnailCache  { 5 };
    AudioThumbnail thumbnail;
    Range<double> visibleRange;
    bool isFollowingTransport = false;
    URL lastFileDropped;
    URL currentURL;
    
    
    float timeToX (const double time) const;
    
    double xToTime (const float x) const;
    
    bool canMoveTransport() const noexcept;
    
    void scrollBarMoved (ScrollBar* scrollBarThatHasMoved, double newRangeStart) override;
    
    void timerCallback() override;
    
    void updateCursorPosition();
    
    // Lunghezza della banda che evidenzia i campioni interessati (in secondi)
    double windowDurationSec { 0.008 }; // default ~8ms
    double cursorSec { 0.0 };
    
};

// Slider con area di interazione ridotta in altezza per evitare interferenze coi knob
class NarrowHitSlider : public juce::Slider
{
public:
    using juce::Slider::Slider;
    bool hitTest (int x, int y) override
    {
        const int hitHeight = 14; // altezza cliccabile
        auto b = getLocalBounds();
        auto top = b.getCentreY() - hitHeight / 2;
        juce::Rectangle<int> hitArea { b.getX(), top, b.getWidth(), hitHeight };
        return hitArea.contains (x, y);
    }
};

// LookAndFeel per spostare il disegno dello slider di mezzo pixel in alto
class ZoomSliderLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           const juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        g.saveState();
        g.addTransform(juce::AffineTransform::translation(0.0f, -0.5f));
        juce::LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, s);
        g.restoreState();
    }
};

class ScaledComboBoxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void setFontHeight(float h) { fontHeight = h; }

    juce::Font getComboBoxFont(juce::ComboBox&) override
    {
        return juce::Font(juce::FontOptions("Default", fontHeight, juce::Font::plain));
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox& box) override
    {
        juce::ignoreUnused(isButtonDown, buttonX, buttonY, buttonW, buttonH);
        juce::Rectangle<float> bounds { 0.0f, 0.0f, (float) width, (float) height };
        const auto corner = box.findParentComponentOfClass<juce::ChoicePropertyComponent>() != nullptr ? 0.0f : 3.0f;

        g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle(bounds, corner);

        g.setColour(box.findColour(juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle(bounds.reduced(0.5f), corner, 1.0f);

        const float scale = fontHeight > 0.0f ? (fontHeight / 12.0f) : 1.0f;
        const float arrowScale = scale * 0.5f;
        const int arrowPadding = juce::jmax(0, juce::roundToInt(10.0f * arrowScale));
        const int arrowWidth = juce::jmax(4, juce::roundToInt(20.0f * arrowScale));
        const int arrowX = juce::jmax(0, width - (arrowWidth + arrowPadding));
        juce::Rectangle<int> arrowZone { arrowX, 0, juce::jmin(arrowWidth, width - arrowX), height };

        const float edgeInset = juce::jlimit(1.0f, (float) arrowZone.getWidth() * 0.4f, 3.0f * arrowScale);
        const float vertOffset = juce::jlimit(1.0f, (float) arrowZone.getHeight() * 0.25f, 2.0f * arrowScale);
        juce::Path arrow;
        arrow.startNewSubPath((float) arrowZone.getX() + edgeInset,
                              (float) arrowZone.getCentreY() - vertOffset);
        arrow.lineTo((float) arrowZone.getCentreX(),
                     (float) arrowZone.getCentreY() + juce::jmax(vertOffset, 1.0f));
        arrow.lineTo((float) arrowZone.getRight() - edgeInset,
                     (float) arrowZone.getCentreY() - vertOffset);

        const auto arrowAlpha = box.isEnabled() ? 0.9f : 0.2f;
        g.setColour(box.findColour(juce::ComboBox::arrowColourId).withAlpha(arrowAlpha));
        g.strokePath(arrow, juce::PathStrokeType(juce::jmax(1.0f, 2.0f * arrowScale)));
    }

    // Testo pienamente centrato verticalmente dentro il box
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        const int pad = 4;
        label.setBounds(pad, 0, box.getWidth() - 2*pad, box.getHeight());
        label.setFont(getComboBoxFont(box));
    }

private:
    float fontHeight { 12.0f };
};
// Removed unused custom LookAndFeel

class PianoPulseAudioProcessorEditor : public juce::AudioProcessorEditor,
                                       private juce::FileBrowserListener,
                                       private juce::ChangeListener,
                                       public juce::Timer,
                                       public juce::Slider::Listener,
                                       public juce::FileDragAndDropTarget
{
public:
    PianoPulseAudioProcessorEditor(PianoPulseAudioProcessor& p);
    ~PianoPulseAudioProcessorEditor() override;
    
    void filesDropped(const juce::StringArray& files, int x, int y) override;
    void debugLoadedFile(const juce::File& file);
    void paint(Graphics& g) override;
    void resized() override;
    void timerCallback() override;
    void sliderValueChanged(juce::Slider* slider) override;
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void drawPianoKnob(juce::Graphics& g, juce::Slider& knob,
                       const juce::String& label, const juce::String& value);

private:
    static constexpr int baseW = pulseui::LayoutModel::baseWidth;
    static constexpr int baseH = pulseui::LayoutModel::baseHeight;
    static constexpr float baseUiPt = pulseui::LayoutModel::baseUiPointSize;
    static constexpr float baseValPt = pulseui::LayoutModel::baseValuePointSize;
    static constexpr float baseKnobPt = pulseui::LayoutModel::baseKnobPointSize;

    float uiScale = 1.0f;

    using Metrics = pulseui::LayoutModel::Metrics;
    Metrics m() const;
    void updateUIScaleFromSize();

    // removed unused labels/buttons
    

    // removed custom LookAndFeel
    std::unique_ptr<juce::Label> labelLP, labelHP, labelD, labelP, labelV;
    std::unique_ptr<juce::Label> labelIR, labelIS, labelMS;
    std::unique_ptr<juce::Label> stereoState; // shows "mono" / "stereo" near MS

    // Dichiarazione dei knob trasparenti
    std::unique_ptr<TransparentKnob> knobLP, knobHP, knobD, knobP, knobV;
    std::unique_ptr<TransparentKnob> knobIR, knobIS, knobMS; // second row

    // Attachments APVTS
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attLP, attHP, attD, attP, attV;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attIR, attIS, attMS;
    
    pulseui::Theme theme;
    pulseui::Fonts fonts;
    pulseui::SquareLookAndFeel squareLookAndFeel;

    PianoPulseAudioProcessor& audioProcessor;
    
    // removed directory list
    Label explanation { {}, "Drag an audio impulse and create your new piano sound!" };
    
    // no knob images needed

    // removed unused angle and center helpers
    
    /*
     find the code that configures this
     */
//    AudioTransportSource& transportSource;
//    std::unique_ptr<AudioFormatReaderSource> currentAudioFileSource;
    
    std::unique_ptr<DemoThumbnailComp> thumbnail;
    Label zoomLabel                     { {}, "zoom:" };
    NarrowHitSlider zoomSlider          { Slider::LinearHorizontal, Slider::NoTextBox };
    ZoomSliderLookAndFeel zoomLookAndFeel;
    juce::TextButton resetButton        { "RESET" };
    juce::TextButton pageButton;
    juce::ComboBox presetBox;
    juce::TextButton savePresetButton { "SAVE" };
    pulseui::LinkHitTarget donationTarget, websiteTarget;
    pulseui::LayoutModel::Geometry layout;
    pulseui::LayoutModel::FooterGeometry footer;

    // Tuning UI
    juce::ComboBox tuningBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attTuning;
    // IR selection UI
    juce::ComboBox irTypeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attIRSel;
    bool showingPianoPage { true };
    
    ReferencedTransportSourceData::Ptr activeSource;
    bool resetCursorOnNextSource { false };
    void loadDroppedFile (const juce::File& file);
    
    //=====================================================
    void startOrStop();
    
    void updateFollowTransportState();
    
    
    void selectionChanged() override;
    
    void fileClicked (const File&, const MouseEvent&) override;
    void fileDoubleClicked (const File&) override;
    void browserRootChanged (const File&) override;
    
    void changeListenerCallback (ChangeBroadcaster* source) override;
    float smokeAlpha { 0.0f }; // current smoke image opacity 0..1
    const float smokeReleaseMs { 500.0f }; // 500 ms fade to -60 dB after last MIDI note-off
    juce::int64 lastTimerMs { 0 };

    // Aggiorna il valore del knob in base al testo inserito nella label
    void updateKnobFromLabel(juce::Label* changedLabel);
    void updatePageVisibility();
    void setPage(bool pianoPage);
    void refreshPresetList();
    void loadSelectedPreset();
    void saveCurrentPreset();
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoPulseAudioProcessorEditor)
    
};

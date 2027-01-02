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

#include "PianoPulseProcessor.h"
#include "PianoPulseEditor.h"
#include "BinaryData.h"
#include <cmath>

namespace BinaryData
{
    // Alias per garantire la presenza del nome richiesto dall'interfaccia
    static const char* const cappuccino_png      = buy_me_a_cappuccino_2_png;
    static const int         cappuccino_pngSize  = buy_me_a_cappuccino_2_pngSize;
    static const char* const cappuccino2_png     = buy_me_a_cappuccino_png;
    static const int         cappuccino2_pngSize = buy_me_a_cappuccino_pngSize;
}

// Typography constants for AmbiWind-style knobs
static constexpr float kKnobLabelKerning    = 0.02f; // slight spacing for readability
static constexpr float kValueLabelKerning   = 0.00f; // keep values compact

// COLOR1 = 0xFF927664; Pantone 5483 C
// COLOR2 = 0xFF3d2515; Pantone Warm Grey 1 C

const int COLOR1 = 0xFF6A8F94;
const int COLOR2 = 0xFFD8D2CB;

static pulseui::Theme makePianoPulseTheme()
{
    auto productTheme = pulseui::makePulseTheme(juce::Colour(COLOR1),
                                                 juce::Colour(COLOR2),
                                                 "PianoPulse");
    pulseui::setManropeResource(productTheme,
                                BinaryData::ManropeVariable_ttf,
                                BinaryData::ManropeVariable_ttfSize);
    productTheme.logo = juce::ImageCache::getFromMemory(BinaryData::PianoPulse_logo_png,
                                                        BinaryData::PianoPulse_logo_pngSize);
    productTheme.cup = juce::ImageCache::getFromMemory(BinaryData::cappuccino_png,
                                                       BinaryData::cappuccino_pngSize);
    productTheme.steam = juce::ImageCache::getFromMemory(BinaryData::cappuccino2_png,
                                                         BinaryData::cappuccino2_pngSize);
    productTheme.versionText = "VER. 1.0.1";
    return productTheme;
}

class DonationComponent : public juce::Component
{
public:
    DonationComponent()
    {
        setInterceptsMouseClicks(true, false);
    }

    void setLayout(int iconTotalW, int gap, int textW, float textPt)
    {
        iconW = juce::jmax(0, iconTotalW);
        textGap = juce::jmax(0, gap);
        labelW = juce::jmax(0, textW);
        layoutLabelW = labelW;
        fontPt = juce::jmax(6.0f, textPt);
        repaint();
    }

    void setSmokeAlpha(float alpha)
    {
        const float nextAlpha = juce::jlimit(0.0f, 1.0f, alpha);
        if (juce::roundToInt(nextAlpha * 255.0f) != juce::roundToInt(smokeAlpha * 255.0f))
        {
            smokeAlpha = nextAlpha;
            repaint();
        }
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds();
        if (bounds.isEmpty())
            return;

        const int h = bounds.getHeight();
        const juce::Image cup1 = juce::ImageCache::getFromMemory(BinaryData::cappuccino_png,
                                                                 BinaryData::cappuccino_pngSize);
        const juce::Image cup2 = juce::ImageCache::getFromMemory(BinaryData::cappuccino2_png,
                                                                 BinaryData::cappuccino2_pngSize);
        const int iconWidth = juce::jmax(1, iconW);
        const juce::Rectangle<int> iconArea { 0, 0, iconWidth, h };
        if (!iconArea.isEmpty())
        {
            const juce::Image* baseImg = !cup1.isNull() ? &cup1 : (!cup2.isNull() ? &cup2 : nullptr);
            if (baseImg != nullptr)
            {
                const float srcW = (float) baseImg->getWidth();
                const float srcH = (float) baseImg->getHeight();
                const float scale = (float) iconWidth / juce::jmax(1.0f, srcW);
                const int drawW   = iconWidth;
                const int drawH   = juce::jmax(1, (int) std::round(srcH * scale));
                const int dx = iconArea.getX();
                const int dy = iconArea.getY() + (h - drawH) / 2;

                auto drawCup = [&](const juce::Image& img, float opacity)
                {
                    if (img.isNull())
                        return;
                    g.saveState();
                    g.reduceClipRegion(iconArea);
                    g.setOpacity(opacity);
                    g.drawImage(img, dx, dy, drawW, drawH, 0, 0, img.getWidth(), img.getHeight(), false);
                    g.restoreState();
                };

                drawCup(cup1, 1.0f);
                drawCup(cup2, smokeAlpha);
                g.setOpacity(1.0f);
            }
        }

        juce::Rectangle<int> textArea { iconWidth + textGap, 0, juce::jmax(1, bounds.getWidth() - (iconWidth + textGap)), h };

        const juce::String donateText = "click here and buy me a cappuccino! :)";
        juce::Font font { juce::FontOptions("Default", fontPt, juce::Font::plain) };

        auto adaptFontForBounds = [&](juce::Font baseFont, const juce::String& text, juce::Rectangle<int> area)
        {
            if (area.getWidth() <= 0 || area.getHeight() <= 0)
                return baseFont;

            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText(baseFont, text, 0.0f, 0.0f);
            auto gBounds = glyphs.getBoundingBox(0, glyphs.getNumGlyphs(), true);
            if (gBounds.getWidth() > 0.0f)
            {
                const float scale = (float) area.getWidth() / gBounds.getWidth();
                const float maxScale = (float) area.getHeight() / baseFont.getHeight();
                const float appliedScale = juce::jmin(scale, maxScale);
                if (appliedScale > 0.0f && appliedScale < 1.0f)
                {
                    const float newHeight = juce::jlimit(8.0f, 64.0f, baseFont.getHeight() * appliedScale);
                    return juce::Font(baseFont).withHeight(newHeight);
                }
            }
            return baseFont;
        };

        font = adaptFontForBounds(font, donateText, textArea);

        g.setColour(juce::Colour(COLOR2));
        g.setFont(font);
        g.drawText(donateText, textArea, juce::Justification::centredRight, false);
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        juce::URL("https://www.paypal.com/donate?business=gianluigi.antonelli.73@gmail.com&currency_code=EUR").launchInDefaultBrowser();
    }

private:
    int iconW { 0 };   // 30 * s
    int textGap { 0 }; // 6 * s
    int labelW { 0 };  // 324 * s
    int layoutLabelW { 0 };
    float fontPt { 18.0f };
    float smokeAlpha { 0.0f };
};

class LogoComponent : public juce::Component
{
public:
    explicit LogoComponent(const juce::Image& img) : image(img) {}

    void setImage(const juce::Image& img)
    {
        image = img;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        if (image.isNull())
            return;

        g.drawImage(image, getLocalBounds().toFloat());
    }

private:
    juce::Image image;
};

DemoThumbnailComp::DemoThumbnailComp (AudioFormatManager& formatManager,
                                      Slider& slider,
                                      AudioTransportSource& source)
: transportSource (source),
zoomSlider (slider),
thumbnail (1024, formatManager, thumbnailCache)
{
    thumbnail.addChangeListener (this);

    addAndMakeVisible (scrollbar);
    scrollbar.setRangeLimits (visibleRange);
    scrollbar.setAutoHide (false);

    // Imposta i colori della scrollbar
    // Imposta i colori della scrollbar
    scrollbar.setColour(ScrollBar::thumbColourId, juce::Colour(COLOR1)); // Colore del cursore
    scrollbar.setColour(ScrollBar::backgroundColourId, juce::Colour(COLOR1)); // Colore di sfondo

    scrollbar.addListener (this);

    // Non usiamo più la linea bianca: sostituita da una banda sfumata
}

void PianoPulseAudioProcessorEditor::updateUIScaleFromSize()
{
    uiScale = pulseui::LayoutModel::scaleFor (getWidth(), getHeight());
}

PianoPulseAudioProcessorEditor::Metrics PianoPulseAudioProcessorEditor::m() const
{
    auto t = pulseui::LayoutModel::metrics (uiScale);
#if JUCE_DEBUG
    DBG("donationIconWidth=" << t.donationIconWidth << " gap=" << t.donationTextGap);
#endif
    return t;
}

DemoThumbnailComp::~DemoThumbnailComp()
{
    stopTimer();
    onCursorChanged = {};
    scrollbar.removeListener (this);
    thumbnail.removeChangeListener (this);
}

void DemoThumbnailComp::setURL (const URL& url)
{
    InputSource* inputSource = nullptr;

#if ! JUCE_IOS
    if (url.isLocalFile())
    {
        inputSource = new FileInputSource (url.getLocalFile());
    }
    else
#endif
    {
        if (inputSource == nullptr)
            inputSource = new URLInputSource (url);
    }

    if (inputSource != nullptr)
    {
        thumbnail.setSource (inputSource);
        currentURL = url;
        cursorSec = 0.0;

        Range<double> newRange (0.0, thumbnail.getTotalLength());
        scrollbar.setRangeLimits (newRange);
        setRange (newRange);

        startTimerHz (40);
    }
}

URL DemoThumbnailComp::getLastDroppedFile() const noexcept { return lastFileDropped; }

void DemoThumbnailComp::setZoomFactor (double amount)
{
    if (thumbnail.getTotalLength() > 0)
    {
        const double total    = thumbnail.getTotalLength();
        const double newScale = juce::jmax (0.001, total * (1.0 - juce::jlimit (0.0, 0.995, amount)));
        // Come ArcoPulse: centra la finestra sul cursore (bordo sinistro della banda al centro)
        const double pos   = cursorSec;
        const double start = juce::jlimit(0.0, juce::jmax(0.0, total - newScale), pos - newScale * 0.5);
        setRange ({ start, start + newScale });
    }
}

void DemoThumbnailComp::setRange (Range<double> newRange)
{
    visibleRange = newRange;
    scrollbar.setCurrentRange (visibleRange);
    updateCursorPosition();
    repaint();
}

void DemoThumbnailComp::setFollowsTransport (bool shouldFollow)
{
    isFollowingTransport = shouldFollow;
}

void DemoThumbnailComp::paint (Graphics& g)
{
    g.fillAll(juce::Colour::fromRGB((COLOR2 >> 16) & 0xFF, (COLOR2 >> 8) & 0xFF, COLOR2 & 0xFF));
    g.setColour(juce::Colour::fromRGB((COLOR1 >> 16) & 0xFF, (COLOR1 >> 8) & 0xFF, COLOR1 & 0xFF));

    if (thumbnail.getTotalLength() > 0.0)
    {
        auto thumbArea = getLocalBounds();

        thumbArea.removeFromBottom (scrollbar.getHeight() + 4);
        // Disegna la forma d'onda
        thumbnail.drawChannels (g, thumbArea.reduced (0),
                                visibleRange.getStart(), visibleRange.getEnd(), 1.0f);

        // Disegna la banda sfumata che abbraccia (da sinistra verso destra) i campioni interessati
        const double totalLen = thumbnail.getTotalLength();
        const double posSec   = cursorSec;
        if (totalLen > 0.0 && windowDurationSec > 0.0)
        {
            const double startT = juce::jlimit(0.0, totalLen, posSec);
            const double endT   = juce::jlimit(0.0, totalLen, startT + windowDurationSec);
            const float x0 = timeToX((float) startT);
            const float x1 = timeToX((float) endT);
            const float w  = juce::jmax(1.0f, x1 - x0);
            const auto bandArea = juce::Rectangle<float>(x0, (float) thumbArea.getY(), w, (float) thumbArea.getHeight());

            juce::Colour left  = juce::Colour(COLOR1).withAlpha(0.30f);
            juce::Colour right = juce::Colour(COLOR1).withAlpha(0.0f);
            juce::ColourGradient grad(left, bandArea.getX(), bandArea.getCentreY(),
                                      right, bandArea.getRight(), bandArea.getCentreY(), false);
            g.setGradientFill(grad);
            g.fillRect(bandArea);
        }
    }
    else
    {
        // No text here: the editor shows a centered label when no impulse is loaded
    }
}

void DemoThumbnailComp::resized()
{
    scrollbar.setBounds (getLocalBounds().removeFromBottom (14).reduced (2));
}

void DemoThumbnailComp::clearThumbnail()
{
    stopTimer();
    thumbnail.clear();
    currentURL = {};
    cursorSec = 0.0;
    setRange({ 0.0, 0.0 });
    scrollbar.setRangeLimits({ 0.0, 0.0 });
    repaint();
}

void DemoThumbnailComp::setCursorPosition (double seconds)
{
    cursorSec = juce::jlimit(0.0, thumbnail.getTotalLength(), seconds);
    transportSource.setPosition(cursorSec);
    repaint();
}

void DemoThumbnailComp::changeListenerCallback (ChangeBroadcaster*)
{
    // this method is called by the thumbnail when it has changed, so we should repaint it..
    repaint();
}

bool DemoThumbnailComp::isInterestedInFileDrag (const StringArray& /*files*/)
{
    return true;
}

void DemoThumbnailComp::filesDropped (const StringArray& files, int /*x*/, int /*y*/)
{
    if (files.isEmpty())
        return;

    lastFileDropped = URL (File (files[0]));
    sendChangeMessage();
}

void DemoThumbnailComp::mouseDown (const MouseEvent& e)
{
    mouseDrag (e);
}

void DemoThumbnailComp::mouseDrag (const MouseEvent& e)
{
    if (! canMoveTransport())
        return;
    setCursorPosition(xToTime((float) e.x));
    if (onCursorChanged)
        onCursorChanged(cursorSec, thumbnail.getTotalLength());
}

void DemoThumbnailComp::mouseUp (const MouseEvent&)
{
//    transportSource.start();
}

void DemoThumbnailComp::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& wheel)
{
    if (thumbnail.getTotalLength() > 0.0)
    {
        auto newStart = visibleRange.getStart() - wheel.deltaX * (visibleRange.getLength()) / 10.0;
        newStart = jlimit (0.0, jmax (0.0, thumbnail.getTotalLength() - (visibleRange.getLength())), newStart);

        if (canMoveTransport())
            setRange ({ newStart, newStart + visibleRange.getLength() });

        if (wheel.deltaY != 0.0f)
            zoomSlider.setValue (zoomSlider.getValue() - wheel.deltaY);

        repaint();
    }
}

float DemoThumbnailComp::timeToX (const double time) const
{
    if (visibleRange.getLength() <= 0)
        return 0;

    return (float) getWidth() * (float) ((time - visibleRange.getStart()) / visibleRange.getLength());
}

double DemoThumbnailComp::xToTime (const float x) const
{
    return (x / (float) getWidth()) * (visibleRange.getLength()) + visibleRange.getStart();
}

bool DemoThumbnailComp::canMoveTransport() const noexcept
{
    return ! (isFollowingTransport && transportSource.isPlaying());
}

void DemoThumbnailComp::scrollBarMoved (ScrollBar* scrollBarThatHasMoved, double newRangeStart)
{
    if (scrollBarThatHasMoved == &scrollbar)
    {
        if (! (isFollowingTransport &&
               transportSource.isPlaying()))
        {
            setRange (visibleRange.movedToStartAt (newRangeStart));
        }
    }
}

void DemoThumbnailComp::timerCallback()
{
    if (canMoveTransport())
    {
        updateCursorPosition();
    }
    else
    {
        // Come ArcoPulse: centra la finestra sul cursore (bordo sinistro della banda al centro)
        const double pos   = transportSource.getCurrentPosition();
        cursorSec = juce::jlimit(0.0, thumbnail.getTotalLength(), pos);
        const double len   = visibleRange.getLength();
        const double total = thumbnail.getTotalLength();
        const double start = juce::jlimit(0.0, juce::jmax(0.0, total - len), pos - 0.5 * len);
        setRange (visibleRange.movedToStartAt (start));
    }
}

void DemoThumbnailComp::updateCursorPosition()
{
    // La banda viene disegnata in paint(); non aggiorniamo più la vecchia linea
}

void DemoThumbnailComp::setWindowDurationSec (double seconds)
{
    const double next = juce::jlimit(0.0, 60.0, seconds);
    if (windowDurationSec != next)
    {
        windowDurationSec = next;
        repaint();
    }
}

//=====================================================
PianoPulseAudioProcessorEditor::PianoPulseAudioProcessorEditor(PianoPulseAudioProcessor& p) :
AudioProcessorEditor (&p),
theme (makePianoPulseTheme()),
fonts (theme.manropeTypeface),
squareLookAndFeel (theme, fonts),
audioProcessor (p)

{
    squareLookAndFeel.setDefaultSansSerifTypeface(theme.manropeTypeface);
    setLookAndFeel(&squareLookAndFeel);
    PianoPulsePresetManager::ensurePresetsDirectory();

    // Initialize knobs (first row)
    knobLP = std::make_unique<TransparentKnob>();
    knobHP = std::make_unique<TransparentKnob>();
    knobD = std::make_unique<TransparentKnob>();
    knobP = std::make_unique<TransparentKnob>();
    knobV = std::make_unique<TransparentKnob>();
    // Second row knobs: IR (IR wet), IS (impulse size ms), MS (stereo width)
    knobIR = std::make_unique<TransparentKnob>();
    knobIS = std::make_unique<TransparentKnob>();
    knobMS = std::make_unique<TransparentKnob>();

    // Configurazione proprietà knob
    for (auto* knob : { knobLP.get(), knobHP.get(), knobD.get(), knobP.get(), knobV.get(), knobIR.get(), knobIS.get(), knobMS.get() })
    {
        addAndMakeVisible(knob);
        pulseui::configureKnob(*knob);
        knob->setRange(0.0, 1.0);
        knob->onValueChange = [this]() { repaint(); };
    }

    // label valore knob (create before adding listeners/attachments)
    labelLP = std::make_unique<juce::Label>("LabelLP", juce::String(knobLP->getValue(), 2));
    labelHP = std::make_unique<juce::Label>("LabelHP", juce::String(knobHP->getValue(), 2));
    labelD = std::make_unique<juce::Label>("LabelD", juce::String(knobD->getValue(), 2));
    labelP = std::make_unique<juce::Label>("LabelP", juce::String(knobP->getValue(), 2));
    labelV = std::make_unique<juce::Label>("LabelV", juce::String(knobV->getValue(), 2));
    labelIR = std::make_unique<juce::Label>("LabelIR", juce::String(knobIR->getValue(), 2));
    labelIS = std::make_unique<juce::Label>("LabelIS", juce::String(knobIS->getValue(), 2));
    labelMS = std::make_unique<juce::Label>("LabelMS", juce::String(knobMS->getValue(), 2));

    for (auto* label : { labelLP.get(), labelHP.get(), labelD.get(), labelP.get(), labelV.get(), labelIR.get(), labelIS.get(), labelMS.get() })
    {
        addAndMakeVisible(label);
        label->setVisible(false);
        label->setJustificationType(juce::Justification::centred);
        // Edit con doppio click
        label->setEditable(false, true, false);
        label->setColour(juce::Label::outlineWhenEditingColourId, juce::Colours::transparentWhite);
        // AmbiWind-style: value font 14pt, darker COLOR2, with tunable kerning
        label->setFont(fonts.at(baseValPt));
        label->setColour(juce::Label::textColourId, theme.secondary);
        // Applica la modifica al knob corrispondente quando cambia il testo
        label->onTextChange = [this, label]()
        {
            updateKnobFromLabel(label);
        };

        // Editor behavior: Invio = conferma, Esc = annulla, perdita focus = conferma
        label->onEditorShow = [this, label]()
        {
            if (auto* ed = label->getCurrentTextEditor())
            {
                ed->setJustification(juce::Justification::centred);
                ed->onReturnKey = [this, label, ed]()
                {
                    label->setText(ed->getText(), juce::sendNotification);
                    label->hideEditor(true);
                };
                ed->onEscapeKey = [label]()
                {
                    label->hideEditor(true); // annulla
                };
                ed->onFocusLost = [this, label, ed]()
                {
                    label->setText(ed->getText(), juce::sendNotification);
                };
            }
        };
    }

    // Collega i knob ai parametri APVTS (LP, HP, D, P, V) dopo che i label esistono
    attLP = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "LP", *knobLP);
    attHP = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "HP", *knobHP);
    attD  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "D",  *knobD);
    attP  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "P",  *knobP);
    attV  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "V",  *knobV);
    attIR = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "IRW", *knobIR);
    attIS = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "IS", *knobIS);
    attMS = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "MS", *knobMS);

    // Specific ranges for new knobs
    knobIR->setRange(0.0, 1.0);   // 0..1 wet
    knobIS->setRange(1.0, 32.0);  // ms, like ArcoPulse
    knobMS->setRange(0.0, 100.0); // width 0..100 percent

    // Ora è sicuro ascoltare i cambi dei knob (le label sono pronte)
    for (auto* knob : { knobLP.get(), knobHP.get(), knobD.get(), knobP.get(), knobV.get(), knobIR.get(), knobIS.get(), knobMS.get() })
        knob->addListener(this);

    addAndMakeVisible (zoomLabel);
    zoomLabel.setText("ZOOM:", juce::dontSendNotification);
    zoomLabel.setFont(juce::FontOptions("Default", baseUiPt, juce::Font::plain));
    zoomLabel.setJustificationType (Justification::centredLeft);
    zoomLabel.setEditable (false, false, false);
    zoomLabel.setColour (Label::textColourId, theme.secondary);
    zoomLabel.setColour (Label::backgroundColourId, theme.primary);

    addAndMakeVisible (zoomSlider);
    zoomSlider.setRange (0, 1, 0);
    zoomSlider.onValueChange = [this] { thumbnail->setZoomFactor (zoomSlider.getValue()); };
    zoomSlider.setSkewFactor (2);
    zoomSlider.setLookAndFeel(&zoomLookAndFeel); // disegno traslato di -0.5 px in Y
    zoomSlider.setColour(juce::Slider::thumbColourId, juce::Colour(COLOR2));
    zoomSlider.setColour(juce::Slider::trackColourId, juce::Colour(COLOR2));
    zoomSlider.setColour(juce::Slider::backgroundColourId, juce::Colour(COLOR2).withAlpha(0.5f));

    // Tuning controls
    addAndMakeVisible(tuningBox);
    tuningBox.setLookAndFeel(&squareLookAndFeel);
    tuningBox.addItemList({
        "Temperata",
        "Naturale",
        "Pitagorica",
        "Mesotonica",
        "Zarlino",
        "Werckmeister III",
        "Bach 1722"
    }, 1);
    // Colori coerenti con il plugin
    pulseui::configureCombo(tuningBox, theme);

    attTuning = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.apvts, "TUNING", tuningBox);

    // IR selection box (Concert Grand, Concert Upright, Parlor Grand)
    addAndMakeVisible(irTypeBox);
    irTypeBox.setLookAndFeel(&squareLookAndFeel);
    irTypeBox.addItemList({ "Concert Grand", "Concert Upright", "Parlor Grand" }, 1);
    pulseui::configureCombo(irTypeBox, theme);
    attIRSel = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.apvts, "IRSEL", irTypeBox);

    addAndMakeVisible(presetBox);
    presetBox.setLookAndFeel(&squareLookAndFeel);
    presetBox.setEditableText(true);
    presetBox.setTextWhenNothingSelected("PRESET");
    presetBox.setTextWhenNoChoicesAvailable("NO PRESETS");
    pulseui::configureCombo(presetBox, theme);
    presetBox.onChange = [this] { loadSelectedPreset(); };

    addAndMakeVisible(savePresetButton);
    pulseui::configureButton(savePresetButton, theme);
    savePresetButton.onClick = [this] { saveCurrentPreset(); };
    refreshPresetList();

    pulseui::configureButton(resetButton, theme);
    resetButton.setColour(juce::TextButton::buttonColourId, theme.secondary);
    resetButton.setColour(juce::TextButton::buttonOnColourId, theme.secondary);
    resetButton.setColour(juce::TextButton::textColourOffId, theme.primary);
    resetButton.setColour(juce::TextButton::textColourOnId, theme.primary);
    resetButton.onClick = [this]
    {
        auto setParam = [this](const char* id, float value)
        {
            if (auto* parameter = audioProcessor.apvts.getParameter(id))
                parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
        };
        setParam("LP", 6000.0f);
        setParam("HP", 20.0f);
        setParam("D", 0.50f);
        setParam("P", 440.0f);
        setParam("V", 0.0f);
        setParam("IRPOS", 0.0f);
        setParam("IS", 20.0f);
        setParam("IRW", 1.0f);
        setParam("MS", 100.0f);
        setParam("TUNING", 0.0f);
        setParam("IRSEL", 0.0f);
        audioProcessor.clearLoadedAudio();
        resetCursorOnNextSource = false;
        activeSource = nullptr;
        thumbnail->clearThumbnail();
        explanation.setVisible(true);
        zoomSlider.setValue(0.0, juce::dontSendNotification);
        repaint();
    };
    addAndMakeVisible(resetButton);

    pulseui::configureButton(pageButton, theme);
    pageButton.onClick = [this] { setPage(! showingPianoPage); };
    addAndMakeVisible(pageButton);

    addAndMakeVisible (explanation);
    explanation.setFont(juce::FontOptions("Default", baseUiPt, juce::Font::plain));
    explanation.setJustificationType (Justification::centred);
    explanation.setEditable (false, false, false);
    explanation.setInterceptsMouseClicks(false, false);
    // Usa l'altro colore (chiaro) per il testo sopra il thumbnail scuro
    explanation.setColour (Label::textColourId, Colour(COLOR1));
    explanation.setColour(Label::backgroundColourId, Colours::transparentBlack);

    addAndMakeVisible(donationTarget);
    addAndMakeVisible(websiteTarget);
    donationTarget.onClick = [this] { juce::URL(theme.donationUrl).launchInDefaultBrowser(); };
    websiteTarget.onClick = [this] { juce::URL(theme.websiteUrl).launchInDefaultBrowser(); };


    thumbnail.reset (new DemoThumbnailComp (audioProcessor.formatManager,
                                            zoomSlider,
                                            audioProcessor.transportSource));
    addAndMakeVisible (thumbnail.get());
    thumbnail->addChangeListener (this); //listen for dragAndDrop activities
    // Aggiorna il parametro IRPOS quando l'utente sposta il cursore
    thumbnail->onCursorChanged = [this](double pos, double total)
    {
        resetCursorOnNextSource = false;
        float norm = (float) (total > 0.0 ? juce::jlimit(0.0, 1.0, pos / total) : 0.0);
        if (auto* p = audioProcessor.apvts.getParameter("IRPOS"))
            p->setValueNotifyingHost(norm);
    };
    if (auto file = audioProcessor.getLoadedAudioFile(); file.existsAsFile())
        thumbnail->setURL(juce::URL(file));
    /*
     Problem:
        there is no means of refreshing the DemoThumbnailComp when the audio file changes
     Cause:
        the activeSource->transportSource is created on a background thread now
        it is not a member variable that continually exists

     */
//    audioProcessor.transportSource.addChangeListener(this);

    // Inizializza le label con unità reali (Hz, dB, unitàless per D)
    labelLP->setText(juce::String((int) knobLP->getValue()) + " Hz", juce::dontSendNotification);
    labelHP->setText(juce::String((int) knobHP->getValue()) + " Hz", juce::dontSendNotification);
    labelD->setText(juce::String(knobD->getValue(), 2), juce::dontSendNotification);
    labelP->setText(juce::String((int) knobP->getValue()) + " Hz", juce::dontSendNotification);
    labelV->setText(juce::String(knobV->getValue(), 1) + " dB", juce::dontSendNotification);
    labelIR->setText(juce::String((int) std::round(knobIR->getValue() * 100.0)) + String(" %"), juce::dontSendNotification);
    labelIS->setText(juce::String(knobIS->getValue(), 1) + String(" ms"), juce::dontSendNotification);
    {
        const double v = knobMS->getValue();
        if (v <= 0.0)
            labelMS->setText("mono", juce::dontSendNotification);
        else if (v >= 100.0)
            labelMS->setText("stereo", juce::dontSendNotification);
        else
            labelMS->setText(juce::String((int) std::round(v)) + String(" %"), juce::dontSendNotification);
    }

    // finestra ridimensionabile con rapporto fisso 810:670
    setResizable(true, true);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio(static_cast<double>(baseW) / static_cast<double>(baseH));
        // limiti di resize (60%..200% delle dimensioni base)
        c->setSizeLimits((int) std::round(baseW * 0.6), (int) std::round(baseH * 0.6),
                          (int) std::round(baseW * 2.0), (int) std::round(baseH * 2.0));
    }
    setSize (baseW, baseH); // misura iniziale
    startTimerHz(50);
    setOpaque (true);

    setPage(true);
    resized();
}

void PianoPulseAudioProcessorEditor::filesDropped(const juce::StringArray& files, int /*x*/, int /*y*/)
{
    for (const auto& path : files)
        if (juce::File(path).existsAsFile())
        {
            loadDroppedFile(juce::File(path));
            break;
        }
}

void PianoPulseAudioProcessorEditor::loadDroppedFile (const juce::File& file)
{
    audioProcessor.loadAudioFile(file);
    if (! audioProcessor.isFileLoaded() || audioProcessor.getLoadedAudioFile() != file)
        return;
    audioProcessor.transportSourceCreator.requestTransportForURL(juce::URL(file));
    resetCursorOnNextSource = true;
    thumbnail->setURL(juce::URL(file));
    thumbnail->setCursorPosition(0.0);
    if (auto* p = audioProcessor.apvts.getParameter("IRPOS"))
        p->setValueNotifyingHost(0.0f);
    explanation.setVisible(false);
}

void PianoPulseAudioProcessorEditor::refreshPresetList()
{
    const auto current = presetBox.getText();
    const auto names = PianoPulsePresetManager::getPresetNames();
    presetBox.clear(juce::dontSendNotification);

    for (int i = 0; i < names.size(); ++i)
        presetBox.addItem(names[i], i + 1);

    const int selected = names.indexOf(current) + 1;
    if (selected > 0)
        presetBox.setSelectedId(selected, juce::dontSendNotification);
    else
        presetBox.setText({}, juce::dontSendNotification);
}

void PianoPulseAudioProcessorEditor::loadSelectedPreset()
{
    if (presetBox.getSelectedId() <= 0)
        return;

    const auto name = presetBox.getText().trim();
    if (name.isEmpty() || name == "PRESET" || name == "NO PRESETS")
        return;

    juce::File impulseFile;
    if (PianoPulsePresetManager::loadPreset(name, audioProcessor.apvts, impulseFile))
        loadDroppedFile(impulseFile);
}

void PianoPulseAudioProcessorEditor::saveCurrentPreset()
{
    const auto impulseFile = audioProcessor.getLoadedAudioFile();
    if (! impulseFile.existsAsFile())
    {
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                               "PianoPulse",
                                               "Load an impulse before saving a preset.");
        return;
    }

    const auto name = presetBox.getText().trim();
    if (name.isEmpty() || name == "PRESET" || name == "NO PRESETS")
        return;

    auto save = [this, name, impulseFile]
    {
        if (PianoPulsePresetManager::savePreset(name, audioProcessor.apvts, impulseFile))
        {
            refreshPresetList();
            presetBox.setText(name, juce::dontSendNotification);
        }
    };

    if (PianoPulsePresetManager::presetExists(name))
    {
        juce::AlertWindow::showOkCancelBox(
            juce::AlertWindow::WarningIcon,
            "Overwrite preset",
            "A preset with this name already exists. Overwrite it?",
            "OVERWRITE",
            "CANCEL",
            this,
            juce::ModalCallbackFunction::create([save](int result)
            {
                if (result != 0)
                    save();
            }));
        return;
    }

    save();
}

void PianoPulseAudioProcessorEditor::debugLoadedFile(const juce::File& file)
{
    juce::Logger::writeToLog("Debugging loaded file: " + file.getFullPathName());
    juce::Logger::writeToLog("Loaded file: " + file.getFullPathName());

    if (file.hasFileExtension("aiff") || file.hasFileExtension("mp3") || file.hasFileExtension("wav"))
    {
        juce::Logger::writeToLog("The file is an audio file.");
    }
    else
    {
        juce::Logger::writeToLog("The file is not an audio file.");
    }

    if (dynamic_cast<PianoPulseAudioProcessor&>(processor).isFileLoaded())
    {
        juce::Logger::writeToLog("The file has been successfully loaded into memory.");
    }
    else
    {
        juce::Logger::writeToLog("Failed to load the file into memory.");
    }
}

bool PianoPulseAudioProcessorEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (auto file : files)
    {
        if (juce::File(file).hasFileExtension("wav;aiff;aif;mp3;flac;ogg"))
        {
            juce::Logger::writeToLog("File drag detected: " + file);
            return true;
        }
    }
    return false;
}

PianoPulseAudioProcessorEditor::~PianoPulseAudioProcessorEditor()
{
//    audioProcessor.transportSource.removeChangeListener(this);
//    transportSource  .setSource (nullptr); //TODO: figure out where this should go.
    stopTimer();
    if (thumbnail != nullptr)
    {
        thumbnail->onCursorChanged = {};
        thumbnail->removeChangeListener (this);
    }
    zoomSlider.onValueChange = {};
    zoomSlider.setLookAndFeel(nullptr);
    tuningBox.setLookAndFeel(nullptr);
    irTypeBox.setLookAndFeel(nullptr);
    presetBox.setLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

void PianoPulseAudioProcessorEditor::resized()
{
    updateUIScaleFromSize();
    const auto mm = m();
    squareLookAndFeel.setUiScale(uiScale);
    zoomLabel.setFont(fonts.at(mm.uiPointSize));
    explanation.setFont(fonts.at(mm.uiPointSize));

    layout = pulseui::LayoutModel::geometry(getWidth(), getHeight(), mm,
                                            juce::roundToInt(46.0f * uiScale));
    footer = pulseui::LayoutModel::footer(
        getWidth(), getHeight(), mm, layout,
        pulseui::Fonts::naturalWidth(fonts.at(mm.donationPointSize, true), theme.donationText),
        pulseui::Fonts::naturalWidth(fonts.at(mm.websitePointSize), theme.websiteText),
        uiScale);

    if (thumbnail) thumbnail->setBounds (layout.thumbnail);
    explanation.setBounds (layout.thumbnail);
    zoomLabel.setBounds (layout.zoomLabel);
    zoomSlider.setBounds (layout.zoomSlider);

    auto placeKnob = [&] (juce::Slider* knob, int row, int column)
    {
        if (knob != nullptr)
            knob->setBounds (pulseui::LayoutModel::knobSlot (mm, row, column));
    };
    if (showingPianoPage)
    {
        placeKnob (knobMS.get(), 0, 0);
        placeKnob (knobP .get(), 0, 1);
        placeKnob (knobV .get(), 0, 2);
    }
    else
    {
        placeKnob (knobIS.get(), 0, 0); placeKnob (knobLP.get(), 0, 1);
        placeKnob (knobHP.get(), 0, 2); placeKnob (knobD .get(), 0, 3);
        placeKnob (knobIR.get(), 0, 4);
    }

    const int firstRowY = pulseui::LayoutModel::firstRowTop(mm);
    const int secondRowY = pulseui::LayoutModel::secondRowTop(mm);
    const int controlBlockHeight = mm.comboHeight * 2 + mm.gap;
    const int firstControlY = firstRowY + (mm.knob - controlBlockHeight) / 2;
    const int secondControlBlockY = firstControlY + mm.comboHeight + mm.gap;
    const int secondControlY = secondRowY + mm.knob - mm.comboHeight;
    tuningBox.setBounds(pulseui::LayoutModel::columnX(mm, 3),
                        firstControlY, mm.knob, mm.comboHeight);
    irTypeBox.setBounds(pulseui::LayoutModel::columnX(mm, 4),
                        firstControlY, mm.knob, mm.comboHeight);
    presetBox.setBounds(pulseui::LayoutModel::columnX(mm, 3),
                        secondControlBlockY, mm.knob, mm.comboHeight);
    savePresetButton.setBounds(pulseui::LayoutModel::columnX(mm, 4),
                               secondControlBlockY, mm.knob, mm.comboHeight);
    resetButton.setBounds(pulseui::LayoutModel::columnX(mm, 0),
                          secondControlY, mm.knob, mm.comboHeight);
    pageButton.setBounds(footer.pageButton);
    donationTarget.setBounds(footer.donationHit);
    websiteTarget.setBounds(footer.website);

    updatePageVisibility();

    zoomSlider.toFront(true);
    zoomLabel.toFront(false);
    donationTarget.toFront(false);
    websiteTarget.toFront(false);
    resetButton.toFront(false);
    presetBox.toFront(false);
    savePresetButton.toFront(false);
    pageButton.toFront(false);
}


void PianoPulseAudioProcessorEditor::sliderValueChanged(juce::Slider* slider)
{
    if (slider == knobLP.get())
    {
        // Enforce LP >= HP + 50 Hz
        const double minGap = 50.0;
        if (knobLP->getValue() < knobHP->getValue() + minGap)
            knobLP->setValue(knobHP->getValue() + minGap, juce::dontSendNotification);
        labelLP->setText(juce::String((int) knobLP->getValue()) + " Hz", juce::dontSendNotification);
    }
    else if (slider == knobHP.get())
    {
        // Enforce HP <= LP - 50 Hz
        const double minGap = 50.0;
        if (knobHP->getValue() > knobLP->getValue() - minGap)
            knobHP->setValue(knobLP->getValue() - minGap, juce::dontSendNotification);
        labelHP->setText(juce::String((int) knobHP->getValue()) + " Hz", juce::dontSendNotification);
    }
    else if (slider == knobD.get())
    {
        labelD->setText(juce::String(knobD->getValue(), 2), juce::dontSendNotification);
    }
    else if (slider == knobP.get())
    {
        labelP->setText(juce::String((int) knobP->getValue()) + " Hz", juce::dontSendNotification);
    }
    else if (slider == knobV.get())
    {
        labelV->setText(juce::String(knobV->getValue(), 1) + " dB", juce::dontSendNotification);
    }
    else if (slider == knobIR.get())
    {
        labelIR->setText(juce::String((int) std::round(knobIR->getValue() * 100.0)) + String(" %"), juce::dontSendNotification);
    }
    else if (slider == knobIS.get())
    {
        // Show as milliseconds (1..32 ms)
        labelIS->setText(juce::String(knobIS->getValue(), 1) + String(" ms"), juce::dontSendNotification);
        if (thumbnail)
            thumbnail->setWindowDurationSec((double) knobIS->getValue() * 0.001);
    }
    else if (slider == knobMS.get())
    {
        // Show words at extremes, percent otherwise
        const double v = knobMS->getValue();
        if (v <= 0.0)
            labelMS->setText("mono", juce::dontSendNotification);
        else if (v >= 100.0)
            labelMS->setText("stereo", juce::dontSendNotification);
        else
            labelMS->setText(juce::String((int) std::round(v)) + String(" %"), juce::dontSendNotification);
    }

    repaint();

}

void PianoPulseAudioProcessorEditor::updatePageVisibility()
{
    const bool piano = showingPianoPage;
    const bool processing = ! piano;

    for (auto* component : { static_cast<juce::Component*> (knobMS.get()),
                             static_cast<juce::Component*> (knobP.get()),
                             static_cast<juce::Component*> (knobV.get()),
                             static_cast<juce::Component*> (labelMS.get()),
                             static_cast<juce::Component*> (labelP.get()),
                             static_cast<juce::Component*> (labelV.get()),
                             static_cast<juce::Component*> (&tuningBox),
                             static_cast<juce::Component*> (&irTypeBox) })
        if (component != nullptr)
            component->setVisible(piano);

    for (auto* component : { static_cast<juce::Component*> (knobIS.get()),
                             static_cast<juce::Component*> (knobLP.get()),
                             static_cast<juce::Component*> (knobHP.get()),
                             static_cast<juce::Component*> (knobD.get()),
                             static_cast<juce::Component*> (knobIR.get()),
                             static_cast<juce::Component*> (labelIS.get()),
                             static_cast<juce::Component*> (labelLP.get()),
                             static_cast<juce::Component*> (labelHP.get()),
                             static_cast<juce::Component*> (labelD.get()),
                             static_cast<juce::Component*> (labelIR.get()) })
        if (component != nullptr)
            component->setVisible(processing);

    resetButton.setVisible(processing);
    presetBox.setVisible(piano);
    savePresetButton.setVisible(piano);
    pageButton.setVisible(true);
    pageButton.setButtonText(piano ? "FILTER" : "PIANO");
    repaint();
}

void PianoPulseAudioProcessorEditor::setPage(bool pianoPage)
{
    showingPianoPage = pianoPage;
    updatePageVisibility();
    resized();
}

void PianoPulseAudioProcessorEditor::drawPianoKnob(juce::Graphics& g, juce::Slider& knob,
                                                   const juce::String& label,
                                                   const juce::String& value)
{
    const auto bounds = knob.getBounds();
    const float scale = uiScale;
    const float diameter = (float) bounds.getWidth();
    const float radius = diameter * 0.5f;
    const float cx = (float) bounds.getCentreX();
    const float cy = (float) bounds.getCentreY();
    const auto range = knob.getMaximum() - knob.getMinimum();
    const float normalized = range > 0.0
        ? (float) ((knob.getValue() - knob.getMinimum()) / range) : 0.0f;
    const float angle = juce::jmap(normalized,
                                   1.25f * juce::MathConstants<float>::pi,
                                   2.75f * juce::MathConstants<float>::pi)
                        - juce::MathConstants<float>::halfPi;
    g.setColour(theme.secondary);
    g.fillEllipse(bounds.toFloat());
    g.setColour(theme.primary.withAlpha(0.6f));
    for (const float marker : { 1.25f, 2.75f })
    {
        const auto markerAngle = marker * juce::MathConstants<float>::pi
                               - juce::MathConstants<float>::halfPi;
        g.drawLine(cx, cy, cx + std::cos(markerAngle) * radius,
                   cy + std::sin(markerAngle) * radius, 2.0f * scale);
    }
    juce::Path arrow;
    arrow.startNewSubPath(cx + std::cos(angle) * radius, cy + std::sin(angle) * radius);
    arrow.lineTo(cx + std::cos(angle + 1.8f) * radius * 0.4f,
                 cy + std::sin(angle + 1.8f) * radius * 0.4f);
    arrow.lineTo(cx + std::cos(angle - 1.8f) * radius * 0.4f,
                 cy + std::sin(angle - 1.8f) * radius * 0.4f);
    arrow.closeSubPath();
    g.setColour(theme.primary);
    g.fillPath(arrow);
    const float inner = juce::jmap(normalized, diameter, diameter * 0.75f) - diameter * 0.2f;
    g.setColour(theme.secondary);
    g.fillEllipse(cx - inner * 0.5f, cy - inner * 0.5f, inner, inner);
    auto labelFont = fonts.at(m().knobPointSize, true);
    labelFont.setExtraKerningFactor(0.02f);
    g.setColour(theme.primary);
    g.setFont(labelFont);
    g.drawText(label, bounds, juce::Justification::centred);
    g.setColour(theme.secondary);
    g.setFont(fonts.at(m().valuePointSize));
    g.drawText(value, juce::Rectangle<int>(bounds.getX(), bounds.getBottom() + m().valueOffset,
                                           bounds.getWidth(), m().labelHeight),
               juce::Justification::centred);
}

void PianoPulseAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(theme.primary);
    g.setColour(theme.secondary);
    g.fillRect(layout.thumbnail);

    if (showingPianoPage)
    {
        drawPianoKnob(g, *knobMS, "MS", knobMS->getValue() <= 0.0 ? "mono" :
                      (knobMS->getValue() >= 100.0 ? "stereo" :
                       juce::String(juce::roundToInt(knobMS->getValue())) + "%"));
        drawPianoKnob(g, *knobP, "P", juce::String(juce::roundToInt(knobP->getValue())) + " Hz");
        drawPianoKnob(g, *knobV, "V", juce::String(knobV->getValue(), 1) + " dB");
    }
    else
    {
        drawPianoKnob(g, *knobIS, "IS", juce::String(knobIS->getValue(), 1) + " ms");
        drawPianoKnob(g, *knobLP, "LP", juce::String(juce::roundToInt(knobLP->getValue())) + " Hz");
        drawPianoKnob(g, *knobHP, "HP", juce::String(juce::roundToInt(knobHP->getValue())) + " Hz");
        drawPianoKnob(g, *knobD, "D", juce::String(knobD->getValue(), 2));
        drawPianoKnob(g, *knobIR, "IR", juce::String(juce::roundToInt(knobIR->getValue() * 100.0)) + "%");
    }
    pulseui::drawFooter(g, layout, footer, m(), theme, fonts, smokeAlpha);
}

//=====================================================
//    else
//    {
//        audioProcessor.transportSource.stop();
//    }

void PianoPulseAudioProcessorEditor::updateFollowTransportState()
{
}

void PianoPulseAudioProcessorEditor::selectionChanged()
{
}

void PianoPulseAudioProcessorEditor::fileClicked (const File&, const MouseEvent&)          {}
void PianoPulseAudioProcessorEditor::fileDoubleClicked (const File&)                       {}
void PianoPulseAudioProcessorEditor::browserRootChanged (const File&)                      {}

void PianoPulseAudioProcessorEditor::changeListenerCallback (ChangeBroadcaster* source)
{
    if (source == thumbnail.get())
    {
        auto url = thumbnail->getLastDroppedFile();
        if (url.isLocalFile())
            loadDroppedFile(url.getLocalFile());
    }
}

void PianoPulseAudioProcessorEditor::timerCallback()
{
    // Aggiorna smoke alpha: target = velocity/128 ad ogni nota; release 750ms quando non ci sono note
    {
        const int active = audioProcessor.getActiveNotesCount();
        const float target = audioProcessor.getSmokeAlphaTarget();
        const juce::int64 nowMs = juce::Time::getMillisecondCounter();
        const double dtMs = (lastTimerMs > 0 ? (double) (nowMs - lastTimerMs) : 20.0);
        lastTimerMs = nowMs;
        if (active > 0)
        {
            smokeAlpha = juce::jlimit(0.0f, 1.0f, 1.0f - std::pow(1.0f - juce::jlimit(0.0f, 1.0f, target), 0.6f));
        }
        else
        {
            const double coeff = std::pow(0.001, dtMs / (double) smokeReleaseMs);
            smokeAlpha = (float) (smokeAlpha * coeff);
            if (smokeAlpha < 1.0e-4f) smokeAlpha = 0.0f;
        }
    }
    repaint(footer.donationHit);
    // Aggiorna la banda nel thumbnail in base a IS (ms): rappresenta la porzione di seed reale
    if (thumbnail)
    {
        float isMs = 20.0f;
        if (auto* p = audioProcessor.apvts.getRawParameterValue("IS"))
            isMs = p->load();
        isMs = juce::jlimit(1.0f, 32.0f, isMs);
        thumbnail->setWindowDurationSec((double) isMs * 0.001);
    }
    if (! audioProcessor.isFileLoaded() && thumbnail->getCurrentURL().isLocalFile())
    {
        thumbnail->clearThumbnail();
        activeSource = nullptr;
        resetCursorOnNextSource = false;
    }
    // Applica eventuale nuova sorgente audio off-RT (MessageThread)
    ReferencedTransportSourceData::Ptr pending;
    ReferencedTransportSourceData::Ptr latest;
    while (audioProcessor.fifo.pull(pending))
        if (pending->generation == audioProcessor.transportSourceCreator.getGeneration())
            latest = pending;
    if (latest != nullptr)
    {
        auto src = latest;
        bool hasValidSource = src.get() != nullptr;
        if( hasValidSource )
        {
            if( src.get() != activeSource.get() )
            {
                //we have a new source!
                //update the file path in the APVTS.
                //update the thumbnail.
                PianoPulseAudioProcessor::refreshCurrentFileInAPVTS(audioProcessor.apvts, src->currentAudioFile);
                audioProcessor.transportSource.stop();
                audioProcessor.transportSource.setSource(nullptr);
                audioProcessor.activeSource = src;
                activeSource = src;

                zoomSlider.setValue (0, dontSendNotification);

                if (thumbnail->getCurrentURL() != activeSource->currentAudioFile)
                    thumbnail->setURL (activeSource->currentAudioFile);

                // Imposta la nuova sorgente sul transport in modo sicuro (fuori dall'audio thread)
                audioProcessor.transportSource.stop();
                audioProcessor.transportSource.setSource(activeSource->currentAudioFileSource.get(),
                                                        32768,
                                                        &audioProcessor.directoryScannerBackgroundThread,
                                                        activeSource->audioFileSourceSampleRate);

                // Posiziona il cursore: inizio se nuovo impulso, altrimenti ripristina dalla posizione salvata (IRPOS)
                double lenSec = audioProcessor.transportSource.getLengthInSeconds();
                if (resetCursorOnNextSource)
                {
                    thumbnail->setCursorPosition(0.0);
                    if (auto* p = audioProcessor.apvts.getParameter("IRPOS")) p->setValueNotifyingHost(0.0f);
                    resetCursorOnNextSource = false;
                }
                else if (lenSec > 0.0)
                {
                    if (auto* p = audioProcessor.apvts.getRawParameterValue("IRPOS"))
                    {
                        const double pos = juce::jlimit(0.0, lenSec, (double) p->load() * lenSec);
                        thumbnail->setCursorPosition(pos);
                    }
                }
            }
        }

    }
    // Mostra il messaggio solo quando non c'è nessun impulso caricato
    if (thumbnail)
    {
        const bool show = thumbnail->getTotalLengthSeconds() <= 0.0;
        explanation.setVisible(show);
        explanation.setBounds(thumbnail->getBounds());
        if (show) explanation.toFront(false);
    }

    // Start/Stop richiesti da MIDI (deferiti per RT-safety)
    if (audioProcessor.startRequested.compareAndSetBool(false, true))
    {
        audioProcessor.transportSource.start();
        audioProcessor.transportIsPlaying.set(true);
    }
    if (audioProcessor.stopRequested.compareAndSetBool(false, true))
    {
        audioProcessor.transportSource.stop();
        audioProcessor.transportIsPlaying.set(false);
    }

    // auto isPlaying = audioProcessor.transportSource.isPlaying();
}

void PianoPulseAudioProcessorEditor::mouseDown(const juce::MouseEvent& e)
{
    Component::mouseDown(e);
}

void PianoPulseAudioProcessorEditor::updateKnobFromLabel(juce::Label* changedLabel)
{
    auto parseNumber = [](const juce::String& s) -> double
    {
        // Estrae cifra/segno/punto ignorando il resto (es. "1200 Hz")
        juce::String filtered;
        for (auto ch : s)
            if ((ch >= '0' && ch <= '9') || ch == '.' || ch == '-' ) filtered += ch;
        return filtered.getDoubleValue();
    };

    if (changedLabel == labelLP.get())
    {
        double v = parseNumber(changedLabel->getText());
        // Range LP 600..20000
        v = juce::jlimit(600.0, 20000.0, v);
        knobLP->setValue(v, juce::sendNotification);
    }
    else if (changedLabel == labelHP.get())
    {
        double v = parseNumber(changedLabel->getText());
        // Range HP 20..500
        v = juce::jlimit(20.0, 500.0, v);
        knobHP->setValue(v, juce::sendNotification);
    }
    else if (changedLabel == labelD.get())
    {
        double v = parseNumber(changedLabel->getText());
        v = juce::jlimit(0.0, 1.0, v);
        knobD->setValue(v, juce::sendNotification);
    }
    else if (changedLabel == labelP.get())
    {
        double v = parseNumber(changedLabel->getText());
        v = juce::jlimit(415.0, 455.0, v);
        knobP->setValue(v, juce::sendNotification);
    }
    else if (changedLabel == labelV.get())
    {
        double v = parseNumber(changedLabel->getText());
        v = juce::jlimit(-24.0, 6.0, v);
        knobV->setValue(v, juce::sendNotification);
    }
    else if (changedLabel == labelIR.get())
    {
        // percent 0..100 -> knob 0..1
        double pct = parseNumber(changedLabel->getText());
        pct = juce::jlimit(0.0, 100.0, pct);
        knobIR->setValue(pct * 0.01, juce::sendNotification);
    }
    else if (changedLabel == labelIS.get())
    {
        // milliseconds 1..32
        double ms = parseNumber(changedLabel->getText());
        ms = juce::jlimit(1.0, 32.0, ms);
        knobIS->setValue(ms, juce::sendNotification);
    }
    else if (changedLabel == labelMS.get())
    {
        // percent 0..100; accept words too
        auto txt = changedLabel->getText().trim().toLowerCase();
        double pct = 0.0;
        if (txt == "mono") pct = 0.0;
        else if (txt == "stereo") pct = 100.0;
        else { pct = parseNumber(txt); }
        pct = juce::jlimit(0.0, 100.0, pct);
        knobMS->setValue(pct, juce::sendNotification);
    }
}

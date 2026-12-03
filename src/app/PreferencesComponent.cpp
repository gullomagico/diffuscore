#include "PreferencesComponent.h"

namespace diffuscore
{
namespace
{
// ComboBox item IDs (never 0, which means no selection)
constexpr int pageTurnId = 1;
constexpr int continuousScrollingId = 2;
constexpr int linearId = 1;
constexpr int decibelId = 2;
constexpr int melId = 1;
constexpr int linearFrequencyId = 2;
constexpr int spectrogramId = 1;
constexpr int waveformId = 2;

constexpr int margin = 16;
constexpr int rowHeight = 24;
constexpr int labelWidth = 280;
constexpr int controlWidth = 240;
constexpr int rowGap = 8;
constexpr int sectionGap = 20;
constexpr int numRows = 12;    // five headings: two followed by two settings, the others by one
constexpr int numSections = 5; // a rowGap below every row but the last in each section, a sectionGap between sections
} // namespace

PreferencesComponent::PreferencesComponent (const Preferences& initial)
    : preferences (initial)
{
    followStyleBox.addItem ("Page turn", pageTurnId);
    followStyleBox.addItem ("Continuous scrolling", continuousScrollingId);
    followStyleBox.setSelectedId (preferences.editor.style == FollowStyle::continuousScrolling ? continuousScrollingId : pageTurnId,
                                  juce::dontSendNotification);
    followStyleBox.onChange = [this] { changed(); };

    // Shown in percent of the width; stored as a fraction.
    playheadPositionSlider.setRange (Follow::minPlayheadFraction * 100.0, Follow::maxPlayheadFraction * 100.0, 1.0);
    playheadPositionSlider.setTextValueSuffix ("%");
    playheadPositionSlider.setValue (juce::roundToInt (preferences.editor.playheadFraction * 100.0), juce::dontSendNotification);
    playheadPositionSlider.onValueChange = [this] { changed(); };

    amplitudeScaleBox.addItem ("Linear", linearId);
    amplitudeScaleBox.addItem ("Decibel", decibelId);
    amplitudeScaleBox.setSelectedId (preferences.amplitudeScale == AmplitudeScale::decibel ? decibelId : linearId, juce::dontSendNotification);
    amplitudeScaleBox.onChange = [this] { changed(); };

    // Each Decibel floor's item ID is its index in allDecibelFloors + 1.
    for (int i = 0; i < (int) std::size (allDecibelFloors); ++i)
    {
        decibelFloorBox.addItem (juce::String::fromUTF8 ("\xe2\x88\x92") + juce::String (-static_cast<int> (allDecibelFloors[i])) + " dBFS", i + 1);

        if (allDecibelFloors[i] == preferences.decibelFloor)
            decibelFloorBox.setSelectedId (i + 1, juce::dontSendNotification);
    }

    decibelFloorBox.onChange = [this] { changed(); };

    frequencyScaleBox.addItem ("Mel", melId);
    frequencyScaleBox.addItem ("Linear", linearFrequencyId);
    frequencyScaleBox.setSelectedId (preferences.frequencyScale == FrequencyScale::linear ? linearFrequencyId : melId,
                                     juce::dontSendNotification);
    frequencyScaleBox.onChange = [this] { changed(); };

    overviewDrawnFromBox.addItem ("Spectrogram", spectrogramId);
    overviewDrawnFromBox.addItem ("Waveform", waveformId);
    overviewDrawnFromBox.setSelectedId (preferences.overviewDrawnFrom == OverviewDrawnFrom::waveform ? waveformId : spectrogramId,
                                        juce::dontSendNotification);
    overviewDrawnFromBox.onChange = [this] { changed(); };

    resetLayoutButton.onClick = [this]
    {
        preferences.layout = Layout::getDefault();
        reportChange();
    };

    for (auto* heading : { &editorModeHeading, &waveformHeading, &spectrogramHeading, &overviewHeading, &layoutHeading })
        heading->setFont (juce::FontOptions (16.0f).withStyle ("Bold"));

    for (auto* label : { &editorModeHeading, &followStyleLabel, &playheadPositionLabel, &waveformHeading, &amplitudeScaleLabel, &decibelFloorLabel, &spectrogramHeading, &frequencyScaleLabel, &overviewHeading, &overviewDrawnFromLabel, &layoutHeading, &resetLayoutLabel })
        addAndMakeVisible (label);

    addAndMakeVisible (followStyleBox);
    addAndMakeVisible (playheadPositionSlider);
    addAndMakeVisible (amplitudeScaleBox);
    addAndMakeVisible (decibelFloorBox);
    addAndMakeVisible (frequencyScaleBox);
    addAndMakeVisible (overviewDrawnFromBox);
    addAndMakeVisible (resetLayoutButton);
    updateEnablement();

    setSize (2 * margin + labelWidth + controlWidth, 2 * margin + numRows * rowHeight + (numRows - numSections) * rowGap + (numSections - 1) * sectionGap);
}

void PreferencesComponent::changed()
{
    preferences.editor.style = followStyleBox.getSelectedId() == continuousScrollingId ? FollowStyle::continuousScrolling : FollowStyle::pageTurn;

    // Unchanged unless moved, so the default one third is not rounded to 33% just by changing the style.
    if (const auto shown = juce::roundToInt (preferences.editor.playheadFraction * 100.0); ! juce::exactlyEqual (playheadPositionSlider.getValue(), (double) shown))
        preferences.editor.playheadFraction = playheadPositionSlider.getValue() / 100.0;

    preferences.amplitudeScale = amplitudeScaleBox.getSelectedId() == decibelId ? AmplitudeScale::decibel : AmplitudeScale::linear;

    if (const auto index = decibelFloorBox.getSelectedId() - 1; index >= 0 && index < (int) std::size (allDecibelFloors))
        preferences.decibelFloor = allDecibelFloors[index];

    preferences.frequencyScale = frequencyScaleBox.getSelectedId() == linearFrequencyId ? FrequencyScale::linear : FrequencyScale::mel;
    preferences.overviewDrawnFrom = overviewDrawnFromBox.getSelectedId() == waveformId ? OverviewDrawnFrom::waveform : OverviewDrawnFrom::spectrogram;

    updateEnablement();
    reportChange();
}

void PreferencesComponent::reportChange()
{
    if (onChange != nullptr)
        onChange (preferences);
}

void PreferencesComponent::updateEnablement()
{
    const auto isContinuous = preferences.editor.style == FollowStyle::continuousScrolling;
    playheadPositionLabel.setEnabled (isContinuous);
    playheadPositionSlider.setEnabled (isContinuous);

    const auto isDecibel = preferences.amplitudeScale == AmplitudeScale::decibel;
    decibelFloorLabel.setEnabled (isDecibel);
    decibelFloorBox.setEnabled (isDecibel);
}

void PreferencesComponent::resized()
{
    auto area = getLocalBounds().reduced (margin);

    editorModeHeading.setBounds (area.removeFromTop (rowHeight));
    area.removeFromTop (rowGap);

    auto followRow = area.removeFromTop (rowHeight);
    followStyleLabel.setBounds (followRow.removeFromLeft (labelWidth));
    followStyleBox.setBounds (followRow);

    area.removeFromTop (rowGap);
    auto positionRow = area.removeFromTop (rowHeight);
    playheadPositionLabel.setBounds (positionRow.removeFromLeft (labelWidth));
    playheadPositionSlider.setBounds (positionRow);

    area.removeFromTop (sectionGap);
    waveformHeading.setBounds (area.removeFromTop (rowHeight));
    area.removeFromTop (rowGap);

    auto scaleRow = area.removeFromTop (rowHeight);
    amplitudeScaleLabel.setBounds (scaleRow.removeFromLeft (labelWidth));
    amplitudeScaleBox.setBounds (scaleRow);

    area.removeFromTop (rowGap);
    auto floorRow = area.removeFromTop (rowHeight);
    decibelFloorLabel.setBounds (floorRow.removeFromLeft (labelWidth));
    decibelFloorBox.setBounds (floorRow);

    area.removeFromTop (sectionGap);
    spectrogramHeading.setBounds (area.removeFromTop (rowHeight));
    area.removeFromTop (rowGap);

    auto frequencyScaleRow = area.removeFromTop (rowHeight);
    frequencyScaleLabel.setBounds (frequencyScaleRow.removeFromLeft (labelWidth));
    frequencyScaleBox.setBounds (frequencyScaleRow);

    area.removeFromTop (sectionGap);
    overviewHeading.setBounds (area.removeFromTop (rowHeight));
    area.removeFromTop (rowGap);

    auto drawnFromRow = area.removeFromTop (rowHeight);
    overviewDrawnFromLabel.setBounds (drawnFromRow.removeFromLeft (labelWidth));
    overviewDrawnFromBox.setBounds (drawnFromRow);

    area.removeFromTop (sectionGap);
    layoutHeading.setBounds (area.removeFromTop (rowHeight));
    area.removeFromTop (rowGap);

    auto resetRow = area.removeFromTop (rowHeight);
    resetLayoutLabel.setBounds (resetRow.removeFromLeft (labelWidth));
    resetLayoutButton.setBounds (resetRow);
}
} // namespace diffuscore

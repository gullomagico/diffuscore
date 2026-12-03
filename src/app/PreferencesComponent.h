#pragma once

#include <Preferences.h>

#include <juce_gui_basics/juce_gui_basics.h>

namespace diffuscore
{
/** The content of the Preferences window (ADR-0004): the performer's choices of how DiffuScore behaves,
    each reported through onChange as soon as it changes, so it can be applied and saved at once.

    First the settings of each mode. For now, Editor mode only: how Follow moves the Visible Range, and where the
    Playhead stays with continuous scrolling (only editable with continuous scrolling). Then the Waveform, shared by
    both modes: its Amplitude scale, and the Decibel floor (only editable with the Decibel scale). Then the Spectrogram,
    also shared by both modes: its Frequency scale. Then the Overview, also shared by both modes: whether it is drawn
    from the Spectrogram or the Waveform. Last, the Layout, also shared by both modes: Reset Layout restores the
    default Layout. */
class PreferencesComponent final : public juce::Component
{
public:
    explicit PreferencesComponent (const Preferences& initial);

    /** Called with all the Preferences whenever the performer changes one. */
    std::function<void (const Preferences&)> onChange;

    /** Takes in a Layout changed outside this window (by dragging a divider), so a later change here keeps it. */
    void setLayout (const Layout& layout) { preferences.layout = layout; }

    void resized() override;

private:
    void changed();
    void reportChange();
    void updateEnablement();

    Preferences preferences;
    juce::Label editorModeHeading { {}, "Editor mode" };
    juce::Label followStyleLabel { {}, "Follow" };
    juce::ComboBox followStyleBox;
    juce::Label playheadPositionLabel { {}, "Playhead position for continuous scrolling" };
    juce::Slider playheadPositionSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::Label waveformHeading { {}, "Waveform" };
    juce::Label amplitudeScaleLabel { {}, "Amplitude scale" };
    juce::ComboBox amplitudeScaleBox;
    juce::Label decibelFloorLabel { {}, "Decibel floor" };
    juce::ComboBox decibelFloorBox;
    juce::Label spectrogramHeading { {}, "Spectrogram" };
    juce::Label frequencyScaleLabel { {}, "Frequency scale" };
    juce::ComboBox frequencyScaleBox;
    juce::Label overviewHeading { {}, "Overview" };
    juce::Label overviewDrawnFromLabel { {}, "Drawn from" };
    juce::ComboBox overviewDrawnFromBox;
    juce::Label layoutHeading { {}, "Layout" };
    juce::Label resetLayoutLabel { {}, "Back to the Waveform Lane above the Spectrogram Lane" };
    juce::TextButton resetLayoutButton { "Reset Layout" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PreferencesComponent)
};
} // namespace diffuscore

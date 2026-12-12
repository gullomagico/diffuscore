#pragma once

#include <Preferences.h>

#include <juce_gui_basics/juce_gui_basics.h>

namespace diffuscore
{
/** The content of the Preferences window (ADR-0004): the performer's choices of how DiffuScore behaves,
    each reported through onChange as soon as it changes, so it can be applied and saved at once.

    First the settings of each mode. For now, Editor mode only: how Follow moves the Visible Range, and where the
    Playhead stays with continuous scrolling (only editable with continuous scrolling). Then the Overview, shared by
    both modes: whether it is drawn from the Spectrogram or the Waveform. Last, the default Layout new Scores start
    from (ADR-0010): Reset Default Layout restores the factory default, leaving every existing Score as it is. */
class PreferencesComponent final : public juce::Component
{
public:
    explicit PreferencesComponent (const Preferences& initial);

    /** Called with all the Preferences whenever the performer changes one. */
    std::function<void (const Preferences&)> onChange;

    /** Takes in a default Layout changed outside this window (from a Score), so a later change here keeps it. */
    void setDefaultLayout (const Layout& layout) { preferences.defaultLayout = layout; }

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
    juce::Label overviewHeading { {}, "Overview" };
    juce::Label overviewDrawnFromLabel { {}, "Drawn from" };
    juce::ComboBox overviewDrawnFromBox;
    juce::Label layoutHeading { {}, "Default Layout for new Scores" };
    juce::Label resetLayoutLabel { {}, "Back to the Waveform Lane above the Spectrogram Lane" };
    juce::TextButton resetLayoutButton { "Reset Default Layout" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PreferencesComponent)
};
} // namespace diffuscore

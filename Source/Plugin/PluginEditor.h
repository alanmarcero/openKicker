#pragma once

#include "EdmLookAndFeel.h"
#include "Panels.h"
#include "PluginProcessor.h"
#include "suite/ExtendedSettingsDialog.h"
#include "suite/PatchBrowserComponent.h"
#include "suite/SuiteBar.h"
#include "suite/SuiteToolbar.h"

class MidiActionBinding;

class OpenEdmKickEditor final : public juce::AudioProcessorEditor,
                                public juce::FileDragAndDropTarget,
                                private juce::Timer {
public:
    explicit OpenEdmKickEditor(OpenEdmKickProcessor& processorToEdit);
    ~OpenEdmKickEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress& key) override;
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;
    void setAdvancedView(bool advanced);
    bool performMidiAction(const juce::String& id);
    void togglePatchLibrary();
    void toggleExtendedSettings();
    [[nodiscard]] bool isAdvancedView() const noexcept { return synthPanel_.isAdvancedMode(); }

private:
    enum class Page { kick, effects };
    void timerCallback() override;
    void syncPresetBox();
    void updateHoverInfo();
    void setPage(Page page);

    OpenEdmKickProcessor& processor_;
    openedmkick::ui::EdmLookAndFeel lookAndFeel_;
    std::unique_ptr<juce::Drawable> kickArtwork_;
    float lastDrawnBeat_ = -1.0f;
    juce::Viewport workspace_;
    juce::ComboBox presetBox_;
    suite::MidiActionButton auditionBtn_{"Audition C2"};
    suite::MidiActionButton prevPresetBtn_{"<"};
    suite::MidiActionButton nextPresetBtn_{">"};
    suite::MidiActionButton viewToggleBtn_{"Advanced controls"};
    suite::MidiActionButton kickTab_{"Kick"};
    suite::MidiActionButton effectsTab_{"Effects"};
    suite::SuiteBar suiteBar_;
    suite::PresetBrowser presetBrowser_;
    suite::HoverInfoBar hoverInfoBar_;
    std::unique_ptr<suite::PatchBrowserComponent> patchBrowser_;
    std::unique_ptr<suite::ExtendedSettingsDialog> settingsDialog_;
    std::unique_ptr<juce::FileChooser> fileChooser_;
    openedmkick::ui::KickSynthPanel synthPanel_;
    openedmkick::ui::EffectsPanel effectsPanel_;
    juce::TooltipWindow tooltipWindow_;
    Page page_ = Page::kick;
    std::vector<std::unique_ptr<MidiActionBinding>> actionBindings_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OpenEdmKickEditor)
};

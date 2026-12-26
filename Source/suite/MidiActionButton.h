#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace suite {
class MidiActionButton : public juce::TextButton {
public:
    using juce::TextButton::TextButton;
    void mouseDown(const juce::MouseEvent& event) override {
        // Alt-click also opens the MIDI menu, so it must not press the button.
        popupClick_ = event.mods.isPopupMenu() || event.mods.isAltDown();
        if (!popupClick_) juce::TextButton::mouseDown(event);
    }
    void mouseDrag(const juce::MouseEvent& event) override {
        if (!popupClick_) juce::TextButton::mouseDrag(event);
    }
    void mouseUp(const juce::MouseEvent& event) override {
        if (!popupClick_) juce::TextButton::mouseUp(event);
        popupClick_ = false;
    }
    void mouseDoubleClick(const juce::MouseEvent& event) override {
        if (!event.mods.isPopupMenu() && !event.mods.isAltDown()) juce::TextButton::mouseDoubleClick(event);
    }
protected:
    bool popupClick_ = false;
};
}

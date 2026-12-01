#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace suite {
class MidiActionButton : public juce::TextButton {
public:
    using juce::TextButton::TextButton;
    void mouseDown(const juce::MouseEvent& event) override {
        popupClick_ = event.mods.isPopupMenu();
        if (!popupClick_) juce::TextButton::mouseDown(event);
    }
    void mouseDrag(const juce::MouseEvent& event) override {
        if (!popupClick_) juce::TextButton::mouseDrag(event);
    }
    void mouseUp(const juce::MouseEvent& event) override {
        if (!popupClick_) juce::TextButton::mouseUp(event);
        popupClick_ = false;
    }
private:
    bool popupClick_ = false;
};
}

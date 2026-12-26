#pragma once

#include "PresetLibrary.h"
#include "MidiActionButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace suite {

class DragExportButton : public MidiActionButton {
public:
    explicit DragExportButton(const juce::String& text = "Drag hit");
    std::function<juce::File()> onRender;

    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;

private:
    bool dragged_ = false;
};

struct SuiteActions {
    std::function<void()> undo;
    std::function<void()> redo;
    std::function<void()> selectA;
    std::function<void()> selectB;
    std::function<void()> copyAtoB;
    std::function<void()> copyBtoA;
    std::function<bool()> canUndo;
    std::function<bool()> canRedo;
    std::function<int()> activeSlot;
    std::function<juce::File()> renderHit;
    std::function<void()> togglePresets;
    std::function<void()> panic;
    std::function<void()> toggleLibrary;
    std::function<void()> toggleSettings;
};

class SuiteBar : public juce::Component {
public:
    SuiteBar();
    void bind(SuiteActions actions);
    void refresh();
    void resized() override;

private:
    SuiteActions actions_;
    MidiActionButton undo_{ "Undo" };
    MidiActionButton redo_{ "Redo" };
    MidiActionButton slotA_{ "A" };
    MidiActionButton slotB_{ "B" };
    MidiActionButton copyAtoB_{ "A to B" };
    MidiActionButton copyBtoA_{ "B to A" };
    DragExportButton drag_{ "Drag hit" };
    MidiActionButton presets_{ "Presets" };
    MidiActionButton library_{ "Library" };
    MidiActionButton panic_{ "Panic" };
    MidiActionButton settings_{ "Setup" };
};

class PresetBrowser : public juce::Component, private juce::ListBoxModel, private juce::Timer {
public:
    explicit PresetBrowser(std::vector<juce::String> factoryNames);
    void setDirectory(juce::File directory);
    void resized() override;
    void paint(juce::Graphics& g) override;
    void visibilityChanged() override;
    bool clearSearchIfNotEmpty();
    bool keyPressed(const juce::KeyPress& key) override;

    std::function<juce::MemoryBlock()> captureState;
    std::function<void(int factoryIndex)> loadFactory;
    std::function<void(const juce::MemoryBlock&, const juce::String& name)> loadUser;
    std::function<void(const juce::String& name)> onSave;

    [[nodiscard]] int rowCount() const { return static_cast<int>(entries_.size()); }
    [[nodiscard]] juce::String rowName(int row) const;
    void step(const juce::String& current, int direction);

private:
    int getNumRows() override { return rowCount(); }
    void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent& event) override;
    void selectedRowsChanged(int lastRowSelected) override;
    void timerCallback() override { disarm(); }
    void disarm();
    void updateButtons();
    void refresh();
    void loadRow(int row);
    void setStatus(const juce::String& text);

    PresetLibrary library_;
    std::vector<PresetEntry> entries_;
    juce::Label title_{ {}, "Presets" };
    juce::TextEditor search_;
    juce::TextEditor name_;
    juce::ListBox list_{ "presetList", this };
    MidiActionButton favsOnly_{ "Favs" };
    MidiActionButton save_{ "Save" };
    MidiActionButton rename_{ "Rename" };
    MidiActionButton remove_{ "Delete" };
    bool favoritesOnly_ = false;
    juce::Label status_{ {}, {} };
    juce::TextButton* armed_ = nullptr;
    int selected_ = -1;
};

} // namespace suite

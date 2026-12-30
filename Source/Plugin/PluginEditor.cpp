#include "PluginEditor.h"

#include "BinaryData.h"
#include "Presets.h"
#include "Theme.h"
#include "suite/FamilyLayout.h"

#include <cmath>
#include <ranges>
#include <vector>

namespace {

namespace theme = openedmkick::theme;
namespace presets = openedmkick::presets;

constexpr int kEditorWidth = suite::kFamilyDesignWidth;
constexpr int kEditorHeight = 764;

std::vector<juce::String> factoryPresetNames() {
    std::vector<juce::String> names;
    for (const auto& preset : presets::factoryPresets()) names.emplace_back(preset.name);
    return names;
}

void styleTab(juce::TextButton& button, const juce::String& id) {
    button.setComponentID(id);
    button.setTitle(button.getButtonText());
    button.setClickingTogglesState(false);
    button.setColour(juce::TextButton::buttonOnColourId, theme::kViolet);
    button.setTooltip("Open the " + button.getButtonText() + " workspace.");
}

bool hasActiveTextEditor(const juce::Component& root) {
    if (const auto* focused = juce::Component::getCurrentlyFocusedComponent();
        focused != nullptr && (focused == &root || root.isParentOf(focused))) {
        if (dynamic_cast<const juce::TextEditor*>(focused) != nullptr
            || focused->findParentComponentOfClass<juce::TextEditor>() != nullptr)
            return true;
    }
    const auto hasEditingLabel = [](const auto& self, const juce::Component& parent) -> bool {
        return std::ranges::any_of(parent.getChildren(), [&](const juce::Component* child) {
            if (!child->isVisible())
                return false;
            if (const auto* label = dynamic_cast<const juce::Label*>(child); label != nullptr && label->isBeingEdited())
                return true;
            return self(self, *child);
        });
    };
    return hasEditingLabel(hasEditingLabel, root);
}

} // namespace

class MidiActionBinding final : private juce::MouseListener {
public:
    MidiActionBinding(juce::Button& button, ParameterRouting& routing)
        : button_(&button), routing_(routing), id_(button.getComponentID()) { button.addMouseListener(this, false); }
    ~MidiActionBinding() override { if (button_ != nullptr) button_->removeMouseListener(this); }
private:
    void mouseDown(const juce::MouseEvent& event) override {
        if ((!event.mods.isPopupMenu() && !event.mods.isAltDown()) || button_ == nullptr) return;
        auto safe = button_;
        auto* routing = &routing_;
        const auto id = id_;
        routing_.actionMidiMenu(id_).showMenuAsync(juce::PopupMenu::Options().withTargetComponent(button_),
            [safe, routing, id](int choice) { if (safe != nullptr) routing->applyActionMenuChoice(id, choice, safe.getComponent()); });
    }
    juce::Component::SafePointer<juce::Button> button_;
    ParameterRouting& routing_;
    juce::String id_;
};

OpenEdmKickEditor::OpenEdmKickEditor(OpenEdmKickProcessor& processorToEdit)
    : AudioProcessorEditor(processorToEdit),
      processor_(processorToEdit),
      presetBrowser_(factoryPresetNames()),
      synthPanel_(processorToEdit),
      effectsPanel_(processorToEdit),
      tooltipWindow_(this, 650) {
    kickArtwork_ = juce::Drawable::createFromImageData(BinaryData::kickdrum_svg, BinaryData::kickdrum_svgSize);
    setLookAndFeel(&lookAndFeel_);
    setWantsKeyboardFocus(processor_.extendedSettings().qwertyCaptureEnabled);
    setResizable(true, true);
    setResizeLimits(900, 570, 1600, 1280);
    workspace_.setScrollBarsShown(true, false);
    workspace_.setScrollBarThickness(10);
    workspace_.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::never);
    addAndMakeVisible(workspace_);
    auditionBtn_.setComponentID("audition");
    auditionBtn_.setTitle("Audition C3");
    auditionBtn_.setTooltip("Play a one-shot at C3 (MIDI note 60) with the current kick and effects.");
    auditionBtn_.setColour(juce::TextButton::buttonColourId, theme::kMint);
    auditionBtn_.setColour(juce::TextButton::textColourOffId, theme::kInk);
    auditionBtn_.onClick = [this] { processor_.triggerAudition(); };
    addAndMakeVisible(auditionBtn_);

    const auto& factory = presets::factoryPresets();
    juce::String family;
    juce::PopupMenu sounds;
    for (size_t i = 0; i < factory.size(); ++i) {
        const juce::String name(factory[i].name);
        const auto nextFamily = name.upToFirstOccurrenceOf(" / ", false, false);
        if (family != nextFamily && sounds.getNumItems() > 0) {
            presetBox_.getRootMenu()->addSubMenu(family, sounds);
            sounds.clear();
        }
        family = nextFamily;
        sounds.addItem(static_cast<int>(i + 1), name);
    }
    presetBox_.getRootMenu()->addSubMenu(family, sounds);
    presetBox_.setComponentID("factoryPreset");
    presetBox_.setName("Preset");
    presetBox_.setTitle("Preset");
    presetBox_.setTextWhenNothingSelected("Custom sound");
    presetBox_.setTooltip("Choose a factory kick. Locked controls keep their current values.");
    presetBox_.setColour(juce::ComboBox::outlineColourId, theme::kViolet);
    presetBox_.onChange = [this] {
        const int selected = presetBox_.getSelectedId() - 1;
        if (selected >= 0 && selected < processor_.getNumPrograms()) processor_.setCurrentProgram(selected);
        syncPresetBox();
    };

    prevPresetBtn_.setComponentID("prevPreset");
    nextPresetBtn_.setComponentID("nextPreset");
    prevPresetBtn_.setTitle("Previous preset");
    nextPresetBtn_.setTitle("Next preset");
    prevPresetBtn_.setTooltip("Previous preset");
    nextPresetBtn_.setTooltip("Next preset");
    prevPresetBtn_.onClick = [this] { presetBrowser_.step(processor_.presetName(), -1); };
    nextPresetBtn_.onClick = [this] { presetBrowser_.step(processor_.presetName(), 1); };

    viewToggleBtn_.setComponentID("viewToggle");
    viewToggleBtn_.setTitle("Advanced controls");
    viewToggleBtn_.setTooltip("Show the essential controls or every sound design control.");
    viewToggleBtn_.onClick = [this] { setAdvancedView(!isAdvancedView()); };
    styleTab(kickTab_, "page_kick");
    styleTab(effectsTab_, "page_fx");
    kickTab_.onClick = [this] { setPage(Page::kick); };
    effectsTab_.onClick = [this] { setPage(Page::effects); };

    std::ranges::for_each(std::array<juce::Component*, 6>{
        &presetBox_, &prevPresetBtn_, &nextPresetBtn_, &viewToggleBtn_, &kickTab_, &effectsTab_},
        [this](juce::Component* component) { addAndMakeVisible(component); });

    viewToggleBtn_.setColour(juce::TextButton::buttonOnColourId, theme::kViolet);
    suiteBar_.bind({
        [this] { processor_.undo(); suiteBar_.refresh(); },
        [this] { processor_.redo(); suiteBar_.refresh(); },
        [this] { processor_.selectAbSlot(0); suiteBar_.refresh(); syncPresetBox(); },
        [this] { processor_.selectAbSlot(1); suiteBar_.refresh(); syncPresetBox(); },
        [this] { processor_.copyAbSlot(true); suiteBar_.refresh(); syncPresetBox(); },
        [this] { processor_.copyAbSlot(false); suiteBar_.refresh(); syncPresetBox(); },
        [this] { return processor_.canUndo(); },
        [this] { return processor_.canRedo(); },
        [this] { return processor_.abSlot(); },
        [this] { return processor_.renderHitToTemporaryWav(); },
        [this] {
            if (patchBrowser_ != nullptr) patchBrowser_->setVisible(false);
            if (settingsDialog_ != nullptr) settingsDialog_->setVisible(false);
            presetBrowser_.setVisible(!presetBrowser_.isVisible());
            if (presetBrowser_.isVisible()) presetBrowser_.toFront(false);
            resized();
        },
        [this] { processor_.triggerPanic(); },
        [this] { togglePatchLibrary(); },
        [this] { toggleExtendedSettings(); }
    });
    presetBrowser_.captureState = [this] { return processor_.captureSoundState(); };
    presetBrowser_.loadFactory = [this](int index) {
        processor_.setCurrentProgram(index);
        syncPresetBox();
    };
    presetBrowser_.loadUser = [this](const juce::MemoryBlock& state, const juce::String& name) {
        processor_.applySoundState(state, name);
        syncPresetBox();
    };
    presetBrowser_.onSave = [this](const juce::String& name) {
        processor_.setUserPreset(name);
        syncPresetBox();
    };
    addAndMakeVisible(suiteBar_);
    suite::ToolbarTheme barTheme;
    barTheme.bg = theme::kSteel;
    barTheme.surface = theme::kInk;
    barTheme.border = theme::kEdge;
    barTheme.ink = theme::kText;
    barTheme.muted = theme::kTextDim;
    barTheme.accent = theme::kViolet;
    barTheme.ok = theme::kMint;
    barTheme.warn = theme::kCoral;
    hoverInfoBar_.setTheme(barTheme);
    hoverInfoBar_.setComponentID("hoverInfoBar");
    hoverInfoBar_.setVisible(processor_.extendedSettings().hoverBarEnabled);
    addAndMakeVisible(hoverInfoBar_);
    addChildComponent(presetBrowser_);
    synthPanel_.addMouseListener(this, false);
    effectsPanel_.addMouseListener(this, false);
    setPage(Page::kick);
    juce::StringArray bound;
    const auto bindActions = [this, &bound](auto&& self, juce::Component& component) -> void {
        if (auto* button = dynamic_cast<suite::MidiActionButton*>(&component)) {
            const auto id = button->getComponentID();
            if (processor_.routing().hasAction(id) && !bound.contains(id)) {
                actionBindings_.push_back(std::make_unique<MidiActionBinding>(*button, processor_.routing()));
                bound.add(id);
            }
        }
        for (auto* child : component.getChildren()) self(self, *child);
    };
    bindActions(bindActions, *this);
    bindActions(bindActions, synthPanel_);
    bindActions(bindActions, effectsPanel_);
    setSize(kEditorWidth, kEditorHeight);
    startTimerHz(30);
    syncPresetBox();
}

OpenEdmKickEditor::~OpenEdmKickEditor() {
    stopTimer();
    juce::PopupMenu::dismissAllActiveMenus();
    synthPanel_.removeMouseListener(this);
    effectsPanel_.removeMouseListener(this);
    workspace_.setViewedComponent(nullptr);
    setLookAndFeel(nullptr);
}

bool OpenEdmKickEditor::performMidiAction(const juce::String& id) {
    if (id == "dragHit") {
        const auto file = processor_.renderHitToTemporaryWav();
        if (file.existsAsFile()) file.revealToUser();
        return true;
    }
    const auto find = [&id](auto&& self, juce::Component& component) -> juce::Button* {
        if (component.getComponentID() == id) return dynamic_cast<juce::Button*>(&component);
        for (auto* child : component.getChildren()) if (auto* button = self(self, *child)) return button;
        return nullptr;
    };
    auto* button = find(find, *this);
    if (button == nullptr) button = find(find, synthPanel_);
    if (button == nullptr) button = find(find, effectsPanel_);
    if (button == nullptr) return false;
    if (button->isEnabled() && button->onClick) button->onClick();
    return true;
}

void OpenEdmKickEditor::mouseDown(const juce::MouseEvent& event) {
    if (event.mods.isPopupMenu() || event.mods.isAltDown())
        processor_.routing().showAllParametersMenu(*this);
}

void OpenEdmKickEditor::timerCallback() {
    processor_.dispatchMidiActions();
    processor_.syncLatencyIfNeeded();
    syncPresetBox();
    suiteBar_.refresh();
    updateHoverInfo();
    if (std::abs(processor_.displayBeatPhase.load(std::memory_order_relaxed) - lastDrawnBeat_) > 0.0001f)
        repaint(12, 6, 58, 60);
}

void OpenEdmKickEditor::updateHoverInfo() {
    if (!hoverInfoBar_.isVisible()) return;
    if (processor_.routing().isLearning()) {
        hoverInfoBar_.setInfo(processor_.routing().learningDisplayName(), {}, -1, false, true,
                              "Listening for incoming MIDI CC (Esc or click banner to cancel)");
        return;
    }
    auto* under = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    if (under == nullptr || !isParentOf(under)) {
        hoverInfoBar_.clearInfo();
        return;
    }
    for (auto* c = under; c != nullptr && c != this; c = c->getParentComponent()) {
        const auto id = c->getComponentID();
        if (auto* param = processor_.parameters.getParameter(id)) {
            const float val = processor_.routing().displayValue(id);
            const auto formatted = param->getText(param->convertTo0to1(val), 48);
            const int cc = processor_.routing().assignment(id);
            const bool locked = processor_.routing().isLocked(id);
            const bool learning = processor_.routing().isLearning(id);
            juce::String tip;
            if (auto* tc = dynamic_cast<juce::SettableTooltipClient*>(c)) tip = tc->getTooltip();
            hoverInfoBar_.setInfo(param->getName(64), formatted, cc, locked, learning, tip);
            return;
        }
        if (auto* tc = dynamic_cast<juce::SettableTooltipClient*>(c); tc != nullptr && tc->getTooltip().isNotEmpty()) {
            const auto title = c->getTitle().isNotEmpty() ? c->getTitle() : c->getName();
            const int cc = processor_.routing().actionAssignment(id);
            const bool learning = processor_.routing().isLearningAction(id);
            hoverInfoBar_.setInfo(title, {}, cc, false, learning, tc->getTooltip());
            return;
        }
    }
    hoverInfoBar_.clearInfo();
}

bool OpenEdmKickEditor::isInterestedInFileDrag(const juce::StringArray& files) {
    for (const auto& path : files) {
        const auto ext = juce::File(path).getFileExtension().toLowerCase();
        if (ext == ".oekpreset" || ext == ".fxp" || ext == ".zip") return true;
    }
    return false;
}

void OpenEdmKickEditor::filesDropped(const juce::StringArray& files, int, int) {
    for (const auto& path : files) {
        if (processor_.importPatchFile(juce::File(path))) {
            syncPresetBox();
            if (patchBrowser_ != nullptr) patchBrowser_->reload();
        }
    }
}

void OpenEdmKickEditor::togglePatchLibrary() {
    presetBrowser_.setVisible(false);
    if (settingsDialog_ != nullptr) settingsDialog_->setVisible(false);
    if (patchBrowser_ == nullptr) {
        suite::PatchBrowserComponent::Callbacks cb;
        cb.onLoadPatch = [this](const suite::PatchRecord& rec) {
            processor_.loadPatchRecord(rec);
            syncPresetBox();
        };
        cb.onAutoAudition = [this] { processor_.triggerAudition(); };
        cb.onSavePatch = [this](const juce::String& name, const juce::String&) {
            processor_.saveCurrentPatchToUserBank(name);
            syncPresetBox();
            if (patchBrowser_ != nullptr) patchBrowser_->reload();
        };
        cb.onSavePatchAs = cb.onSavePatch;
        cb.onRevertPatch = [this] { processor_.revertToSavedPatch(); syncPresetBox(); };
        cb.onInitPatch = [this] { processor_.initDefaultPatch(); syncPresetBox(); };
        cb.onMutatePatch = [this](float amt) { processor_.mutateCurrentPatch(amt); syncPresetBox(); };
        cb.onCopyPatch = [this] { processor_.copyPatchToClipboard(); };
        cb.onPastePatch = [this] { processor_.pastePatchFromClipboard(); syncPresetBox(); };
        cb.onImportFiles = [this] {
            fileChooser_ = std::make_unique<juce::FileChooser>("Import openKicker Presets / Pack", juce::File(), "*.oekpreset;*.fxp;*.zip");
            const juce::Component::SafePointer<OpenEdmKickEditor> safeThis(this);
            fileChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                      | juce::FileBrowserComponent::canSelectMultipleItems,
                [safeThis](const juce::FileChooser& fc) {
                    if (safeThis == nullptr) return;
                    std::ranges::for_each(fc.getResults(), [safeThis](const juce::File& f) {
                        safeThis->processor_.importPatchFile(f);
                    });
                    safeThis->syncPresetBox();
                    if (safeThis->patchBrowser_ != nullptr) safeThis->patchBrowser_->reload();
                });
        };
        cb.onExportZip = [this] {
            fileChooser_ = std::make_unique<juce::FileChooser>("Export openKicker Patch Pack (.zip)", juce::File(), "*.zip");
            const juce::Component::SafePointer<OpenEdmKickEditor> safeThis(this);
            fileChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                [safeThis](const juce::FileChooser& fc) {
                    if (safeThis == nullptr) return;
                    const auto dest = fc.getResult();
                    if (dest != juce::File()) safeThis->processor_.exportPatchPackZip(dest);
                });
        };
        cb.onCreateUserBank = [this](const juce::String& n) {
            processor_.createUserPatchBank(n);
            if (patchBrowser_ != nullptr) patchBrowser_->reload();
        };
        cb.onRenameUserBank = [this](const juce::String& id, const juce::String& n) {
            processor_.renameUserPatchBank(id, n);
            if (patchBrowser_ != nullptr) patchBrowser_->reload();
        };
        cb.onDuplicateUserBank = [this](const juce::String& id) {
            processor_.duplicateUserPatchBank(id);
            if (patchBrowser_ != nullptr) patchBrowser_->reload();
        };
        cb.onDeleteUserBank = [this](const juce::String& id) {
            processor_.deleteUserPatchBank(id);
            if (patchBrowser_ != nullptr) patchBrowser_->reload();
        };
        cb.onClose = [this] { resized(); };
        patchBrowser_ = std::make_unique<suite::PatchBrowserComponent>(processor_.patchManager(), std::move(cb));
        patchBrowser_->setComponentID("patchLibraryOverlay");
        addChildComponent(*patchBrowser_);
    }
    const bool show = !patchBrowser_->isVisible();
    if (show) {
        processor_.refreshPatchBanks();
        patchBrowser_->reload();
    }
    patchBrowser_->setVisible(show);
    if (show) patchBrowser_->toFront(true);
    resized();
}

void OpenEdmKickEditor::toggleExtendedSettings() {
    presetBrowser_.setVisible(false);
    if (patchBrowser_ != nullptr) patchBrowser_->setVisible(false);
    if (settingsDialog_ == nullptr) {
        suite::HardwareRomInfo hw;
        hw.isHardwareEmulator = false;
        suite::ExtendedSettingsDialog::Callbacks cb;
        cb.onSettingsChanged = [this](const suite::ExtendedSettings& s) {
            processor_.applyExtendedSettings(s);
            setWantsKeyboardFocus(s.qwertyCaptureEnabled);
            hoverInfoBar_.setVisible(s.hoverBarEnabled);
            resized();
        };
        cb.onSaveDefaults = [this] {
            processor_.extendedSettings().saveDefaults("openEDMKick");
        };
        cb.onClose = [this] { resized(); };
        // Hide the controls whose settings openKicker does not read.
        const suite::ExtendedSettingsCapabilities caps{ .showQuality = false, .showSafetyBuffer = false,
            .showTurboMidi = false, .showMulticore = false, .showOpenGl = false, .showAftertouch = false,
            .showMpe = false, .showMacros = false, .showVoiceControls = false, .showVoiceSpread = false,
            .showAuthenticDac = false, .showScrollWheel = false, .showTooltips = false, .showKeyboard = false,
            .showPostFxTab = false };
        settingsDialog_ = std::make_unique<suite::ExtendedSettingsDialog>(
            processor_.extendedSettings(), nullptr, &processor_.mtsClient(), hw, std::move(cb), "openKicker", caps);
        settingsDialog_->setComponentID("extendedSettingsOverlay");
        addChildComponent(*settingsDialog_);
    }
    const bool show = !settingsDialog_->isVisible();
    settingsDialog_->setVisible(show);
    if (show) settingsDialog_->toFront(true);
    resized();
}

void OpenEdmKickEditor::syncPresetBox() {
    const auto shown = processor_.presetDisplayName();
    if (presetBox_.getText() != shown) presetBox_.setText(shown, juce::dontSendNotification);
}

bool OpenEdmKickEditor::keyPressed(const juce::KeyPress& key) {
    if (key == juce::KeyPress::escapeKey) {
        if (patchBrowser_ != nullptr && patchBrowser_->isVisible() && patchBrowser_->clearSearchIfNotEmpty())
            return true;
        if (presetBrowser_.isVisible() && presetBrowser_.clearSearchIfNotEmpty())
            return true;
        bool closed = false;
        if (patchBrowser_ != nullptr && patchBrowser_->isVisible()) { patchBrowser_->setVisible(false); closed = true; }
        if (settingsDialog_ != nullptr && settingsDialog_->isVisible()) { settingsDialog_->setVisible(false); closed = true; }
        if (presetBrowser_.isVisible()) { presetBrowser_.setVisible(false); closed = true; }
        if (closed) {
            resized();
            return true;
        }
    }
    if (hasActiveTextEditor(*this)) return false;
    const int code = key.getKeyCode();
    if (key.getModifiers().isCommandDown() && (code == 'z' || code == 'Z')) {
        if (key.getModifiers().isShiftDown()) processor_.redo();
        else processor_.undo();
        suiteBar_.refresh();
        syncPresetBox();
        return true;
    }
    return false;
}

void OpenEdmKickEditor::setAdvancedView(bool advanced) {
    synthPanel_.setAdvancedMode(advanced);
    effectsPanel_.setAdvancedMode(advanced);
    viewToggleBtn_.setToggleState(advanced, juce::dontSendNotification);
    workspace_.setViewPosition(0, 0);
    resized();
    repaint();
}

void OpenEdmKickEditor::setPage(Page page) {
    if (presetBrowser_.isVisible()) presetBrowser_.setVisible(false);
    page_ = page;
    juce::Component* panels[]{ &synthPanel_, &effectsPanel_ };
    workspace_.setViewedComponent(panels[static_cast<int>(page)], false);
    workspace_.setViewPosition(0, 0);
    viewToggleBtn_.setVisible(true);
    kickTab_.setToggleState(page == Page::kick, juce::dontSendNotification);
    effectsTab_.setToggleState(page == Page::effects, juce::dontSendNotification);
    resized(); repaint();
}

void OpenEdmKickEditor::paint(juce::Graphics& g) {
    g.fillAll(theme::kInk);
    g.setColour(theme::kSteel);
    g.fillRect(0, 0, getWidth(), 72);
    lastDrawnBeat_ = processor_.displayBeatPhase.load(std::memory_order_relaxed);
    if (kickArtwork_ != nullptr) {
        const float pulse = std::exp(-5.0f * lastDrawnBeat_);
        const float size = 44.0f + 12.0f * pulse;
        const auto drum = juce::Rectangle<float>(size, size).withCentre({41.0f, 36.0f});
        kickArtwork_->drawWithin(g, drum, juce::RectanglePlacement::centred, 0.83f + 0.17f * pulse);
    }
    g.setColour(theme::kText);
    const juce::Font titleFont(juce::FontOptions(26.0f, juce::Font::bold));
    g.setFont(titleFont);
    const int titleWidth = juce::GlyphArrangement::getStringWidthInt(titleFont, "openKicker");
    g.drawText("openKicker", 72, 12, titleWidth + 2, 30, juce::Justification::centredLeft);
    g.setColour(theme::kTextDim);
    g.setFont(juce::FontOptions(13.0f));
    g.drawText("Tuned drum synthesizer", 73, 40, 175, 18, juce::Justification::centredLeft);
    g.setColour(theme::kText.withAlpha(0.85f));
    g.setFont(juce::FontOptions(13.5f, juce::Font::bold));
    auto presetLabel = presetBox_.getBounds().translated(3, -19).withHeight(18);
    g.drawText("Preset", presetLabel, juce::Justification::centredLeft);
}

void OpenEdmKickEditor::resized() {
    auto bounds = getLocalBounds().reduced(20, 0);
    auto header = bounds.removeFromTop(72).reduced(0, 9);
    auditionBtn_.setBounds(header.removeFromRight(122).withSizeKeepingCentre(122, 40));
    header.removeFromRight(20);
    nextPresetBtn_.setBounds(header.removeFromRight(40).removeFromBottom(40));
    header.removeFromRight(5);
    prevPresetBtn_.setBounds(header.removeFromRight(40).removeFromBottom(40));
    header.removeFromRight(6);
    presetBox_.setBounds(header.removeFromRight(std::min(310, header.getWidth() - 242)).removeFromBottom(40));

    auto nav = bounds.removeFromTop(60).reduced(0, 10);
    for (auto* tab : { &kickTab_, &effectsTab_ }) {
        tab->setBounds(nav.removeFromLeft(90));
        nav.removeFromLeft(4);
    }
    viewToggleBtn_.setBounds(nav.removeFromRight(164));
    suiteBar_.setBounds(bounds.removeFromTop(48).reduced(0, 4));
    if (hoverInfoBar_.isVisible()) {
        hoverInfoBar_.setBounds(bounds.removeFromBottom(suite::HoverInfoBar::kBarHeight));
        bounds.removeFromBottom(4);
    } else {
        bounds.removeFromBottom(8);
    }
    workspace_.setBounds(bounds);
    if (presetBrowser_.isVisible()) {
        auto browser = workspace_.getBounds().removeFromRight(std::min(420, workspace_.getWidth() - 24)).reduced(0, 8);
        browser.setHeight(std::min(460, browser.getHeight()));
        presetBrowser_.setBounds(browser);
        presetBrowser_.toFront(false);
    }
    if (patchBrowser_ != nullptr && patchBrowser_->isVisible()) {
        patchBrowser_->setBounds(getLocalBounds().reduced(20, 48));
        patchBrowser_->toFront(false);
    }
    if (settingsDialog_ != nullptr && settingsDialog_->isVisible()) {
        settingsDialog_->setBounds(getLocalBounds().reduced(28, 48));
        settingsDialog_->toFront(false);
    }
    auto* panel = workspace_.getViewedComponent();
    if (panel == nullptr) return;
    int contentHeight = 528;
    if (page_ == Page::kick && isAdvancedView()) contentHeight = 1260;
    if (page_ == Page::effects) contentHeight = isAdvancedView() ? 920 : 560;
    const bool scroll = bounds.getHeight() < contentHeight;
    panel->setSize(bounds.getWidth() - (scroll ? workspace_.getScrollBarThickness() : 0),
                   std::max(bounds.getHeight(), contentHeight));
}

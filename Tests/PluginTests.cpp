#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Presets.h"

#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <chrono>
#include <cstdlib>
#include <numeric>
#include <numbers>
#include <new>
#include <ranges>
#include <ranges>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

namespace {
thread_local size_t* callbackAllocations = nullptr;
}

void* operator new(std::size_t bytes) {
    if (callbackAllocations != nullptr) ++*callbackAllocations;
    if (auto* memory = std::malloc(std::max<size_t>(bytes, 1))) return memory;
    throw std::bad_alloc();
}
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }

namespace {
class TestPlayHead final : public juce::AudioPlayHead {
public:
    bool playing = false;
    double bpm = 128.0;
    double ppq = 0.0;

    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo info;
        info.setBpm(bpm);
        info.setTimeSignature(juce::AudioPlayHead::TimeSignature{ 4, 4 });
        info.setIsPlaying(playing);
        info.setPpqPosition(ppq);
        return info;
    }
};

void setParam(OpenEdmKickProcessor& processor, const juce::String& id, float value) {
    auto* parameter = processor.parameters.getParameter(id);
    REQUIRE(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

juce::Component* findId(juce::Component& root, const juce::String& id) {
    if (root.getComponentID() == id) return &root;
    for (auto* child : root.getChildren())
        if (auto* found = findId(*child, id)) return found;
    return nullptr;
}

void checkInteractiveTargets(juce::Component& component) {
    for (auto* child : component.getChildren()) {
        if (!child->isVisible()) continue;
        if (auto* button = dynamic_cast<juce::TextButton*>(child)) {
            INFO(button->getButtonText());
            CHECK(button->getHeight() >= 40);
            CHECK(button->getWidth() >= 40);
            const juce::Font face(juce::FontOptions(15.0f, juce::Font::bold));
            CHECK(juce::GlyphArrangement::getStringWidthInt(face, button->getButtonText()) <= button->getWidth() - 8);
            CHECK(button->getLookAndFeel().getTextButtonFont(*button, button->getHeight()).getHeight() >= 14.0f);
        }
        checkInteractiveTargets(*child);
    }
}
} // namespace

using Catch::Matchers::WithinAbs;

TEST_CASE("Body model controls survive a session and factory presets reset them", "[plugin][synth]") {
    OpenEdmKickProcessor source;
    setParam(source, "body_model", 2.0f);
    setParam(source, "body_color", 0.8f);
    setParam(source, "body_fold", 0.6f);
    setParam(source, "body_damping", 0.7f);
    juce::MemoryBlock saved;
    source.getStateInformation(saved);
    OpenEdmKickProcessor restored;
    restored.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    const auto settings = restored.currentSynthSettings();
    REQUIRE(settings.bodyModel == openedmkick::core::KickBodyModel::fm);
    REQUIRE_THAT(settings.bodyColor, WithinAbs(0.8f, 0.001f));
    REQUIRE_THAT(settings.bodyFold, WithinAbs(0.6f, 0.001f));
    REQUIRE_THAT(settings.bodyDamping, WithinAbs(0.7f, 0.001f));
    restored.setCurrentProgram(0);
    REQUIRE(restored.currentSynthSettings().bodyModel == openedmkick::core::KickBodyModel::classic);
    REQUIRE_THAT(restored.currentSynthSettings().bodyFold, WithinAbs(0.0f, 0.001f));
}

TEST_CASE("Older sessions default to the original body sound", "[plugin][synth]") {
    OpenEdmKickProcessor processor;
    auto legacy = processor.parameters.copyState();
    for (const auto* id : {"body_model", "body_color", "body_fold", "body_damping", "body_model_extra", "body_detail", "sub_tail_ms", "box_cut_db"})
        legacy.removeChild(legacy.getChildWithProperty("id", id), nullptr);
    setParam(processor, "body_model", 5.0f);
    setParam(processor, "body_fold", 1.0f);
    setParam(processor, "box_cut_db", 12.0f);
    juce::MemoryBlock saved;
    juce::AudioProcessor::copyXmlToBinary(*legacy.createXml(), saved);
    processor.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    const auto settings = processor.currentSynthSettings();
    REQUIRE(settings.bodyModel == openedmkick::core::KickBodyModel::classic);
    REQUIRE_THAT(settings.bodyFold, WithinAbs(0.0f, 0.001f));
    REQUIRE_THAT(settings.bodyDamping, WithinAbs(0.0f, 0.001f));
    REQUIRE_THAT(settings.boxCutDb, WithinAbs(0.0f, 0.001f));
}

TEST_CASE("The selected body model changes the MIDI-triggered plugin output", "[plugin][synth]") {
    const auto render = [](float model) {
        OpenEdmKickProcessor processor;
        processor.prepareToPlay(48000.0, 4096);
        setParam(processor, "body_model", model);
        setParam(processor, "body_color", 0.9f);
        juce::AudioBuffer<float> audio(2, 4096);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
        processor.processBlock(audio, midi);
        return std::vector<float>(audio.getReadPointer(0), audio.getReadPointer(0) + audio.getNumSamples());
    };
    const auto classic = render(0.0f);
    const auto fm = render(2.0f);
    double difference = 0.0;
    std::ranges::for_each(std::views::iota(size_t{0}, classic.size()), [&](size_t i) {
        difference += std::abs(classic[i] - fm[i]);
    });
    REQUIRE(difference > 1.0);
}

TEST_CASE("Additional kick models and sub tail restore without changing the original model automation", "[plugin][synth]") {
    OpenEdmKickProcessor source;
    REQUIRE(source.parameters.getParameter("body_model")->getNumSteps() == 6);
    setParam(source, "body_model_extra", 2.0f);
    setParam(source, "body_detail", 0.8f);
    setParam(source, "sub_tail_ms", 700.0f);
    auto settings = source.currentSynthSettings();
    REQUIRE(settings.bodyModel == openedmkick::core::KickBodyModel::crossFm);
    REQUIRE_THAT(settings.bodyDetail, WithinAbs(0.8f, 0.001f));
    REQUIRE_THAT(settings.subTailMs, WithinAbs(700.0f, 0.1f));
    juce::MemoryBlock saved;
    source.getStateInformation(saved);
    OpenEdmKickProcessor restored;
    restored.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE(restored.currentSynthSettings().bodyModel == openedmkick::core::KickBodyModel::crossFm);
    REQUIRE_THAT(restored.currentSynthSettings().subTailMs, WithinAbs(700.0f, 0.1f));
    restored.setCurrentProgram(0);
    REQUIRE(restored.currentSynthSettings().bodyModel == openedmkick::core::KickBodyModel::classic);
    REQUIRE_THAT(restored.currentSynthSettings().subTailMs, WithinAbs(0.0f, 0.1f));
}

TEST_CASE("New kick models do not allocate while processing MIDI audio", "[plugin][synth][realtime]") {
    std::ranges::for_each(std::views::iota(1, 10), [](int model) {
        OpenEdmKickProcessor processor;
        processor.prepareToPlay(48000.0, 512);
        setParam(processor, "body_model_extra", static_cast<float>(model));
        juce::AudioBuffer<float> audio(2, 512);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
        size_t allocations = 0;
        callbackAllocations = &allocations;
        processor.processBlock(audio, midi);
        callbackAllocations = nullptr;
        CAPTURE(model);
        REQUIRE(allocations == 0);
        REQUIRE(audio.getMagnitude(0, 512) > 0.001f);
    });
    std::ranges::for_each(std::array{ 4, 5 }, [](int click) {
        OpenEdmKickProcessor processor;
        processor.prepareToPlay(48000.0, 512);
        setParam(processor, "click_type", static_cast<float>(click));
        setParam(processor, "click_level", 0.9f);
        juce::AudioBuffer<float> audio(2, 512);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
        size_t allocations = 0;
        callbackAllocations = &allocations;
        processor.processBlock(audio, midi);
        callbackAllocations = nullptr;
        CAPTURE(click);
        REQUIRE(allocations == 0);
        REQUIRE(audio.getMagnitude(0, 512) > 0.001f);
    });
}

TEST_CASE("Box cut attenuates 330 Hz mid-boxiness and persists through plugin state", "[plugin][synth][boxcut]") {
    const auto measure330Hz = [](float cutDb, float subLevel) {
        OpenEdmKickProcessor processor;
        processor.prepareToPlay(48000.0, 4096);
        processor.setZeroLatencyMode(true);
        setParam(processor, "limiter_enabled", 0.0f);
        setParam(processor, "body_model_extra", 7.0f);
        setParam(processor, "body_color", 0.85f);
        setParam(processor, "sub_level", subLevel);
        setParam(processor, "click_level", 0.0f);
        setParam(processor, "box_cut_db", cutDb);
        juce::AudioBuffer<float> audio(2, 4096);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
        processor.processBlock(audio, midi);
        const double coeff = 2.0 * std::cos(2.0 * std::numbers::pi * 330.0 / 48000.0);
        double s1 = 0.0;
        double s2 = 0.0;
        std::ranges::for_each(std::views::iota(0, audio.getNumSamples()), [&](int i) {
            const double s0 = static_cast<double>(audio.getSample(0, i)) + coeff * s1 - s2;
            s2 = s1;
            s1 = s0;
        });
        return std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - coeff * s1 * s2));
    };
    const double bodyDry330 = measure330Hz(0.0f, 0.0f);
    const double bodyCut330 = measure330Hz(12.0f, 0.0f);
    REQUIRE(bodyDry330 > 1.0);
    REQUIRE(bodyCut330 < bodyDry330 * 0.55);
    REQUIRE(measure330Hz(12.0f, 0.65f) < measure330Hz(0.0f, 0.65f) * 0.75);

    OpenEdmKickProcessor source;
    setParam(source, "box_cut_db", 12.0f);
    setParam(source, "decay_ms", 2200.0f);
    setParam(source, "sub_tail_ms", 2400.0f);
    juce::MemoryBlock state;
    source.getStateInformation(state);
    OpenEdmKickProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE_THAT(restored.currentSynthSettings().boxCutDb, WithinAbs(12.0f, 0.05f));
    REQUIRE_THAT(restored.currentSynthSettings().decayMs, WithinAbs(2200.0f, 1.0f));
    REQUIRE_THAT(restored.currentSynthSettings().subTailMs, WithinAbs(2400.0f, 1.0f));
    restored.setCurrentProgram(0);
    REQUIRE_THAT(restored.currentSynthSettings().boxCutDb, WithinAbs(0.0f, 0.001f));
}



TEST_CASE("Host play does not invent notes", "[plugin]") {
    OpenEdmKickProcessor processor;
    processor.prepareToPlay(48000.0, 512);
    setParam(processor, "clock_sync", 1.0f);
    TestPlayHead playHead;
    playHead.playing = true;
    processor.setPlayHead(&playHead);

    juce::AudioBuffer<float> buffer(2, 1024);
    juce::MidiBuffer midi;
    processor.processBlock(buffer, midi);
    float playingEnergy = 0.0f;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        playingEnergy += std::abs(buffer.getSample(0, sample));
    REQUIRE_THAT(playingEnergy, WithinAbs(0.0f, 1.0e-4f));

    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
    processor.processBlock(buffer, midi);
    float noted = 0.0f;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        noted += std::abs(buffer.getSample(0, sample));
    REQUIRE(noted > 1.0f);
    processor.setPlayHead(nullptr);
}

TEST_CASE("Host Sync renders the Drag hit at the host tempo", "[plugin][clock]") {
    // A reverse that ends on the beat makes the hit length follow the tempo.
    TestPlayHead host;
    host.bpm = 140.0;
    OpenEdmKickProcessor synced;
    synced.prepareToPlay(48000.0, 512);
    synced.setPlayHead(&host);
    setParam(synced, "clock_sync", 1.0f);
    setParam(synced, "tempo_bpm", 128.0f);
    setParam(synced, "reverse_on", 1.0f);
    juce::AudioBuffer<float> buffer(2, 512);
    juce::MidiBuffer midi;
    synced.processBlock(buffer, midi);
    synced.setPlayHead(nullptr);

    OpenEdmKickProcessor manual;
    setParam(manual, "clock_sync", 0.0f);
    setParam(manual, "tempo_bpm", 140.0f);
    setParam(manual, "reverse_on", 1.0f);
    juce::AudioBuffer<float> fromHost;
    juce::AudioBuffer<float> fromDial;
    REQUIRE(synced.renderCurrentHit(fromHost));
    REQUIRE(manual.renderCurrentHit(fromDial));
    CHECK(fromHost.getNumSamples() == fromDial.getNumSamples());
}

TEST_CASE("The SVG pulse follows host seeks, tempo and stop, and runs on the standalone clock", "[plugin][clock]") {
    juce::ScopedJuceInitialiser_GUI gui;
    TestPlayHead host;
    host.playing = true;
    host.bpm = 120;
    OpenEdmKickProcessor processor;
    processor.prepareToPlay(48000, 240);
    processor.setPlayHead(&host);
    juce::AudioBuffer<float> buffer(2, 240);
    juce::MidiBuffer midi;
    processor.processBlock(buffer, midi);
    CHECK_THAT(processor.displayBeatPhase.load(), WithinAbs(239.0 / 24000, 0.0001));
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    const juce::Rectangle<int> badge(12, 6, 58, 60);
    const auto downbeat = editor->createComponentSnapshot(badge);
    host.ppq = 8.5;
    host.bpm = 60;
    processor.processBlock(buffer, midi);
    const auto offbeat = editor->createComponentSnapshot(badge);
    int changedPixels = 0;
    for (int x = 0; x < badge.getWidth(); ++x)
        for (int y = 0; y < badge.getHeight(); ++y)
            if (downbeat.getPixelAt(x, y) != offbeat.getPixelAt(x, y)) ++changedPixels;
    CHECK(changedPixels > 100);
    CHECK_THAT(processor.displayBeatPhase.load(), WithinAbs(0.5 + 239.0 / 48000, 0.0001));
    host.ppq = -0.75;
    processor.processBlock(buffer, midi);
    const float phase = processor.displayBeatPhase.load();
    CHECK_THAT(phase, WithinAbs(0.25 + 239.0 / 48000, 0.0001));
    host.playing = false;
    processor.processBlock(buffer, midi);
    CHECK(processor.displayBeatPhase.load() == phase);
    processor.setPlayHead(nullptr);
    processor.processBlock(buffer, midi);
    CHECK(processor.displayBeatPhase.load() != phase);
}

TEST_CASE("Editor shows the new sound pages and current MIDI note", "[plugin][ui]") {
#if JUCE_LINUX
    if (std::getenv("DISPLAY") == nullptr) SKIP("Native editor requires a display");
#endif
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    processor.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> buffer(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 69, 1.0f), 0);
    processor.processBlock(buffer, midi);

    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    REQUIRE(editor != nullptr);
    REQUIRE(editor->getWidth() == 1080);
    REQUIRE(editor->getHeight() == 764);
    auto* kickEditor = dynamic_cast<OpenEdmKickEditor*>(editor.get());
    REQUIRE(kickEditor != nullptr);
    REQUIRE(processor.currentMidiNote() == 69);
    auto* audition = dynamic_cast<juce::TextButton*>(editor->findChildWithID("audition"));
    REQUIRE(audition != nullptr);
    const auto triggersBefore = processor.displayTriggerCount.load();
    audition->onClick();
    midi.clear();
    processor.processBlock(buffer, midi);
    REQUIRE(processor.displayTriggerCount.load() == triggersBefore + 1);
    REQUIRE(buffer.getMagnitude(0, 512) > 0.1f);
    REQUIRE_FALSE(kickEditor->isAdvancedView());
    auto* presets = dynamic_cast<juce::ComboBox*>(editor->findChildWithID("factoryPreset"));
    REQUIRE(presets != nullptr);
    dynamic_cast<suite::PresetBrowser*>(editor->findChildWithID("presetBrowser"))
        ->setDirectory(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("openkicker-no-presets"));
    CHECK(presets->getRootMenu()->getNumItems() == 8);
    presets->setSelectedId(openedmkick::presets::kFactoryProgramCount, juce::sendNotificationSync);
    REQUIRE(processor.getCurrentProgram() == openedmkick::presets::kFactoryProgramCount - 1);
    auto* next = dynamic_cast<juce::TextButton*>(editor->findChildWithID("nextPreset"));
    REQUIRE(next != nullptr);
    next->onClick();
    CHECK(processor.getCurrentProgram() == 0);
    CHECK(presets->getSelectedId() == 1);
    kickEditor->setAdvancedView(true);
    REQUIRE(kickEditor->isAdvancedView());
    kickEditor->setAdvancedView(false);
    REQUIRE_FALSE(kickEditor->isAdvancedView());
    kickEditor->setSize(900, 570);
    kickEditor->setAdvancedView(true);
    for (const auto* name : {"kick", "fx"}) {
        auto* tab = dynamic_cast<juce::TextButton*>(kickEditor->findChildWithID(juce::String("page_") + name));
        REQUIRE(tab != nullptr);
        tab->onClick();
        checkInteractiveTargets(*kickEditor);
    }
}

TEST_CASE("Dials and controls fit across supported window sizes", "[plugin][ui][layout]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    auto* native = dynamic_cast<OpenEdmKickEditor*>(editor.get());
    REQUIRE(native != nullptr);
    int dials = 0;
    const auto visit = [&](auto&& self, juce::Component& parent) -> void {
        std::vector<juce::Component*> shown;
        std::ranges::copy_if(parent.getChildren(), std::back_inserter(shown), [](auto* child) { return child->isVisible(); });
        std::ranges::for_each(shown, [&](juce::Component* child) {
            CAPTURE(parent.getComponentID(), child->getComponentID(), child->getName());
            CHECK(std::ranges::none_of(shown, [child](juce::Component* other) {
                return other != child && other->getBounds().intersects(child->getBounds());
            }));
            if (auto* slider = dynamic_cast<juce::Slider*>(child); slider != nullptr && slider->isRotary()) {
                const auto dial = slider->getLookAndFeel().getSliderLayout(*slider).sliderBounds;
                CHECK(std::min(dial.getWidth(), dial.getHeight()) >= 40);
                ++dials;
            }
            self(self, *child);
        });
    };
    const std::array<std::pair<bool, float>, 3> views{ { { false, 0.0f }, { false, 1.0f }, { true, 0.0f } } };
    for (const auto [width, height] : std::array{std::pair{900, 570}, std::pair{1080, 764}, std::pair{1600, 1280}}) {
        native->setSize(width, height);
        std::ranges::for_each(views, [&](const auto& view) {
            setParam(processor, "amp_enabled", view.second);
            native->setAdvancedView(view.first);
            std::ranges::for_each(std::array{ "kick", "fx" }, [&](const char* page) {
                CAPTURE(width, height, view.first, page);
                dynamic_cast<juce::TextButton*>(native->findChildWithID(juce::String("page_") + page))->onClick();
                visit(visit, *native);
                checkInteractiveTargets(*native);
            });
        });
    }
    CHECK(dials > 100);
}

TEST_CASE("The waveform redraws the full hit soon after a change", "[plugin][ui][waveform]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    openedmkick::ui::KickWaveformView view(processor);
    view.setSize(860, 98);
    const auto before = view.createComponentSnapshot(view.getLocalBounds());
    setParam(processor, "output_gain", -18.0f);
    juce::Thread::sleep(150);
    juce::Timer::callPendingTimersSynchronously();
    const auto after = view.createComponentSnapshot(view.getLocalBounds());
    const auto changed = std::ranges::count_if(std::views::iota(0, before.getWidth() * before.getHeight()), [&](int pixel) {
        const int x = pixel % before.getWidth();
        const int y = pixel / before.getWidth();
        return before.getPixelAt(x, y) != after.getPixelAt(x, y);
    });
    CHECK(changed > 200);
}

TEST_CASE("Every visible control shows the name its host parameter uses", "[plugin][ui][names]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    auto* native = dynamic_cast<OpenEdmKickEditor*>(editor.get());
    REQUIRE(native != nullptr);
    native->setAdvancedView(true);
    const auto words = [](const juce::String& text) {
        juce::StringArray tokens;
        tokens.addTokens(text.toLowerCase().replaceCharacter('-', ' '), " ", {});
        tokens.removeEmptyStrings();
        return tokens;
    };
    int named = 0;
    const auto visit = [&](auto&& self, juce::Component& parent) -> void {
        std::ranges::for_each(parent.getChildren(), [&](juce::Component* child) {
            if (!child->isVisible()) return;
            auto* parameter = processor.parameters.getParameter(child->getComponentID());
            if (parameter != nullptr && child->getName().isNotEmpty()) {
                const auto hostWords = words(parameter->getName(100));
                CAPTURE(child->getName(), parameter->getName(100));
                CHECK(std::ranges::all_of(words(child->getName()), [&](const juce::String& word) { return hostWords.contains(word); }));
                ++named;
            }
            self(self, *child);
        });
    };
    std::ranges::for_each(std::array{ "kick", "fx" }, [&](const char* page) {
        dynamic_cast<juce::TextButton*>(native->findChildWithID(juce::String("page_") + page))->onClick();
        visit(visit, *native);
    });
    CHECK(named > 40);
}



TEST_CASE("Kick settings that have no effect draw dim and say what turns them on", "[plugin][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    openedmkick::ui::KickSynthPanel kick(processor);
    kick.setSize(1040, 576);
    auto* ceiling = dynamic_cast<juce::Slider*>(findId(kick, "limiter_ceiling"));
    REQUIRE(ceiling != nullptr);
    CHECK(ceiling->getParentComponent()->getAlpha() == 1.0f);
    setParam(processor, "limiter_enabled", 0.0f);
    kick.refreshActivity();
    CHECK(ceiling->getParentComponent()->getAlpha() < 0.5f);
    CHECK(ceiling->getTooltip() == "Turn on Limiter to use Ceiling.");

    // Low cut filters in both modes, so Hold MIDI notes must not dim it.
    auto* lowCut = dynamic_cast<juce::Slider*>(findId(kick, "low_cut_hz"));
    REQUIRE(lowCut != nullptr);
    setParam(processor, "amp_enabled", 1.0f);
    kick.refreshActivity();
    CHECK(lowCut->getParentComponent()->getAlpha() == 1.0f);
}

TEST_CASE("Double-click returns every visible dial to its default", "[plugin][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    auto* native = dynamic_cast<OpenEdmKickEditor*>(editor.get());
    REQUIRE(native != nullptr);
    native->setAdvancedView(true);
    int dials = 0;
    const auto visit = [&](auto&& self, juce::Component& parent) -> void {
        std::ranges::for_each(parent.getChildren(), [&](juce::Component* child) {
            if (!child->isVisible()) return;
            auto* slider = dynamic_cast<juce::Slider*>(child);
            auto* parameter = processor.parameters.getParameter(child->getComponentID());
            if (slider != nullptr && parameter != nullptr) {
                CAPTURE(slider->getComponentID());
                CHECK(slider->isDoubleClickReturnEnabled());
                CHECK_THAT(slider->getDoubleClickReturnValue(),
                           WithinAbs(parameter->convertFrom0to1(parameter->getDefaultValue()), 0.0001));
                ++dials;
            }
            self(self, *child);
        });
    };
    std::ranges::for_each(std::array{ "kick", "fx" }, [&](const char* page) {
        auto* tab = dynamic_cast<juce::TextButton*>(native->findChildWithID(juce::String("page_") + page));
        REQUIRE(tab != nullptr);
        tab->onClick();
        visit(visit, *native);
    });
    CHECK(dials > 40);
}

TEST_CASE("MIDI input tracks pitch and octave, including notes from other channels", "[plugin][midi]") {
    OpenEdmKickProcessor processor;
    processor.prepareToPlay(48000.0, 512);
    setParam(processor, "limiter_enabled", 0.0f);

    juce::AudioBuffer<float> buffer(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(0)), 0);
    midi.addEvent(juce::MidiMessage::noteOff(3, 60), 20);
    processor.processBlock(buffer, midi);
    float silent = 0.0f;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        silent += std::abs(buffer.getSample(0, sample));
    REQUIRE_THAT(silent, WithinAbs(0.0f, 1.0e-5f));

    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(5, 69, 0.9f), 16);
    processor.processBlock(buffer, midi);
    float heard = 0.0f;
    for (int sample = 16; sample < buffer.getNumSamples(); ++sample)
        heard += std::abs(buffer.getSample(0, sample));
    REQUIRE(heard > 1.0f);
    REQUIRE(processor.currentMidiNote() == 69);
    REQUIRE_THAT(processor.displayMidiHz.load(), WithinAbs(110.0f, 0.001f));

    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(5, 57, 0.9f), 0);
    processor.processBlock(buffer, midi);
    REQUIRE(processor.currentMidiNote() == 57);
    REQUIRE_THAT(processor.displayMidiHz.load(), WithinAbs(55.0f, 0.001f));
}



TEST_CASE("Every float parameter reads back the text it shows", "[plugin][parameters]") {
    OpenEdmKickProcessor processor;
    const float position = GENERATE(0.0f, 0.13f, 0.5f, 0.77f, 1.0f);
    int checked = 0;
    std::ranges::for_each(processor.getParameters(), [&](juce::AudioProcessorParameter* parameter) {
        const auto* ranged = dynamic_cast<juce::AudioParameterFloat*>(parameter);
        if (ranged == nullptr) return;
        const auto text = parameter->getText(position, 64);
        CAPTURE(ranged->paramID, text);
        const float parsed = parameter->getValueForText(text);
        CHECK(parameter->getText(parsed, 64) == text);
        ++checked;
    });
    CHECK(checked > 40);
}



TEST_CASE("Output peak reads after the limiter and holds until the editor takes it", "[plugin][meter]") {
    OpenEdmKickProcessor processor;
    processor.prepareToPlay(48000.0, 4096);
    setParam(processor, "output_gain", 12.0f);
    juce::AudioBuffer<float> buffer(2, 4096);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
    processor.processBlock(buffer, midi);
    const float limited = processor.displayPeak.exchange(0.0f);
    CHECK_THAT(limited, WithinAbs(std::max(buffer.getMagnitude(0, 0, 4096), buffer.getMagnitude(1, 0, 4096)), 1.0e-6f));
    CHECK(limited > 0.5f);
    CHECK(limited <= juce::Decibels::decibelsToGain(-0.3f) + 1.0e-3f);
    CHECK(processor.displayPeak.exchange(0.0f) == 0.0f);

    setParam(processor, "limiter_enabled", 0.0f);
    processor.processBlock(buffer, midi);
    CHECK(processor.displayPeak.exchange(0.0f) > 1.0f);
}

TEST_CASE("MIDI CC21 activates the host-synced high-pass in the plug-in", "[plugin][midi][effects]") {
    const auto render = [](bool sendCc) {
        OpenEdmKickProcessor processor;
        processor.prepareToPlay(48000.0, 8192);
        setParam(processor, "limiter_enabled", 0.0f);
        juce::AudioBuffer<float> buffer(2, 8192);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 48, 1.0f), 0);
        if (sendCc) midi.addEvent(juce::MidiMessage::controllerEvent(1, 21, 127), 0);
        processor.processBlock(buffer, midi);
        std::vector<float> result(static_cast<size_t>(buffer.getNumSamples()));
        std::ranges::for_each(std::views::iota(0, buffer.getNumSamples()), [&](int sample) {
            result[static_cast<size_t>(sample)] = buffer.getSample(0, sample);
        });
        return result;
    };
    const auto dry = render(false);
    const auto synced = render(true);
    const double difference = std::inner_product(dry.begin(), dry.end(), synced.begin(), 0.0,
        std::plus<>(), [](float left, float right) { return std::abs(static_cast<double>(left - right)); });
    REQUIRE(difference > 10.0);
}

TEST_CASE("Factory bank covers the 8 club, trance, uplifting, and psy styles", "[plugin][presets]") {
    const auto& programs = openedmkick::presets::factoryPresets();
    const auto& fills = openedmkick::presets::fillBuildPresets();
    REQUIRE(programs.size() == static_cast<size_t>(openedmkick::presets::kFactoryProgramCount));
    REQUIRE(fills.empty());
    REQUIRE(std::string(programs.front().name) == "Uplifting / First Light");
    REQUIRE(std::string(programs[24].name) == "Trance / Peak Anthem");
    REQUIRE(std::string(programs[44].name) == "Club / Main Floor");
    REQUIRE(std::string(programs[64].name) == "Psy / Triplet");

    OpenEdmKickProcessor processor;
    REQUIRE(processor.getNumPrograms() == static_cast<int>(programs.size()));
    for (int index = 0; index < processor.getNumPrograms(); ++index) {
        processor.setCurrentProgram(index);
        REQUIRE(processor.getProgramName(index) == programs[static_cast<size_t>(index)].name);
    }

    processor.setCurrentProgram(0);
    const auto first = processor.currentSynthSettings();
    REQUIRE_THAT(first.bodyTone, WithinAbs(0.49f, 0.01f));
    REQUIRE(first.clickLevel <= 0.55f);

    const int last = processor.getNumPrograms() - 1;
    processor.setCurrentProgram(last);
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    OpenEdmKickProcessor restored;
    restored.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE(restored.getCurrentProgram() == last);
    REQUIRE(restored.presetName() == programs.back().name);
    REQUIRE_FALSE(restored.hasRestoredCustomState());
}

TEST_CASE("Hold MIDI notes swaps the one-shot tail for an editable envelope on the Kick page", "[plugin][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    openedmkick::ui::KickSynthPanel panel(processor);
    panel.setSize(860, 560);
    juce::TextButton* gate{};
    juce::Slider* sustain{};
    juce::Slider* hold{};
    for (auto* control : panel.getChildren()) {
        if (auto* input = dynamic_cast<juce::TextButton*>(control->findChildWithID("amp_enabled"))) gate = input;
        if (auto* input = dynamic_cast<juce::Slider*>(control->findChildWithID("amp_sustain"))) sustain = input;
        if (auto* input = dynamic_cast<juce::Slider*>(control->findChildWithID("hold_ms"))) hold = input;
    }
    REQUIRE(gate != nullptr);
    REQUIRE(sustain != nullptr);
    REQUIRE(hold != nullptr);
    for (bool gated : {true, false}) {
        gate->setToggleState(gated, juce::sendNotificationSync);
        gate->getToggleStateValue().getValueSource().sendChangeMessage(true);
        CHECK(processor.currentSynthSettings().ampEnabled == gated);
        CHECK(sustain->getParentComponent()->isVisible() == gated);
        CHECK(hold->getParentComponent()->isVisible() == !gated);
    }
}

TEST_CASE("A previous bank restores its saved sound as custom", "[plugin][presets][state]") {
    OpenEdmKickProcessor processor;
    auto legacy = processor.parameters.copyState();
    legacy.setProperty("presetCatalogVersion", 3, nullptr);
    legacy.setProperty("program", 12, nullptr);
    legacy.getChildWithProperty("id", "decay_ms").setProperty("value", 347.0f, nullptr);
    juce::MemoryBlock saved;
    juce::AudioProcessor::copyXmlToBinary(*legacy.createXml(), saved);
    processor.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE(processor.hasRestoredCustomState());
    REQUIRE_THAT(processor.currentSynthSettings().decayMs, WithinAbs(347.0f, 0.01f));
}

TEST_CASE("Presets keep their name and edit marker through undo, A/B and the session", "[plugin][presets][state]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    CHECK(processor.presetName() == "Uplifting / First Light");
    CHECK_FALSE(processor.isPresetEdited());
    auto* decay = processor.parameters.getParameter("decay_ms");
    decay->beginChangeGesture();
    decay->setValueNotifyingHost(decay->convertTo0to1(640.0f));
    decay->endChangeGesture();
    CHECK(processor.isPresetEdited());
    REQUIRE(processor.undo());
    CHECK_FALSE(processor.isPresetEdited());

    REQUIRE(processor.applySoundState(processor.captureSoundState(), "Zed Kick"));
    CHECK(processor.presetName() == "Zed Kick");
    setParam(processor, "decay_ms", 300.0f);
    CHECK(processor.isPresetEdited());
    processor.selectAbSlot(1);
    CHECK(processor.presetName() == "Uplifting / First Light");
    CHECK_FALSE(processor.isPresetEdited());
    processor.selectAbSlot(0);
    CHECK(processor.presetName() == "Zed Kick");
    CHECK(processor.isPresetEdited());

    juce::MemoryBlock session;
    processor.getStateInformation(session);
    OpenEdmKickProcessor restored;
    restored.setStateInformation(session.getData(), static_cast<int>(session.getSize()));
    CHECK(restored.presetName() == "Zed Kick");
    CHECK(restored.isPresetEdited());
    restored.setCurrentProgram(3);
    CHECK(restored.presetName() == restored.getProgramName(3));
    CHECK_FALSE(restored.isPresetEdited());
}

TEST_CASE("Restoring a session saved on slot B keeps undo isolated from slot A", "[plugin][presets]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    setParam(processor, "decay_ms", 400.0f);
    processor.selectAbSlot(1);
    setParam(processor, "decay_ms", 700.0f);

    juce::MemoryBlock session;
    processor.getStateInformation(session);

    OpenEdmKickProcessor restored;
    restored.setStateInformation(session.getData(), static_cast<int>(session.getSize()));
    REQUIRE(restored.abSlot() == 1);

    auto* decay = restored.parameters.getParameter("decay_ms");
    REQUIRE(decay != nullptr);
    decay->beginChangeGesture();
    decay->setValueNotifyingHost(decay->convertTo0to1(900.0f));
    decay->endChangeGesture();
    CHECK(restored.canUndo());

    restored.selectAbSlot(0);
    CHECK_FALSE(restored.canUndo());
    CHECK_FALSE(restored.undo());
    CHECK_THAT(decay->convertFrom0to1(decay->getValue()), WithinAbs(400.0f, 1.0f));

    restored.selectAbSlot(1);
    REQUIRE(restored.canUndo());
    REQUIRE(restored.undo());
    CHECK_THAT(decay->convertFrom0to1(decay->getValue()), WithinAbs(700.0f, 1.0f));
}

TEST_CASE("Saving a restored session keeps one copy of the extended settings", "[plugin][state]") {
    OpenEdmKickProcessor processor;
    juce::MemoryBlock first;
    processor.getStateInformation(first);

    OpenEdmKickProcessor restored;
    restored.setStateInformation(first.getData(), static_cast<int>(first.getSize()));
    juce::MemoryBlock second;
    restored.getStateInformation(second);

    const auto xml = juce::AudioProcessor::getXmlFromBinary(second.getData(), static_cast<int>(second.getSize()));
    REQUIRE(xml != nullptr);
    const auto copies = xml->getChildWithTagNameIterator("OpenAMExtendedSettings");
    CHECK(std::distance(copies.begin(), copies.end()) == 1);
    CHECK(second.getSize() == first.getSize());
}

TEST_CASE("A session with several extended settings blocks loads the newest", "[plugin][state]") {
    OpenEdmKickProcessor processor;
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE(xml != nullptr);
    auto* newer = xml->getChildByName("OpenAMExtendedSettings");
    REQUIRE(newer != nullptr);
    auto* older = new juce::XmlElement(*newer);
    older->setAttribute("midiChannelFilter", 3);
    newer->setAttribute("midiChannelFilter", 7);
    xml->insertChildElement(older, 0);
    juce::MemoryBlock twoBlocks;
    juce::AudioProcessor::copyXmlToBinary(*xml, twoBlocks);

    OpenEdmKickProcessor restored;
    restored.setStateInformation(twoBlocks.getData(), static_cast<int>(twoBlocks.getSize()));
    CHECK(restored.extendedSettings().rt.midiChannelFilter == 7);
}

TEST_CASE("Previous and Next step the browser list and the header marks edits", "[plugin][presets][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    CHECK_FALSE(processor.isPresetEdited());
    auto* browser = dynamic_cast<suite::PresetBrowser*>(editor->findChildWithID("presetBrowser"));
    auto* presets = dynamic_cast<juce::ComboBox*>(editor->findChildWithID("factoryPreset"));
    auto* previous = dynamic_cast<juce::TextButton*>(editor->findChildWithID("prevPreset"));
    auto* next = dynamic_cast<juce::TextButton*>(editor->findChildWithID("nextPreset"));
    REQUIRE(browser != nullptr);
    REQUIRE(presets != nullptr);
    REQUIRE(previous != nullptr);
    REQUIRE(next != nullptr);
    const auto directory = juce::File::getSpecialLocation(juce::File::tempDirectory)
                               .getChildFile("openkicker-step-" + juce::String(juce::Time::currentTimeMillis()));
    suite::PresetLibrary library("openEDMKick", {});
    library.setDirectory(directory);
    setParam(processor, "decay_ms", 640.0f);
    REQUIRE(library.save("Zed Kick", processor.captureSoundState()));
    browser->setDirectory(directory);
    const int last = processor.getNumPrograms() - 1;
    processor.setCurrentProgram(last);

    next->onClick();
    CHECK(presets->getText() == "Zed Kick");
    CHECK_THAT(processor.parameters.getRawParameterValue("decay_ms")->load(), WithinAbs(640.0f, 0.1f));
    next->onClick();
    CHECK(processor.getCurrentProgram() == 0);
    CHECK(presets->getText() == "Uplifting / First Light");
    previous->onClick();
    CHECK(presets->getText() == "Zed Kick");
    setParam(processor, "decay_ms", 200.0f);
    CHECK(processor.presetDisplayName() == "Zed Kick *");
    previous->onClick();
    CHECK(processor.getCurrentProgram() == last);
    CHECK(presets->getText() == processor.getProgramName(last));
    directory.deleteRecursively();
}

TEST_CASE("All factory kicks load under unique program names", "[plugin][presets]") {
    OpenEdmKickProcessor processor;
    REQUIRE(processor.getNumPrograms() == openedmkick::presets::kFactoryProgramCount);

    std::vector<std::string> names;
    for (int index = 0; index < processor.getNumPrograms(); ++index) {
        const auto name = processor.getProgramName(index);
        REQUIRE(name.isNotEmpty());
        processor.setCurrentProgram(index);
        REQUIRE(processor.getCurrentProgram() == index);
        names.push_back(name.toStdString());
    }
    std::ranges::sort(names);
    REQUIRE(std::ranges::adjacent_find(names) == names.end());
}

TEST_CASE("Factory kicks cover the expanded engines and recall their effects", "[plugin][presets]") {
    OpenEdmKickProcessor processor;
    std::array<bool, 15> used{};
    bool hasFold = false, hasLongSub = false, hasDrive = false, hasBoxCut = false;
    for (int index = 0; index < processor.getNumPrograms(); ++index) {
        setParam(processor, "dist_mix", 1.0f);
        processor.setCurrentProgram(index);
        const auto settings = processor.currentSynthSettings();
        used[static_cast<size_t>(settings.bodyModel)] = true;
        hasFold = hasFold || settings.bodyFold > 0.05f;
        hasLongSub = hasLongSub || settings.subTailMs > settings.decayMs;
        hasBoxCut = hasBoxCut || settings.boxCutDb > 1.0f;
        hasDrive = hasDrive || processor.parameters.getRawParameterValue("dist_mix")->load() > 0.05f;
        REQUIRE(processor.parameters.getRawParameterValue("dist_mix")->load() < 0.99f);
    }
    REQUIRE(std::ranges::all_of(used, [](bool present) { return present; }));
    REQUIRE(hasFold);
    REQUIRE(hasLongSub);
    REQUIRE(hasBoxCut);
    REQUIRE(hasDrive);
}

TEST_CASE("Sessions from the old factory catalog retain their sound as custom", "[plugin][presets][state]") {
    OpenEdmKickProcessor processor;
    auto legacy = processor.parameters.copyState();
    legacy.setProperty("presetCatalogVersion", 9, nullptr);
    legacy.getChildWithProperty("id", "decay_ms").setProperty("value", 347.0f, nullptr);
    juce::MemoryBlock saved;
    juce::AudioProcessor::copyXmlToBinary(*legacy.createXml(), saved);
    processor.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE(processor.hasRestoredCustomState());
    REQUIRE_THAT(processor.currentSynthSettings().decayMs, WithinAbs(347.0f, 0.01f));
}

TEST_CASE("Factory sounds reset unlocked performance effects", "[plugin][presets]") {
    OpenEdmKickProcessor processor;
    for (const char* id : {"reverse_on", "reverse_mode", "hp_sync_on", "lp_sync_on", "hp_vel", "lp_vel", "comp_mix", "reverb_mix"})
        setParam(processor, id, 1.0f);
    processor.setCurrentProgram(1);
    for (const char* id : {"reverse_on", "reverse_mode", "hp_sync_on", "lp_sync_on", "hp_vel", "lp_vel", "comp_mix", "reverb_mix"}) {
        CAPTURE(id);
        REQUIRE_THAT(processor.parameters.getRawParameterValue(id)->load(), WithinAbs(0.0f, 0.001f));
    }
    setParam(processor, "reverse_on", 1.0f);
    processor.routing().setLocked("reverse_on", true);
    processor.setCurrentProgram(2);
    REQUIRE_THAT(processor.parameters.getRawParameterValue("reverse_on")->load(), WithinAbs(1.0f, 0.001f));
}

TEST_CASE("Filters and velocity assignments show on Effects in compact view and shape MIDI hits", "[plugin][filter][velocity]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    setParam(processor, openedmkick::params::kHighPassVelocity, -0.65f);
    setParam(processor, openedmkick::params::kLowPassVelocity, 0.85f);
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    OpenEdmKickProcessor restored;
    restored.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE_THAT(restored.parameters.getRawParameterValue(openedmkick::params::kHighPassVelocity)->load(), WithinAbs(-0.65f, 0.01f));
    REQUIRE_THAT(restored.parameters.getRawParameterValue(openedmkick::params::kLowPassVelocity)->load(), WithinAbs(0.85f, 0.01f));

    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    auto* native = dynamic_cast<OpenEdmKickEditor*>(editor.get());
    REQUIRE(native != nullptr);
    dynamic_cast<juce::Button*>(findId(*native, "page_fx"))->onClick();
    const auto checkFiltersVisible = [&](bool advanced) {
        native->setAdvancedView(advanced);
        CHECK(findId(*native, "hp_cutoff")->isVisible());
        CHECK(findId(*native, "hp_vel")->isVisible());
        CHECK(findId(*native, "lp_cutoff")->isVisible());
        CHECK(findId(*native, "lp_vel")->isVisible());
    };
    REQUIRE(findId(*native, "hp_cutoff") != nullptr);
    REQUIRE(findId(*native, "hp_vel") != nullptr);
    REQUIRE(findId(*native, "lp_cutoff") != nullptr);
    REQUIRE(findId(*native, "lp_vel") != nullptr);
    checkFiltersVisible(false);
    checkFiltersVisible(true);

    const auto highRatioFor = [](float lpVel, float velocity) {
        OpenEdmKickProcessor hitProc;
        hitProc.prepareToPlay(48000.0, 1024);
        setParam(hitProc, openedmkick::params::kLimiterEnabled, 0.0f);
        setParam(hitProc, openedmkick::params::kLowPassVelocity, lpVel);
        juce::AudioBuffer<float> audio(2, 1024);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 48, velocity), 0);
        hitProc.processBlock(audio, midi);
        const auto indices = std::views::iota(1, audio.getNumSamples());
        const double total = std::accumulate(indices.begin(), indices.end(), 1.0e-12, [&](double acc, int i) {
            const double sample = audio.getSample(0, i);
            return acc + sample * sample;
        });
        const double edge = std::accumulate(indices.begin(), indices.end(), 0.0, [&](double acc, int i) {
            const double delta = audio.getSample(0, i) - audio.getSample(0, i - 1);
            return acc + delta * delta;
        });
        return edge / total;
    };
    const double softFiltered = highRatioFor(1.0f, 0.2f);
    const double hardFiltered = highRatioFor(1.0f, 1.0f);
    const double softDry = highRatioFor(0.0f, 0.2f);
    CHECK(softFiltered < hardFiltered * 0.65);
    CHECK(softFiltered < softDry * 0.65);
}

TEST_CASE("Factory trance one-shots have a defined attack, tuned sub and short tail", "[plugin][presets][audio]") {
    constexpr int rate = 48000;
    OpenEdmKickProcessor processor;
    juce::AudioBuffer<float> hit(2, rate / 4);
    processor.prepareToPlay(rate, hit.getNumSamples());
    for (int index = 0; index < processor.getNumPrograms(); ++index) {
        processor.setCurrentProgram(index);
        const auto settings = processor.currentSynthSettings();
        INFO(processor.getProgramName(index).toStdString());
        CHECK_FALSE(settings.ampEnabled);
        for (int note : {53, 57, 60}) {
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, note, 1.0f), 0);
            processor.processBlock(hit, midi);
            CAPTURE(note);
            const float peak = hit.getMagnitude(0, hit.getNumSamples());
            CHECK(peak <= 1.0f);
            CHECK(hit.getMagnitude(0, rate / 50) > 0.25f);

            // Measure two cycles after the pitch dive, projecting onto the played fundamental.
            const double hz = openedmkick::core::kickFundamentalHz(note);
            const int count = juce::roundToInt(2.0 * rate / hz);
            const int start = juce::roundToInt(settings.sweepMs * rate / 1000.0);
            double real = 0, imag = 0, energy = 0;
            for (int i = 0; i < count; ++i) {
                const double sample = hit.getSample(0, start + i);
                const double phase = 2 * std::numbers::pi * hz * i / rate;
                real += sample * std::cos(phase);
                imag += sample * std::sin(phase);
                energy += sample * sample;
            }
            const double fundamentalPower = 2 * (real * real + imag * imag) / (count * count);
            CHECK(std::sqrt(fundamentalPower) > 0.10);
            CHECK(fundamentalPower > 0.55 * energy / count);
        }
    }
}

TEST_CASE("Factory room reflections remain audible on repeated hits", "[plugin][presets][audio]") {
    OpenEdmKickProcessor wet, dry;
    constexpr int rate = 48000, samplesPerBeat = rate / 2;
    juce::AudioBuffer<float> room(2, samplesPerBeat), reference(2, samplesPerBeat);
    int rooms = 0;
    for (int index = 0; index < wet.getNumPrograms(); ++index) {
        wet.setCurrentProgram(index);
        if (wet.parameters.getRawParameterValue("reverb_mix")->load() <= 0.0f) continue;
        CAPTURE(wet.getProgramName(index));
        ++rooms;
        dry.setCurrentProgram(index);
        setParam(dry, "reverb_mix", 0.0f);
        wet.prepareToPlay(rate, samplesPerBeat);
        dry.prepareToPlay(rate, samplesPerBeat);
        for (int beat = 0; beat < 3; ++beat) {
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
            auto midiCopy = midi;
            wet.processBlock(room, midi);
            dry.processBlock(reference, midiCopy);
            room.addFrom(0, 0, reference, 0, 0, samplesPerBeat, -1.0f);
            CHECK(room.getMagnitude(0, rate / 25, rate / 10) > 0.005f);
        }
    }
    REQUIRE(rooms > 0);
}

TEST_CASE("Factory kicks stay off the limiter and in a usable level range", "[plugin][presets][quality]") {
    constexpr int rate = 48000;
    juce::AudioBuffer<float> hit(2, rate / 2);
    float minPeak = 10.0f;
    float maxPeak = 0.0f;
    float minRms = 10.0f;
    float maxRms = 0.0f;
    for (int index = 0; index < openedmkick::presets::kFactoryProgramCount; ++index) {
        OpenEdmKickProcessor processor;
        processor.prepareToPlay(rate, hit.getNumSamples());
        processor.setCurrentProgram(index);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
        processor.processBlock(hit, midi);
        const float peak = hit.getMagnitude(0, hit.getNumSamples());
        double energy = 0.0;
        int nans = 0;
        for (int i = 0; i < hit.getNumSamples(); ++i) {
            const float sample = hit.getSample(0, i);
            if (!std::isfinite(sample)) ++nans;
            energy += static_cast<double>(sample) * sample;
        }
        INFO(processor.getProgramName(index).toStdString());
        CHECK(nans == 0);
        CHECK(peak < 0.90f);
        CHECK(peak > 0.12f);
        const float rms = std::sqrt(static_cast<float>(energy / hit.getNumSamples()));
        minPeak = std::min(minPeak, peak);
        maxPeak = std::max(maxPeak, peak);
        minRms = std::min(minRms, rms);
        maxRms = std::max(maxRms, rms);
        if (const char* dir = std::getenv("OEK_AUDITION_DIR")) {
            const auto path = std::string(dir) + "/" + (index < 9 ? "0" : "") + std::to_string(index + 1) + ".wav";
            std::ofstream out(path, std::ios::binary);
            const uint32_t dataBytes = static_cast<uint32_t>(hit.getNumSamples() * 6);
            auto u16 = [&](uint16_t v) { out.put(static_cast<char>(v)); out.put(static_cast<char>(v >> 8)); };
            auto u32 = [&](uint32_t v) {
                out.put(static_cast<char>(v)); out.put(static_cast<char>(v >> 8));
                out.put(static_cast<char>(v >> 16)); out.put(static_cast<char>(v >> 24));
            };
            out.write("RIFF", 4); u32(36 + dataBytes); out.write("WAVE", 4);
            out.write("fmt ", 4); u32(16); u16(1); u16(2); u32(rate); u32(rate * 6); u16(6); u16(24);
            out.write("data", 4); u32(dataBytes);
            for (int i = 0; i < hit.getNumSamples(); ++i) {
                for (int channel = 0; channel < 2; ++channel) {
                    const int v = std::clamp(static_cast<int>(std::lround(hit.getSample(channel, i) * 8388607.0)), -8388608, 8388607);
                    out.put(static_cast<char>(v)); out.put(static_cast<char>(v >> 8)); out.put(static_cast<char>(v >> 16));
                }
            }
        }
    }
    CHECK(maxPeak / std::max(minPeak, 1.0e-6f) < 3.2f);
    CHECK(maxRms / std::max(minRms, 1.0e-6f) < 4.0f);
}





TEST_CASE("The kick is one voice without layer zones, pattern scenes, or master bypass", "[plugin]") {
    OpenEdmKickProcessor processor;
    for (const char* id : { "layer_a_pan", "master_bypass", "auto_on", "crush_mix", "click_sample_on", "output", "ceiling" })
        REQUIRE(processor.parameters.getParameter(id) == nullptr);
    REQUIRE(processor.parameters.getParameter("output_gain") != nullptr);
    REQUIRE(processor.parameters.getParameter("limiter_ceiling") != nullptr);
    REQUIRE(processor.parameters.getParameter("dist_drive") != nullptr);
    REQUIRE(processor.parameters.getParameter("comp_mix") != nullptr);
    REQUIRE(processor.parameters.getParameter("reverb_mix") != nullptr);
    REQUIRE(processor.getBypassParameter() == nullptr);
    const auto layer = processor.currentLayerSettings()[0];
    REQUIRE(layer.sound == openedmkick::core::DrumSoundType::kick);
    REQUIRE(layer.keyLow == 0);
    REQUIRE(layer.keyHigh == 127);
    REQUIRE(processor.currentLayerSettings().size() == 1);
    REQUIRE_FALSE(processor.loadUserClickSample(juce::File{}));
}







TEST_CASE("Audition plays the base kick at MIDI note 60 (C3)", "[plugin][midi]") {
    const auto render = [](bool audition) {
        OpenEdmKickProcessor processor;
        processor.prepareToPlay(48000, 2048);
        setParam(processor, "limiter_enabled", 0);
        processor.setZeroLatencyMode(true);
        juce::AudioBuffer<float> buffer(2, 2048);
        juce::MidiBuffer midi;
        if (audition) processor.triggerAudition();
        else midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
        processor.processBlock(buffer, midi);
        REQUIRE(processor.currentMidiNote() == 60);
        REQUIRE_THAT(processor.displayMidiHz.load(), WithinAbs(openedmkick::core::noteFrequencyHz(36), 0.001f));
        return buffer;
    };
    const auto audition = render(true);
    const auto played = render(false);
    REQUIRE(audition.getMagnitude(0, 0, 2048) > 0.1f);
    for (int sample = 0; sample < 2048; ++sample)
        REQUIRE_THAT(audition.getSample(0, sample), WithinAbs(played.getSample(0, sample), 1.0e-4f));
}

TEST_CASE("Audition remains at sample zero before later MIDI controller events", "[layer-improvements][midi]") {
    OpenEdmKickProcessor processor;
    processor.prepareToPlay(48000, 256);
    setParam(processor, "limiter_enabled", 0);
    processor.setZeroLatencyMode(true);
    processor.triggerAudition();
    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 7, 0), 128);
    processor.processBlock(buffer, midi);
    REQUIRE(processor.displayTriggerCount.load() == 1);
    REQUIRE(buffer.getMagnitude(0, 128) > 0.01f);
    REQUIRE_THAT(buffer.getMagnitude(128, 128), WithinAbs(0.0f, 0.00001f));
}

TEST_CASE("Parameter locks preserve the latest edit through presets", "[routing]") {
    OpenEdmKickProcessor processor;
    processor.routing().setLocked("body_tone", true);
    setParam(processor, "body_tone", 0.123f);
    processor.setCurrentProgram(1);
    REQUIRE_THAT(processor.currentSynthSettings().bodyTone, WithinAbs(0.123f, 0.0001f));
    setParam(processor, "body_tone", 0.321f);
    processor.setCurrentProgram(2);
    REQUIRE_THAT(processor.currentSynthSettings().bodyTone, WithinAbs(0.321f, 0.0001f));
    processor.routing().setLocked("body_tone", false);
    REQUIRE_FALSE(processor.routing().isLocked("body_tone"));
}

TEST_CASE("Every kick parameter can be assigned any MIDI CC", "[routing]") {
    OpenEdmKickProcessor processor;
    REQUIRE(processor.routing().assignment("reverse_on") == -1);
    REQUIRE(processor.routing().assignment("hp_midi_on") == -1);
    REQUIRE(processor.routing().assignment("lp_midi_on") == -1);
    REQUIRE(processor.routing().assignment("midi_volume") == -1);
    REQUIRE(processor.routing().assignment("midi_expression") == -1);
    REQUIRE(processor.routing().assignment("midi_brightness") == -1);
    REQUIRE(processor.routing().assignment("body_tone") == -1);
    const auto menu = processor.routing().midiMenu("body_tone");
    REQUIRE(menu.getNumItems() == 131);
    std::array<bool, 128> entries{};
    bool hasLearn = false;
    for (juce::PopupMenu::MenuItemIterator iterator(menu); iterator.next();) {
        if (iterator.getItem().itemID == ParameterRouting::kLearnMenuItem) hasLearn = true;
        const int cc = iterator.getItem().itemID - 2;
        if (cc >= 0 && cc < 128) entries[static_cast<size_t>(cc)] = true;
    }
    REQUIRE(hasLearn);
    REQUIRE(std::all_of(entries.begin(), entries.end(), [](bool present) { return present; }));

    for (auto* parameter : processor.getParameters()) {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter);
        REQUIRE(ranged != nullptr);
        processor.routing().assignCc(ranged->paramID, 35);
        REQUIRE(processor.routing().assignment(ranged->paramID) == 35);
    }
}

TEST_CASE("MIDI Learn binds any kick parameter or button action to incoming MIDI CC and ignores channel mode CCs", "[routing][midi-learn]") {
    struct StateListener final : juce::AudioProcessorListener {
        int changes = 0;
        void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& details) override {
            if (details.nonParameterStateChanged) ++changes;
        }
    } listener;
    OpenEdmKickProcessor processor;
    processor.addListener(&listener);
    processor.prepareToPlay(48000, 128);
    juce::AudioBuffer<float> audio(2, 128);

    // Every parameter can be armed, ignores CC 120-127, and binds the first CC 0-119.
    processor.routing().startLearn("body_tone");
    REQUIRE(processor.routing().isLearning("body_tone"));
    juce::MidiBuffer stopMidi;
    stopMidi.addEvent(juce::MidiMessage::controllerEvent(1, 123, 0), 0);
    processor.processBlock(audio, stopMidi);
    REQUIRE(processor.routing().isLearning("body_tone"));
    REQUIRE(processor.routing().assignment("body_tone") == -1);

    juce::MidiBuffer learnMidi;
    learnMidi.addEvent(juce::MidiMessage::controllerEvent(1, 0, 127), 0);
    processor.processBlock(audio, learnMidi);
    REQUIRE_FALSE(processor.routing().isLearning());
    REQUIRE(processor.routing().assignment("body_tone") == 0);
    REQUIRE(processor.routing().flushHostNotification());
    REQUIRE(listener.changes == 1);

    // MIDI Unlearn clears the assignment and marks host dirty.
    REQUIRE(processor.routing().applyMenuChoice("body_tone", ParameterRouting::kUnlearnMenuItem));
    REQUIRE(processor.routing().assignment("body_tone") == -1);
    REQUIRE(listener.changes == 2);

    // Action buttons also support MIDI Learn.
    processor.routing().startActionLearn("nextPreset");
    REQUIRE(processor.routing().isLearningAction("nextPreset"));
    juce::MidiBuffer actionMidi;
    actionMidi.addEvent(juce::MidiMessage::controllerEvent(1, 42, 127), 0);
    processor.processBlock(audio, actionMidi);
    REQUIRE_FALSE(processor.routing().isLearning());
    REQUIRE(processor.routing().actionAssignment("nextPreset") == 42);
    REQUIRE(processor.routing().flushHostNotification());
    REQUIRE(listener.changes == 3);
    processor.removeListener(&listener);
}

TEST_CASE("Routing metadata survives state restore without overriding project values", "[routing]") {
    OpenEdmKickProcessor source;
    setParam(source, "body_tone", 0.234f);
    source.routing().setLocked("body_tone", true);
    source.routing().assignCc("low_cut_hz", 35);
    source.setCurrentProgram(1);
    juce::MemoryBlock saved;
    source.getStateInformation(saved);
    OpenEdmKickProcessor restored;
    restored.routing().setLocked("body_tone", true);
    setParam(restored, "body_tone", 0.9f);
    restored.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE_THAT(restored.currentSynthSettings().bodyTone, WithinAbs(0.234f, 0.0001f));
    REQUIRE(restored.routing().isLocked("body_tone"));
    REQUIRE(restored.routing().assignment("low_cut_hz") == 35);
}

TEST_CASE("A MIDI CC menu assignment marks the project dirty", "[routing][ui]") {
    struct StateListener final : juce::AudioProcessorListener {
        int changes = 0;
        void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& details) override {
            if (details.nonParameterStateChanged) ++changes;
        }
    } listener;
    OpenEdmKickProcessor processor;
    processor.addListener(&listener);
    processor.routing().applyMenuChoice("hp_cutoff", 37);
    processor.routing().applyMenuChoice("hp_cutoff", 37);
    processor.routing().applyMenuChoice("hp_cutoff", 0);
    processor.removeListener(&listener);
    REQUIRE(processor.routing().assignment("hp_cutoff") == 35);
    REQUIRE(listener.changes == 1);
}

TEST_CASE("MIDI action assignments trigger audition at the CC sample and persist", "[routing][actions]") {
    OpenEdmKickProcessor source;
    source.routing().assignActionCc("audition", 35);
    REQUIRE(source.routing().actionAssignment("audition") == 35);
    source.prepareToPlay(48000, 512);
    juce::AudioBuffer<float> audio(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 35, 127), 128);
    source.processBlock(audio, midi);
    REQUIRE(source.displayTriggerCount.load() == 1);
    REQUIRE_THAT(audio.getMagnitude(0, 0, 128), WithinAbs(0.0f, 0.000001f));
    REQUIRE(audio.getMagnitude(0, 192, 320) > 0.01f);
    juce::MemoryBlock state;
    source.getStateInformation(state);
    OpenEdmKickProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE(restored.routing().actionAssignment("audition") == 35);
}

TEST_CASE("MIDI button actions fire on press and work with no editor open", "[routing][actions]") {
    OpenEdmKickProcessor processor;
    processor.routing().assignActionCc("nextPreset", 40);
    processor.prepareToPlay(48000, 64);
    juce::AudioBuffer<float> audio(2, 64);
    const auto send = [&](int value) {
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::controllerEvent(1, 40, value), 0);
        processor.processBlock(audio, midi);
        processor.dispatchMidiActions();
    };
    send(127);
    REQUIRE(processor.getCurrentProgram() == 1);
    send(127);
    REQUIRE(processor.getCurrentProgram() == 1);
    send(0);
    send(127);
    REQUIRE(processor.getCurrentProgram() == 2);
}

TEST_CASE("Assigned CC endpoints and discrete values reach runtime without APVTS writes", "[routing]") {
    OpenEdmKickProcessor processor;
    processor.prepareToPlay(48000, 64);
    processor.routing().assignCc("limiter_enabled", 35);
    processor.routing().assignCc("click_type", 35);
    const float hostLimiter = processor.parameters.getRawParameterValue("limiter_enabled")->load();
    juce::AudioBuffer<float> audio(2, 64);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 35, 0), 16);
    processor.processBlock(audio, midi);
    REQUIRE_THAT(processor.routing().displayValue("limiter_enabled"), WithinAbs(0.0f, 0.0001f));
    REQUIRE_THAT(processor.routing().displayValue("click_type"), WithinAbs(0.0f, 0.0001f));
    REQUIRE_THAT(processor.parameters.getRawParameterValue("limiter_enabled")->load(), WithinAbs(hostLimiter, 0.0001f));
    midi.clear();
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 35, 127), 0);
    processor.processBlock(audio, midi);
    REQUIRE_THAT(processor.routing().displayValue("limiter_enabled"), WithinAbs(1.0f, 0.0001f));
    REQUIRE_THAT(processor.routing().displayValue("click_type"), WithinAbs(5.0f, 0.0001f));
}

TEST_CASE("Assigned cutoff MIDI affects the kick without changing its host parameter", "[routing][midi]") {
    const auto render = [](int ccValue) {
        OpenEdmKickProcessor processor;
        processor.prepareToPlay(48000, 4096);
        setParam(processor, "lp_cutoff", 20000.0f);
        processor.routing().assignCc("lp_cutoff", 35);
        juce::AudioBuffer<float> audio(2, 4096);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::controllerEvent(1, 35, ccValue), 0);
        midi.addEvent(juce::MidiMessage::noteOn(1, 48, static_cast<juce::uint8>(100)), 128);
        processor.processBlock(audio, midi);
        REQUIRE(processor.routing().displayValue("lp_cutoff") == (ccValue == 0 ? 40.0f : 20000.0f));
        REQUIRE(processor.parameters.getRawParameterValue("lp_cutoff")->load() == 20000.0f);
        return audio.getRMSLevel(0, 128, 3968);
    };
    REQUIRE(render(0) < render(127) * 0.65f);
}

TEST_CASE("Custom CC mappings take precedence over fixed performance controls", "[routing][midi]") {
    const auto render = [](bool mapped) {
        OpenEdmKickProcessor processor;
        processor.prepareToPlay(48000, 1024);
        if (mapped) processor.routing().assignCc("hp_cutoff", 7);
        juce::AudioBuffer<float> audio(2, 1024);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::controllerEvent(1, 7, 0), 0);
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
        processor.processBlock(audio, midi);
        return audio.getMagnitude(0, 0, 1024);
    };
    REQUIRE(render(false) == 0.0f);
    REQUIRE(render(true) > 0.01f);
}

TEST_CASE("Parameter controls show MIDI mirrors without editing host automation", "[routing][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    openedmkick::ui::Knob knob(processor.parameters, "body_tone", "Harmonics", juce::Colours::orange);
    knob.setSize(160, 150);
    REQUIRE(knob.findChildWithID("routing_body_tone") != nullptr);
    processor.routing().assignCc("body_tone", 35);
    const float saved = processor.parameters.getRawParameterValue("body_tone")->load();
    processor.routing().applyCc(35, 127);
    knob.refreshMidiMirror();
    REQUIRE_THAT(static_cast<float>(knob.slider().getValue()), WithinAbs(1.0f, 0.0001f));
    REQUIRE_THAT(processor.parameters.getRawParameterValue("body_tone")->load(), WithinAbs(saved, 0.0001f));
}

TEST_CASE("Processor ADSR note-offs retain their offsets and host tails finish", "[followup][adsr][plugin]") {
    OpenEdmKickProcessor processor;
    processor.prepareToPlay(8000, 128);
    setParam(processor, "amp_enabled", 1);
    setParam(processor, "amp_attack_ms", 0);
    setParam(processor, "amp_decay_ms", 0);
    setParam(processor, "amp_sustain", 1);
    setParam(processor, "amp_release_ms", 100);
    setParam(processor, "limiter_enabled", 0);
    juce::AudioBuffer<float> audio(2, 128);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(2, 60, 1.0f), 8);
    processor.processBlock(audio, midi);
    REQUIRE(processor.getTailLengthSeconds() >= 0.099);
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 16);
    processor.processBlock(audio, midi);
    REQUIRE(processor.getTailLengthSeconds() >= 0.099);
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOff(2, 60), 32);
    processor.processBlock(audio, midi);
    REQUIRE(processor.getTailLengthSeconds() < 0.1);
    midi.clear();
    for (int block = 0; block < 7; ++block) processor.processBlock(audio, midi);
    REQUIRE_THAT(static_cast<float>(processor.getTailLengthSeconds()), WithinAbs(0.0f, 0.0001f));
}

TEST_CASE("ADSR disabled retains one-shot note-off behavior", "[followup][adsr][plugin]") {
    const auto render = [](bool sendOff) {
        OpenEdmKickProcessor processor;
        processor.prepareToPlay(48000, 512);
        juce::AudioBuffer<float> audio(2, 512);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 16);
        if (sendOff) midi.addEvent(juce::MidiMessage::noteOff(1, 60), 32);
        processor.processBlock(audio, midi);
        return std::vector<float>(audio.getReadPointer(0), audio.getReadPointer(0) + 512);
    };
    REQUIRE(render(true) == render(false));
}

TEST_CASE("Factory filter CC off preserves a host-enabled sync switch", "[routing][midi]") {
    const auto render = [](bool ccOff) {
        OpenEdmKickProcessor processor;
        processor.prepareToPlay(48000, 1024);
        setParam(processor, "hp_sync_on", 1);
        setParam(processor, "limiter_enabled", 0);
        juce::AudioBuffer<float> audio(2, 1024);
        juce::MidiBuffer midi;
        if (ccOff) midi.addEvent(juce::MidiMessage::controllerEvent(1, 21, 0), 0);
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
        processor.processBlock(audio, midi);
        return std::vector<float>(audio.getReadPointer(0), audio.getReadPointer(0) + 1024);
    };
    const auto withOff = render(true);
    const auto withoutOff = render(false);
    const double difference = std::inner_product(withOff.begin(), withOff.end(), withoutOff.begin(), 0.0,
        std::plus<>(), [](float a, float b) { return std::abs(a - b); });
    REQUIRE(difference < 0.0001);
}

TEST_CASE("Routing restores legacy defaults and maps boolean/shared controllers", "[routing]") {
    OpenEdmKickProcessor processor;
    processor.routing().assignCc("amp_enabled", 35);
    processor.routing().assignCc("click_type", 35);
    processor.routing().applyCc(35, 127);
    REQUIRE_THAT(processor.routing().displayValue("amp_enabled"), WithinAbs(1.0f, 0.0001f));
    REQUIRE_THAT(processor.routing().displayValue("click_type"), WithinAbs(5.0f, 0.0001f));
    processor.routing().applyCc(35, 0);
    REQUIRE_THAT(processor.routing().displayValue("amp_enabled"), WithinAbs(0.0f, 0.0001f));
    REQUIRE_THAT(processor.routing().displayValue("click_type"), WithinAbs(0.0f, 0.0001f));
    processor.routing().setLocked("limiter_enabled", true);
    processor.routing().assignCc("reverse_on", 90);
    auto state = processor.parameters.copyState();
    state.removeChild(state.getChildWithName("ParameterRouting"), nullptr);
    juce::MemoryBlock saved;
    juce::AudioProcessor::copyXmlToBinary(*state.createXml(), saved);
    processor.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE_FALSE(processor.routing().isLocked("limiter_enabled"));
    REQUIRE(processor.routing().assignment("reverse_on") == -1);
    REQUIRE(processor.routing().assignment("amp_enabled") == -1);
}

TEST_CASE("Mapped CC order controls the following note rather than the preceding one", "[routing][midi]") {
    const auto render = [](bool ccFirst) {
        OpenEdmKickProcessor processor;
        processor.prepareToPlay(48000, 512);
        processor.routing().assignCc("sweep_octaves", 35);
        juce::AudioBuffer<float> audio(2, 512);
        juce::MidiBuffer midi;
        if (ccFirst) midi.addEvent(juce::MidiMessage::controllerEvent(1, 35, 127), 0);
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
        if (!ccFirst) midi.addEvent(juce::MidiMessage::controllerEvent(1, 35, 127), 0);
        processor.processBlock(audio, midi);
        return std::vector<float>(audio.getReadPointer(0), audio.getReadPointer(0) + 512);
    };
    const auto before = render(true);
    const auto after = render(false);
    const double difference = std::inner_product(before.begin(), before.end(), after.begin(), 0.0,
        std::plus<>(), [](float a, float b) { return std::abs(a - b); });
    REQUIRE(difference > 1.0);
}



TEST_CASE("Capture the factory default editor at its default size", "[preview]") {
    const auto path = juce::SystemStats::getEnvironmentVariable("OEK_PREVIEW_PNG", {});
    if (path.isEmpty()) SKIP("Set OEK_PREVIEW_PNG to write the default editor preview");
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    REQUIRE(editor != nullptr);
    CHECK(editor->getWidth() == 1080);
    CHECK(editor->getHeight() == 764);
    const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
    REQUIRE(image.getWidth() == 1080);
    REQUIRE(image.getHeight() == 764);
    const juce::File destination(path);
    REQUIRE(destination.getParentDirectory().createDirectory().wasOk());
    auto output = destination.createOutputStream();
    REQUIRE(output != nullptr);
    REQUIRE(output->setPosition(0));
    REQUIRE(output->truncate().wasOk());
    REQUIRE(juce::PNGImageFormat().writeImageToStream(image, *output));
}



TEST_CASE("A direct edit back to the host value clears a CC mirror", "[routing][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    openedmkick::ui::Knob knob(processor.parameters, "body_tone", "Harmonics", juce::Colours::orange);
    const float host = processor.parameters.getRawParameterValue("body_tone")->load();
    processor.routing().assignCc("body_tone", 35);
    processor.routing().applyCc(35, 127);
    knob.refreshMidiMirror();
    knob.slider().setValue(host, juce::sendNotificationSync);
    REQUIRE_FALSE(processor.routing().isOverridden("body_tone"));
    REQUIRE_THAT(processor.routing().displayValue("body_tone"), WithinAbs(host, 0.0001f));
}

TEST_CASE("Factory programs keep ADSR opt-in and respect an ADSR lock", "[followup][routing][presets]") {
    OpenEdmKickProcessor processor;
    setParam(processor, "amp_enabled", 1);
    processor.setCurrentProgram(1);
    REQUIRE_FALSE(processor.currentSynthSettings().ampEnabled);
    processor.routing().setLocked("amp_enabled", true);
    setParam(processor, "amp_enabled", 1);
    processor.setCurrentProgram(2);
    REQUIRE(processor.currentSynthSettings().ampEnabled);
}

TEST_CASE("Native controls provide routing affordances for every host parameter", "[routing][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    juce::StringArray represented;
    const auto visit = [&](auto&& self, juce::Component& parent) -> void {
        if (parent.getComponentID().startsWith("routing_")) represented.addIfNotAlreadyThere(parent.getComponentID().substring(8));
        for (auto* child : parent.getChildren()) self(self, *child);
    };
    for (int scene = 0; scene < 1; ++scene) {
        juce::ignoreUnused(scene);
        for (const auto* page : {"kick", "fx"}) {
            auto* tab = dynamic_cast<juce::TextButton*>(editor->findChildWithID(juce::String("page_") + page));
            REQUIRE(tab != nullptr);
            tab->onClick();
            visit(visit, *editor);
        }
    }
    for (auto* parameter : processor.getParameters()) {
        const auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter);
        REQUIRE(ranged != nullptr);
        CAPTURE(ranged->paramID);
        REQUIRE(represented.contains(ranged->paramID));
    }
}

TEST_CASE("Host bypass processing still consumes matching ADSR note-offs", "[followup][adsr][tail]") {
    OpenEdmKickProcessor processor;
    processor.prepareToPlay(8000, 128);
    setParam(processor, "amp_enabled", 1);
    setParam(processor, "amp_release_ms", 10);
    juce::AudioBuffer<float> audio(2, 128);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
    processor.processBlock(audio, midi);
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
    processor.processBlockBypassed(audio, midi);
    REQUIRE_THAT(static_cast<float>(processor.getTailLengthSeconds()), WithinAbs(0.0f, 0.0001f));
    REQUIRE_THAT(audio.getMagnitude(0, 128), WithinAbs(0.0f, 0.0001f));
}

TEST_CASE("Sub-octave, transient punch, and stereo width shape the kick output", "[plugin][dsp]") {
    OpenEdmKickProcessor dryProc, enhancedProc;
    dryProc.prepareToPlay(48000.0, 2048);
    enhancedProc.prepareToPlay(48000.0, 2048);
    setParam(enhancedProc, "sub_octave", 0.85f);
    setParam(enhancedProc, "click_punch", 0.85f);
    setParam(enhancedProc, "stereo_width", 0.85f);

    juce::AudioBuffer<float> dryBuf(2, 2048), enhancedBuf(2, 2048);
    juce::MidiBuffer midi1, midi2;
    midi1.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
    midi2.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
    dryProc.processBlock(dryBuf, midi1);
    enhancedProc.processBlock(enhancedBuf, midi2);

    float diff = 0.0f;
    float stereoSide = 0.0f;
    for (int i = 0; i < 2048; ++i) {
        diff += std::abs(dryBuf.getSample(0, i) - enhancedBuf.getSample(0, i));
        stereoSide += std::abs(enhancedBuf.getSample(0, i) - enhancedBuf.getSample(1, i));
    }
    REQUIRE(diff > 1.0f);
    REQUIRE(stereoSide > 0.1f);
}

TEST_CASE("Main page shows Output controls + 3-band EQ while drive/distortion params are removed", "[plugin][ui][eq]") {
    OpenEdmKickProcessor processor;
    std::ranges::for_each(std::array<const char*, 7>{
        "body_drive", "saturation", "grit", "clip", "drive", "layer_a_drive_offset", "layer_d_drive_offset"},
        [&](const char* id) { REQUIRE(processor.parameters.getParameter(id) == nullptr); });
    std::ranges::for_each(std::array<const char*, 6>{
        "eq_low_freq", "eq_low_db", "eq_mid_freq", "eq_mid_db", "eq_high_freq", "eq_high_db"},
        [&](const char* id) { REQUIRE(processor.parameters.getParameter(id) != nullptr); });

    juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    REQUIRE(editor != nullptr);
    const auto findById = [](auto&& self, juce::Component& parent, const juce::String& id) -> juce::Component* {
        if (parent.getComponentID() == id) return &parent;
        for (auto* child : parent.getChildren()) {
            if (auto* found = self(self, *child, id)) return found;
        }
        return nullptr;
    };
    std::ranges::for_each(std::array<const char*, 10>{
        "routing_eq_low_db", "routing_eq_low_freq", "routing_eq_mid_db", "routing_eq_mid_freq",
        "routing_eq_high_db", "routing_eq_high_freq", "routing_output_gain", "routing_stereo_width",
        "routing_limiter_ceiling", "routing_limiter_enabled"},
        [&](const char* id) {
            auto* control = findById(findById, *editor, id);
            REQUIRE(control != nullptr);
            CHECK(control->isVisible());
            CHECK(control->findParentComponentOfClass<openedmkick::ui::KickSynthPanel>() != nullptr);
        });
}

TEST_CASE("Every slider, combo box, and button has a screen-reader title", "[plugin][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    REQUIRE(editor != nullptr);

    int checked = 0;
    const auto walk = [&](auto&& self, juce::Component& root) -> void {
        for (auto* child : root.getChildren()) {
            if (dynamic_cast<juce::Slider*>(child) != nullptr
                || dynamic_cast<juce::ComboBox*>(child) != nullptr
                || dynamic_cast<juce::Button*>(child) != nullptr) {
                INFO(child->getComponentID() << " / " << child->getName());
                CHECK(child->getTitle().isNotEmpty());
                ++checked;
            }
            self(self, *child);
        }
    };
    walk(walk, *editor);
    CHECK(checked > 50);
}

TEST_CASE("Look and feel dims disabled buttons, sliders, and combo boxes", "[plugin][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    openedmkick::ui::EdmLookAndFeel lookAndFeel;
    const auto meanAlpha = [](const juce::Image& image) {
        double sum = 0.0;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                sum += image.getPixelAt(x, y).getFloatAlpha();
        return static_cast<float>(sum / static_cast<double>(image.getWidth() * image.getHeight()));
    };
    const auto renderControl = [&](juce::Component& c, int w, int h) {
        c.setLookAndFeel(&lookAndFeel);
        c.setSize(w, h);
        juce::Image image(juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
        juce::Graphics g(image);
        c.paintEntireComponent(g, true);
        c.setLookAndFeel(nullptr);
        return meanAlpha(image);
    };

    juce::TextButton button("Undo");
    const float buttonEnabledAlpha = renderControl(button, 80, 40);
    button.setEnabled(false);
    const float buttonDisabledAlpha = renderControl(button, 80, 40);
    CHECK(buttonEnabledAlpha > 0.5f);
    CHECK(buttonDisabledAlpha < buttonEnabledAlpha * 0.6f);

    juce::Slider slider(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
    slider.setRange(0.0, 1.0);
    slider.setValue(0.5);
    const float sliderEnabledAlpha = renderControl(slider, 60, 60);
    slider.setEnabled(false);
    const float sliderDisabledAlpha = renderControl(slider, 60, 60);
    CHECK(sliderEnabledAlpha > 0.3f);
    CHECK(sliderDisabledAlpha < sliderEnabledAlpha * 0.6f);

    juce::ComboBox box;
    box.addItem("One", 1);
    box.setSelectedId(1);
    const float boxEnabledAlpha = renderControl(box, 120, 40);
    box.setEnabled(false);
    const float boxDisabledAlpha = renderControl(box, 120, 40);
    CHECK(boxEnabledAlpha > 0.5f);
    CHECK(boxDisabledAlpha < boxEnabledAlpha * 0.6f);
}

TEST_CASE("Every RangedAudioParameter can be locked, persists through state, and survives preset loads", "[routing][plugin]") {
    OpenEdmKickProcessor processor;

    std::vector<juce::RangedAudioParameter*> rangedParams;
    for (auto* param : processor.getParameters()) {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param))
            rangedParams.push_back(ranged);
    }
    REQUIRE(rangedParams.size() > 50);

    // Capture an unlocked user preset state before locking and modifying parameters.
    OpenEdmKickProcessor otherPresetSource;
    otherPresetSource.setCurrentProgram(3);
    const juce::MemoryBlock userPresetState = otherPresetSource.captureSoundState();

    // Set every parameter to a distinct non-preset normalized value and lock it.
    std::vector<float> expectedNormalized(rangedParams.size());
    for (size_t i = 0; i < rangedParams.size(); ++i) {
        auto* ranged = rangedParams[i];
        const float current = ranged->getValue();
        const float target = ranged->isDiscrete()
            ? (current < 0.5f ? 1.0f : 0.0f)
            : (current < 0.5f ? 0.8f : 0.2f);
        ranged->setValueNotifyingHost(target);
        expectedNormalized[i] = ranged->getValue();
        processor.routing().setLocked(ranged->paramID, true);
        REQUIRE(processor.routing().isLocked(ranged->paramID));
    }

    // Verify all locks and values survive getStateInformation / setStateInformation.
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    OpenEdmKickProcessor restored;
    restored.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    for (size_t i = 0; i < rangedParams.size(); ++i) {
        const auto& id = rangedParams[i]->paramID;
        INFO("State restore failed for " << id);
        REQUIRE(restored.routing().isLocked(id));
        auto* restoredParam = dynamic_cast<juce::RangedAudioParameter*>(restored.parameters.getParameter(id));
        REQUIRE(restoredParam != nullptr);
        REQUIRE_THAT(restoredParam->getValue(), WithinAbs(expectedNormalized[i], 0.001f));
    }

    // Verify all locks and values survive factory preset load.
    restored.setCurrentProgram(1);
    for (size_t i = 0; i < rangedParams.size(); ++i) {
        const auto& id = rangedParams[i]->paramID;
        INFO("Factory preset load overwrote locked " << id);
        REQUIRE(restored.routing().isLocked(id));
        auto* restoredParam = dynamic_cast<juce::RangedAudioParameter*>(restored.parameters.getParameter(id));
        REQUIRE_THAT(restoredParam->getValue(), WithinAbs(expectedNormalized[i], 0.001f));
    }

    // Verify all locks and values survive user preset load.
    REQUIRE(restored.applySoundState(userPresetState, "Locked User Preset"));
    for (size_t i = 0; i < rangedParams.size(); ++i) {
        const auto& id = rangedParams[i]->paramID;
        INFO("User preset load overwrote locked " << id);
        REQUIRE(restored.routing().isLocked(id));
        auto* restoredParam = dynamic_cast<juce::RangedAudioParameter*>(restored.parameters.getParameter(id));
        REQUIRE_THAT(restoredParam->getValue(), WithinAbs(expectedNormalized[i], 0.001f));
    }
}

TEST_CASE("EQ bands snap to chromatic notes across two octaves", "[plugin][eq][notes]") {
    namespace params = openedmkick::params;
    OpenEdmKickProcessor processor;

    auto checkBand = [&](const char* id, int minMidi, int maxMidi, const char* lowName, const char* midName, const char* highName, const char* parsedName) {
        auto* param = processor.parameters.getParameter(id);
        REQUIRE(param != nullptr);
        REQUIRE(maxMidi - minMidi == 24);
        REQUIRE(param->getText(0.0f, 16) == lowName);
        REQUIRE(param->getText(0.5f, 16) == midName);
        REQUIRE(param->getText(1.0f, 16) == highName);

        const float parsedNorm = param->getValueForText(parsedName);
        REQUIRE(param->getText(parsedNorm, 16) == parsedName);
        const float hz = param->convertFrom0to1(parsedNorm);
        const float snapped = param->getNormalisableRange().snapToLegalValue(hz * 1.01f);
        REQUIRE_THAT(snapped, WithinAbs(hz, 0.01f));
    };

    checkBand(params::kEqLowFreq, params::kEqLowMinMidi, params::kEqLowMaxMidi, "A0", "A1", "A2", "G#1");
    checkBand(params::kEqMidFreq, params::kEqMidMinMidi, params::kEqMidMaxMidi, "A3", "A4", "A5", "G#4");
    checkBand(params::kEqHighFreq, params::kEqHighMinMidi, params::kEqHighMaxMidi, "A6", "A7", "A8", "G#7");
    const auto noteMenu = suite::eq::noteMenu(params::kEqLowMinMidi, params::kEqLowMaxMidi, 28, 1);
    CHECK(noteMenu.getNumItems() == params::kEqLowMaxMidi - params::kEqLowMinMidi + 1);
    CHECK(suite::eq::midiFromNoteItem(8, 1, params::kEqLowMinMidi, params::kEqLowMaxMidi) == 28);
    CHECK_FALSE(suite::eq::midiFromNoteItem(0, 1, params::kEqLowMinMidi, params::kEqLowMaxMidi).has_value());
}

TEST_CASE("EQ note entry keeps the octave when an accidental crosses it", "[plugin][eq][notes]") {
    CHECK(suite::eq::parseNoteMidi("Cb2") == 35);
    CHECK(suite::eq::parseNoteMidi("B#1") == 36);
    CHECK(suite::eq::parseNoteMidi("C#2") == 37);
}

TEST_CASE("Choice text fits at supported editor widths", "[plugin][ui][layout]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    auto& native = dynamic_cast<OpenEdmKickEditor&>(*editor);
    const auto visit = [&](auto&& self, juce::Component& parent) -> void {
        for (auto* child : parent.getChildren()) {
            if (!child->isVisible()) continue;
            if (dynamic_cast<openedmkick::ui::Knob*>(&parent) || dynamic_cast<openedmkick::ui::Choice*>(&parent)) {
                if (auto* label = dynamic_cast<juce::Label*>(child); label && label->getText().isNotEmpty()) {
                    CAPTURE(native.getWidth(), label->getText(), label->getWidth());
                    CHECK(juce::GlyphArrangement::getStringWidthInt(label->getFont(), label->getText()) <= label->getWidth());
                }
            }
            if (auto* combo = dynamic_cast<juce::ComboBox*>(child); combo && combo->getComponentID() != "factoryPreset") {
                const auto font = combo->getLookAndFeel().getComboBoxFont(*combo);
                for (int i = 0; i < combo->getNumItems(); ++i) {
                    CAPTURE(native.getWidth(), combo->getComponentID(), combo->getItemText(i), combo->getWidth());
                    CHECK(juce::GlyphArrangement::getStringWidthInt(font, combo->getItemText(i)) <= combo->getWidth() - 25);
                }
            }
            self(self, *child);
        }
    };
    for (const int width : {900, 1080, 1600}) {
        native.setSize(width, 764);
        for (bool advanced : {false, true}) {
            native.setAdvancedView(advanced);
            for (const auto* page : {"page_kick", "page_fx"}) {
                dynamic_cast<juce::Button*>(findId(native, page))->onClick();
                visit(visit, native);
            }
        }
    }
}

TEST_CASE("Right click does not press a MIDI action button", "[plugin][midi][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    suite::MidiActionButton button("Action");
    button.setSize(100, 40);
    button.setVisible(true);
    const auto now = juce::Time::getCurrentTime();
    const juce::Point<float> point(10.0f, 10.0f);
    juce::MouseEvent event(juce::Desktop::getInstance().getMainMouseSource(), point,
        juce::ModifierKeys(juce::ModifierKeys::rightButtonModifier), 0, 0, 0, 0, 0,
        &button, &button, now, point, now, 1, false);
    int clicks = 0;
    button.onClick = [&] { ++clicks; };
    button.mouseDown(event);
    CHECK_FALSE(button.isDown());
    button.mouseDrag(event);
    CHECK_FALSE(button.isDown());
    button.mouseUp(event);
    CHECK(clicks == 0);
    juce::MouseEvent leftClick(juce::Desktop::getInstance().getMainMouseSource(), point,
        juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0,
        &button, &button, now, point, now, 1, false);
    button.mouseDown(leftClick);
    CHECK(button.isDown());
    button.mouseUp(leftClick);
    CHECK(clicks == 1);
}

TEST_CASE("Alt-click does not press a MIDI action button", "[plugin][midi][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    suite::MidiActionButton button("Action");
    button.setSize(100, 40);
    button.setVisible(true);
    const auto now = juce::Time::getCurrentTime();
    const juce::Point<float> point(10.0f, 10.0f);
    juce::MouseEvent event(juce::Desktop::getInstance().getMainMouseSource(), point,
        juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier), 0, 0, 0, 0, 0,
        &button, &button, now, point, now, 1, false);
    int clicks = 0;
    button.onClick = [&] { ++clicks; };
    button.mouseDown(event);
    CHECK_FALSE(button.isDown());
    button.mouseUp(event);
    CHECK(clicks == 0);
}

TEST_CASE("Every action button has a MIDI assignment", "[plugin][midi][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    auto& native = dynamic_cast<OpenEdmKickEditor&>(*editor);
    int count = 0;
    const auto visit = [&](auto&& self, juce::Component& parent) -> void {
        for (auto* child : parent.getChildren()) {
            if (auto* button = dynamic_cast<suite::MidiActionButton*>(child)) {
                CAPTURE(button->getComponentID());
                CHECK(processor.routing().hasAction(button->getComponentID()));
                ++count;
            }
            self(self, *child);
        }
    };
    for (const auto* page : {"page_kick", "page_fx"}) {
        dynamic_cast<juce::Button*>(findId(native, page))->onClick();
        visit(visit, native);
    }
    CHECK(count >= 30);
}

TEST_CASE("MIDI action processing allocates nothing and controls an open editor", "[plugin][midi][ui][realtime]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    auto* editor = dynamic_cast<OpenEdmKickEditor*>(processor.createEditorIfNeeded());
    REQUIRE(editor != nullptr);
    REQUIRE_FALSE(editor->isAdvancedView());
    processor.routing().assignActionCc("viewToggle", 45);
    processor.prepareToPlay(48000, 64);
    juce::AudioBuffer<float> audio(2, 64);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 45, 127), 0);
    size_t allocations = 0;
    callbackAllocations = &allocations;
    processor.processBlock(audio, midi);
    callbackAllocations = nullptr;
    REQUIRE(allocations == 0);
    processor.dispatchMidiActions();
    REQUIRE(editor->isAdvancedView());
    delete editor;
}

TEST_CASE("Mono mode parameter persists and renders without stacking", "[plugin][mono]") {
    OpenEdmKickProcessor processor;
    processor.prepareToPlay(48000.0, 256);
    setParam(processor, openedmkick::params::kAmpEnabled, 1.0f);
    setParam(processor, openedmkick::params::kMonoMode, 1.0f);

    juce::AudioBuffer<float> audio(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
    midi.addEvent(juce::MidiMessage::noteOn(1, 48, 1.0f), 64);
    processor.processBlock(audio, midi);
    REQUIRE(processor.parameters.getRawParameterValue(openedmkick::params::kMonoMode)->load() > 0.5f);

    juce::MemoryBlock state;
    processor.getStateInformation(state);

    OpenEdmKickProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE(restored.parameters.getRawParameterValue(openedmkick::params::kMonoMode)->load() > 0.5f);
}

TEST_CASE("MIDI playback toggles remain clearly sized in compact and advanced views", "[plugin][mono]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    auto* editor = dynamic_cast<OpenEdmKickEditor*>(processor.createEditorIfNeeded());
    REQUIRE(editor != nullptr);

    auto findById = [](auto& self, juce::Component& root, const juce::String& id) -> juce::Component* {
        if (root.getComponentID() == id) return &root;
        for (auto* child : root.getChildren()) {
            if (auto* found = self(self, *child, id)) return found;
        }
        return nullptr;
    };

    auto checkToggles = [editor, &findById]() {
        auto* ampButton = findById(findById, *editor, openedmkick::params::kAmpEnabled);
        auto* monoButton = findById(findById, *editor, openedmkick::params::kMonoMode);
        auto* ampRouting = findById(findById, *editor, juce::String("routing_") + openedmkick::params::kAmpEnabled);
        auto* monoRouting = findById(findById, *editor, juce::String("routing_") + openedmkick::params::kMonoMode);
        REQUIRE(ampButton != nullptr);
        REQUIRE(monoButton != nullptr);
        REQUIRE(ampRouting != nullptr);
        REQUIRE(monoRouting != nullptr);
        CHECK(ampButton->getHeight() >= 40);
        CHECK(monoButton->getHeight() >= 40);
        CHECK(ampButton->getWidth() >= 100);
        CHECK(monoButton->getWidth() >= 100);
        CHECK(ampRouting->isVisible());
        CHECK(monoRouting->isVisible());
    };

    checkToggles();
    editor->setAdvancedView(true);
    checkToggles();
    delete editor;
}

TEST_CASE("A mono output records the hit on both WAV channels", "[plugin][record]") {
    OpenEdmKickProcessor processor;
    juce::AudioProcessor::BusesLayout mono;
    mono.outputBuses.add(juce::AudioChannelSet::mono());
    REQUIRE(processor.setBusesLayout(mono));
    processor.prepareToPlay(48000.0, 512);
    const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory)
                          .getChildFile("openkicker-mono-record-" + juce::String(juce::Time::currentTimeMillis()) + ".wav");
    auto& bridge = suite::StandaloneAudioBridge::instance();
    REQUIRE(bridge.startRecordingWav(file, 48000.0, 2));

    juce::AudioBuffer<float> audio(1, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
    processor.processBlock(audio, midi);
    bridge.stopRecordingWav();

    std::unique_ptr<juce::AudioFormatReader> reader(juce::WavAudioFormat().createReaderFor(file.createInputStream().release(), true));
    REQUIRE(reader != nullptr);
    REQUIRE(reader->numChannels == 2);
    REQUIRE(reader->lengthInSamples == 512);
    juce::AudioBuffer<float> recorded(2, 512);
    reader->read(&recorded, 0, 512, 0, true, true);
    REQUIRE(audio.getMagnitude(0, 0, 512) > 0.01f);
    const auto largestError = [&](int channel) {
        float error = 0.0f;
        for (int sample = 0; sample < 512; ++sample)
            error = std::max(error, std::abs(recorded.getSample(channel, sample) - audio.getSample(0, sample)));
        return error;
    };
    CHECK(largestError(0) < 1.0e-5f);
    CHECK(largestError(1) < 1.0e-5f);
    reader.reset();
    file.deleteFile();
}

TEST_CASE("Restored toggles report exactly on or off", "[plugin][state]") {
    OpenEdmKickProcessor processor;
    std::vector<juce::AudioProcessorParameter*> toggles;
    for (auto* parameter : processor.getParameters())
        if (dynamic_cast<juce::AudioParameterBool*>(parameter) != nullptr) toggles.push_back(parameter);
    REQUIRE_FALSE(toggles.empty());
    for (auto* toggle : toggles) toggle->setValueNotifyingHost(1.0f);
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    for (auto* toggle : toggles) toggle->setValueNotifyingHost(0.6f);
    processor.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    for (auto* toggle : toggles) CHECK(toggle->getValue() == 1.0f);
}

TEST_CASE("Value menu includes 0.0 dB on asymmetric output gain and Alt-drag on Drag hit never renders",
          "[plugin][ui][menus][drag]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::vector<float> values;
    const auto menu = processor.routing().valueMenu(openedmkick::params::kOutput, values);
    juce::StringArray items;
    juce::PopupMenu::MenuItemIterator it(menu);
    while (it.next())
        items.add(it.getItem().text);
    CHECK(items.contains("0.0 dB"));

    int renders = 0;
    suite::DragExportButton dragBtn("Drag hit");
    dragBtn.setSize(100, 40);
    dragBtn.onRender = [&] {
        ++renders;
        return juce::File();
    };
    const auto now = juce::Time::getCurrentTime();
    const auto altMods = juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier;
    const juce::MouseEvent down(juce::Desktop::getInstance().getMainMouseSource(), { 10.0f, 10.0f }, altMods,
                                0, 0, 0, 0, 0, &dragBtn, &dragBtn, now, { 10.0f, 10.0f }, now, 1, false);
    const juce::MouseEvent drag(juce::Desktop::getInstance().getMainMouseSource(), { 30.0f, 10.0f }, altMods,
                                0, 0, 0, 0, 0, &dragBtn, &dragBtn, now, { 10.0f, 10.0f }, now, 1, false);
    dragBtn.mouseDown(down);
    dragBtn.mouseDrag(drag);
    dragBtn.mouseUp(drag);
    CHECK(renders == 0);
}

TEST_CASE("Every parameter round-trips formatted text, parses plain zero, and ignores Cmd+Z during active text edits",
          "[plugin][parameters][keyboard]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    const std::array<float, 5> stops{ 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };
    std::ranges::for_each(processor.getParameters(), [&](juce::AudioProcessorParameter* rawParam) {
        auto* param = dynamic_cast<juce::RangedAudioParameter*>(rawParam);
        REQUIRE(param != nullptr);
        CAPTURE(param->getParameterID());
        const auto defText = param->getText(param->getDefaultValue(), 64);
        CHECK(param->getText(param->getValueForText(defText), 64) == defText);
        std::ranges::for_each(stops, [&](float stop) {
            const auto text = param->getText(stop, 64);
            CAPTURE(stop, text);
            CHECK(param->getText(param->getValueForText(text), 64) == text);
        });
    });

    const auto textAfterParse = [&](const char* id, const juce::String& input) {
        auto* param = processor.parameters.getParameter(id);
        REQUIRE(param != nullptr);
        return param->getText(param->getValueForText(input), 64);
    };
    CHECK(textAfterParse(openedmkick::params::kOutput, "0") == "0.0 dB");
    CHECK(textAfterParse(openedmkick::params::kOutput, "-6") == "-6.0 dB");
    CHECK(textAfterParse(openedmkick::params::kEqLowDb, "0") == "0.0 dB");
    CHECK(textAfterParse(openedmkick::params::kCeiling, "0") == "0.0 dB");
    CHECK(textAfterParse(openedmkick::params::kAttackMs, "0.15 ms") == "0.15 ms");
    CHECK(textAfterParse(openedmkick::params::kAttackMs, "0.05 ms") == "0.05 ms");
    CHECK(textAfterParse(openedmkick::params::kSubLevel, "50%") == "50%");
    CHECK(textAfterParse(openedmkick::params::kDistTone, "0") == "0%");
    CHECK(textAfterParse(openedmkick::params::kHighPass, "Off") == "Off");
    CHECK(textAfterParse(openedmkick::params::kLowPass, "Off") == "Off");
    CHECK(textAfterParse(openedmkick::params::kKnockHz, "100 Hz") == "100 Hz");
    CHECK(textAfterParse(openedmkick::params::kClickHz, "1.5 kHz") == "1.50 kHz");
    CHECK(textAfterParse(openedmkick::params::kEqLowFreq, "Cb2") == "B1");

    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    REQUIRE(editor != nullptr);
    auto* out = processor.parameters.getParameter(openedmkick::params::kOutput);
    REQUIRE(out != nullptr);
    out->beginChangeGesture();
    out->setValueNotifyingHost(out->convertTo0to1(-4.0f));
    out->endChangeGesture();

    juce::Label inlineEdit;
    inlineEdit.setEditable(true);
    inlineEdit.setBounds(0, 0, 40, 20);
    editor->addAndMakeVisible(inlineEdit);
    inlineEdit.showEditor();
    REQUIRE(inlineEdit.isBeingEdited());
    CHECK_FALSE(editor->keyPressed(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)));
    CHECK(out->getText(out->getValue(), 64) == "-4.0 dB");

    inlineEdit.hideEditor(true);
    CHECK(editor->keyPressed(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)));
    CHECK(out->getText(out->getValue(), 64) == "0.0 dB");

    out->setValueNotifyingHost(out->getDefaultValue());
    const float defaultOutDb = out->convertFrom0to1(out->getDefaultValue());
    processor.routing().assignCc(openedmkick::params::kOutput, 21);
    processor.routing().applyCc(21, 127);
    REQUIRE(processor.routing().displayValue(openedmkick::params::kOutput) > defaultOutDb);
    processor.routing().manualValue(openedmkick::params::kOutput, defaultOutDb);
    CHECK(juce::approximatelyEqual(processor.routing().displayValue(openedmkick::params::kOutput), defaultOutDb));
}

TEST_CASE("Capture Wave 2 high-resolution renders across pages, modes, and sizes", "[preview][screenshots]") {
    const auto dirPath = juce::SystemStats::getEnvironmentVariable("OEK_WAVE2_RENDERS", {});
    if (dirPath.isEmpty()) SKIP("Set OEK_WAVE2_RENDERS to capture high-res snapshots");
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir(dirPath);
    REQUIRE(outDir.createDirectory().wasOk());

    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    REQUIRE(editor != nullptr);

    const auto findBtn = [&](const juce::String& text) -> juce::Button* {
        juce::Button* match = nullptr;
        const auto walk = [&](const auto& self, juce::Component& parent) -> void {
            if (match != nullptr) return;
            std::ranges::for_each(parent.getChildren(), [&](juce::Component* child) {
                if (match != nullptr || !child->isVisible()) return;
                if (auto* btn = dynamic_cast<juce::Button*>(child);
                    btn != nullptr && (btn->getButtonText() == text || btn->getComponentID() == text)) {
                    match = btn;
                    return;
                }
                self(self, *child);
            });
        };
        walk(walk, *editor);
        return match;
    };
    const auto press = [&](const juce::String& text) {
        auto* btn = findBtn(text);
        REQUIRE(btn != nullptr);
        auto* target = static_cast<juce::Component*>(btn);
        const auto pos = target->getLocalBounds().getCentre().toFloat();
        const auto now = juce::Time::getCurrentTime();
        const juce::MouseEvent ev(juce::Desktop::getInstance().getMainMouseSource(), pos,
                                  juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0,
                                  target, target, now, pos, now, 1, false);
        target->mouseDown(ev);
        target->mouseUp(ev);
    };
    const auto save = [&](const juce::String& name) {
        const auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, 2.0f);
        REQUIRE(image.isValid());
        const auto file = outDir.getChildFile(name);
        file.deleteFile();
        auto stream = file.createOutputStream();
        REQUIRE(stream != nullptr);
        REQUIRE(juce::PNGImageFormat().writeImageToStream(image, *stream));
    };

    const std::array<std::pair<int, int>, 2> sizes{ { { 900, 570 }, { 1080, 764 } } };
    std::ranges::for_each(sizes, [&](const auto& sz) {
        editor->setSize(sz.first, sz.second);
        const auto tag = juce::String(sz.first) + "x" + juce::String(sz.second);
        std::ranges::for_each(std::array<bool, 2>{ false, true }, [&](bool adv) {
            auto* toggle = findBtn("Advanced controls");
            REQUIRE(toggle != nullptr);
            if (toggle->getToggleState() != adv) press("Advanced controls");
            press("Kick");
            save("Kick-" + juce::String(adv ? "adv-" : "ess-") + tag + ".png");
            press("Effects");
            save("Effects-" + juce::String(adv ? "adv-" : "ess-") + tag + ".png");
        });
        press("Library");
        save("Library-" + tag + ".png");
        press("Library");
    });
}

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "suite/PresetLibrary.h"
#include "suite/SuiteBar.h"
#include "suite/WavFile.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>

namespace {
void setParam(OpenEdmKickProcessor& processor, const juce::String& id, float value) {
    auto* parameter = processor.parameters.getParameter(id);
    REQUIRE(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

float raw(OpenEdmKickProcessor& processor, const char* id) {
    return processor.parameters.getRawParameterValue(id)->load();
}

juce::Component* findId(juce::Component& root, const juce::String& id) {
    if (root.getComponentID() == id) return &root;
    for (auto* child : root.getChildren())
        if (auto* found = findId(*child, id)) return found;
    return nullptr;
}

float energy(const juce::AudioBuffer<float>& buffer) {
    double sum = 0.0;
    for (int index = 0; index < buffer.getNumSamples(); ++index)
        sum += std::abs(buffer.getSample(0, index));
    return static_cast<float>(sum);
}
} // namespace

using Catch::Matchers::WithinAbs;

TEST_CASE("Parameter gestures undo and redo as one step", "[suite][undo]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    auto* decay = processor.parameters.getParameter("decay_ms");
    REQUIRE(decay != nullptr);
    const float original = decay->getValue();
    decay->beginChangeGesture();
    decay->setValueNotifyingHost(decay->convertTo0to1(120.0f));
    decay->setValueNotifyingHost(decay->convertTo0to1(240.0f));
    decay->setValueNotifyingHost(decay->convertTo0to1(480.0f));
    decay->endChangeGesture();
    REQUIRE_THAT(raw(processor, "decay_ms"), WithinAbs(480.0f, 0.1f));
    REQUIRE(processor.canUndo());
    REQUIRE(processor.undo());
    REQUIRE_THAT(decay->getValue(), WithinAbs(original, 0.0001f));
    REQUIRE(processor.redo());
    REQUIRE_THAT(raw(processor, "decay_ms"), WithinAbs(480.0f, 0.1f));

    const float beforePreset = raw(processor, "body_tone");
    processor.setCurrentProgram(0);
    processor.setCurrentProgram(4);
    REQUIRE(std::abs(raw(processor, "body_tone") - beforePreset) > 0.05f);
    REQUIRE(processor.getCurrentProgram() == 4);
    REQUIRE(processor.undo());
    REQUIRE(processor.getCurrentProgram() == 0);
    REQUIRE_THAT(raw(processor, "body_tone"), WithinAbs(beforePreset, 0.0001f));
}

TEST_CASE("A and B keep two full sounds", "[suite][ab]") {
    OpenEdmKickProcessor processor;
    setParam(processor, "decay_ms", 420.0f);
    processor.copyAbSlot(true);
    setParam(processor, "decay_ms", 90.0f);
    processor.selectAbSlot(1);
    REQUIRE_THAT(raw(processor, "decay_ms"), WithinAbs(420.0f, 0.1f));
    processor.selectAbSlot(0);
    REQUIRE_THAT(raw(processor, "decay_ms"), WithinAbs(90.0f, 0.1f));
    processor.copyAbSlot(false);
    REQUIRE_THAT(raw(processor, "decay_ms"), WithinAbs(420.0f, 0.1f));
    setParam(processor, "decay_ms", 90.0f);

    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    OpenEdmKickProcessor restored;
    restored.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE_THAT(raw(restored, "decay_ms"), WithinAbs(90.0f, 0.1f));
    restored.selectAbSlot(1);
    REQUIRE_THAT(raw(restored, "decay_ms"), WithinAbs(420.0f, 0.1f));
}

TEST_CASE("Each compare slot keeps its own undo history", "[suite][ab][undo]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    auto* decay = processor.parameters.getParameter("decay_ms");
    const auto drag = [decay](float ms) {
        decay->beginChangeGesture();
        decay->setValueNotifyingHost(decay->convertTo0to1(ms));
        decay->endChangeGesture();
    };
    const float original = raw(processor, "decay_ms");
    drag(120.0f);
    processor.selectAbSlot(1);
    CHECK_FALSE(processor.canUndo());
    drag(900.0f);
    REQUIRE(processor.undo());
    CHECK_THAT(raw(processor, "decay_ms"), WithinAbs(original, 0.1f));
    processor.selectAbSlot(0);
    CHECK_THAT(raw(processor, "decay_ms"), WithinAbs(120.0f, 0.1f));
    REQUIRE(processor.undo());
    CHECK_THAT(raw(processor, "decay_ms"), WithinAbs(original, 0.1f));
    processor.copyAbSlot(true);
    processor.selectAbSlot(1);
    CHECK_FALSE(processor.canUndo());
    CHECK_FALSE(processor.canRedo());
}

TEST_CASE("User presets save, search, star, rename, and delete", "[suite][presets]") {
    auto directory = juce::File::getSpecialLocation(juce::File::tempDirectory)
                         .getChildFile("openkicker-preset-test-" + juce::String(juce::Time::currentTimeMillis()));
    directory.deleteRecursively();
    suite::PresetLibrary library("openEDMKick", { "Uplifting / First Light", "Rolling / Pocket" });
    library.setDirectory(directory);
    juce::MemoryBlock state("kick", 4);
    REQUIRE_FALSE(library.save("Uplifting / First Light", state));
    REQUIRE_FALSE(library.remove("Rolling / Pocket"));
    REQUIRE(library.save("My Room", state));
    REQUIRE(directory.getChildFile("My Room.oekpreset").existsAsFile());
    const juce::MemoryBlock replacement("deep", 4);
    REQUIRE(library.save("My Room", replacement));
    juce::MemoryBlock resaved;
    REQUIRE(library.load("My Room", resaved));
    REQUIRE(resaved == replacement);
    auto found = library.list("room");
    REQUIRE(found.size() == 1);
    REQUIRE(found.front().name == "My Room");
    REQUIRE_FALSE(found.front().factory);
    REQUIRE(library.list("zz").empty());
    REQUIRE(library.list("pocket").size() == 1);
    REQUIRE(library.list("pocket").front().factory);
    REQUIRE(library.setFavorite("My Room", true));
    REQUIRE(library.setFavorite("Rolling / Pocket", true));
    suite::PresetLibrary reopened("openEDMKick", { "Uplifting / First Light", "Rolling / Pocket" });
    reopened.setDirectory(directory);
    const auto starred = reopened.list({});
    REQUIRE(starred.size() >= 2);
    REQUIRE(starred[0].favorite);
    REQUIRE(starred[1].favorite);
    REQUIRE(library.rename("My Room", "Late Room"));
    REQUIRE_FALSE(directory.getChildFile("My Room.oekpreset").existsAsFile());
    REQUIRE(directory.getChildFile("Late Room.oekpreset").existsAsFile());
    juce::MemoryBlock loaded;
    REQUIRE(library.load("Late Room", loaded));
    REQUIRE(loaded.getSize() == 4);
    REQUIRE(library.remove("Late Room"));
    REQUIRE_FALSE(library.load("Late Room", loaded));
    directory.deleteRecursively();
}

TEST_CASE("A WAV click is not stored in the session", "[suite][click]") {
    OpenEdmKickProcessor dry;
    REQUIRE(dry.parameters.getParameter("click_sample_on") == nullptr);
    REQUIRE_FALSE(dry.loadUserClickSample(juce::AudioBuffer<float>(1, 32), 44100.0, "ramp"));
    juce::MemoryBlock saved;
    dry.getStateInformation(saved);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    REQUIRE(xml != nullptr);
    REQUIRE(xml->getChildByName("ClickSample") == nullptr);
}

TEST_CASE("An exported hit starts on its first sample", "[suite][drag]") {
    OpenEdmKickProcessor processor;
    juce::AudioBuffer<float> hit;
    REQUIRE(processor.renderCurrentHit(hit));
    CHECK(hit.getMagnitude(0, 0, 64) > 1.0e-3f);
}

TEST_CASE("Offline hit export follows the last note, layers, and tail", "[suite][drag]") {
    OpenEdmKickProcessor processor;
    processor.prepareToPlay(48000.0, 256);
    juce::AudioBuffer<float> live(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 69, 0.4f), 0);
    processor.processBlock(live, midi);
    REQUIRE(processor.currentMidiNote() == 69);
    REQUIRE_THAT(processor.lastVelocity(), WithinAbs(0.4f, 0.01f));

    juce::AudioBuffer<float> high;
    REQUIRE(processor.renderCurrentHit(high));
    setParam(processor, "decay_ms", 40.0f);
    juce::AudioBuffer<float> shortHit;
    REQUIRE(processor.renderCurrentHit(shortHit));
    setParam(processor, "decay_ms", 900.0f);
    juce::AudioBuffer<float> longHit;
    REQUIRE(processor.renderCurrentHit(longHit));
    REQUIRE(longHit.getNumSamples() > shortHit.getNumSamples());

    juce::MidiBuffer other;
    other.addEvent(juce::MidiMessage::noteOn(1, 40, 1.0f), 0);
    processor.processBlock(live, other);
    juce::AudioBuffer<float> low;
    REQUIRE(processor.renderCurrentHit(low));
    REQUIRE(low.getNumSamples() > 64);
    double difference = 0.0;
    const int count = std::min(high.getNumSamples(), low.getNumSamples());
    for (int index = 0; index < count; ++index)
        difference += std::abs(high.getSample(0, index) - low.getSample(0, index));
    REQUIRE(difference > 1.0);

    const auto file = processor.renderHitToTemporaryWav();
    REQUIRE(file.existsAsFile());
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    REQUIRE(reader != nullptr);
    REQUIRE_THAT(reader->sampleRate, WithinAbs(44100.0, 0.1));
    REQUIRE(reader->numChannels == 2);
    REQUIRE(reader->bitsPerSample == 24);
    REQUIRE(reader->lengthInSamples > 64);
    file.deleteFile();
    if (const auto demo = juce::SystemStats::getEnvironmentVariable("OEK_DEMO_WAV", {}); demo.isNotEmpty()) {
        processor.setCurrentProgram(0);
        juce::AudioBuffer<float> scratch(2, 64);
        juce::MidiBuffer demoMidi;
        demoMidi.addEvent(juce::MidiMessage::noteOn(1, 36, 1.0f), 0);
        processor.processBlock(scratch, demoMidi);
        juce::AudioBuffer<float> demoHit;
        REQUIRE(processor.renderCurrentHit(demoHit));
        REQUIRE(suite::writeStereoWav(juce::File(demo), demoHit, 44100.0, 16));
    }
}

TEST_CASE("Editor exposes undo, compare, drag, and preset search", "[suite][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    REQUIRE(findId(*editor, "undo") != nullptr);
    REQUIRE(findId(*editor, "redo") != nullptr);
    REQUIRE(findId(*editor, "abA") != nullptr);
    REQUIRE(findId(*editor, "abB") != nullptr);
    REQUIRE(findId(*editor, "copyAtoB") != nullptr);
    REQUIRE(findId(*editor, "copyBtoA") != nullptr);
    REQUIRE(findId(*editor, "dragHit") != nullptr);
    auto* presets = dynamic_cast<juce::TextButton*>(findId(*editor, "presets"));
    REQUIRE(presets != nullptr);
    presets->onClick();
    auto* search = dynamic_cast<juce::TextEditor*>(findId(*editor, "presetSearch"));
    REQUIRE(search != nullptr);
    REQUIRE(search->isVisible());
    auto* browser = dynamic_cast<suite::PresetBrowser*>(findId(*editor, "presetBrowser"));
    REQUIRE(browser != nullptr);
    const int all = browser->rowCount();
    REQUIRE(all >= processor.getNumPrograms());
    search->setText("felt hammer");
    search->onTextChange();
    REQUIRE(browser->rowCount() >= 1);
    REQUIRE(browser->rowCount() < all);
    REQUIRE(browser->rowName(0).containsIgnoreCase("felt hammer"));

    auto* decay = processor.parameters.getParameter("decay_ms");
    const float original = decay->getValue();
    decay->beginChangeGesture();
    decay->setValueNotifyingHost(decay->convertTo0to1(500.0f));
    decay->endChangeGesture();
    REQUIRE(editor->keyPressed(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)));
    REQUIRE_THAT(decay->getValue(), WithinAbs(original, 0.0001f));
    REQUIRE(editor->keyPressed(juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)));
    REQUIRE_THAT(raw(processor, "decay_ms"), WithinAbs(500.0f, 0.1f));

    auto directory = juce::File::getSpecialLocation(juce::File::tempDirectory)
                         .getChildFile("openkicker-browser-" + juce::String(juce::Time::currentTimeMillis()));
    browser->setDirectory(directory);
    auto* name = dynamic_cast<juce::TextEditor*>(findId(*editor, "presetName"));
    auto* save = dynamic_cast<juce::TextButton*>(findId(*editor, "presetSave"));
    REQUIRE(name != nullptr);
    REQUIRE(save != nullptr);
    name->setText("Night Kick");
    save->onClick();
    const auto saved = directory.getChildFile("Night Kick.oekpreset");
    REQUIRE(saved.existsAsFile());
    const auto savedDecay = [&saved] {
        juce::MemoryBlock state;
        REQUIRE(saved.loadFileAsData(state));
        OpenEdmKickProcessor reloaded;
        REQUIRE(reloaded.applySoundState(state, "Night Kick"));
        return raw(reloaded, "decay_ms");
    };
    setParam(processor, "decay_ms", 900.0f);
    save->onClick();
    CHECK(save->getButtonText() == "Replace?");
    CHECK_THAT(savedDecay(), WithinAbs(500.0f, 0.1f));
    save->onClick();
    CHECK(save->getButtonText() == "Save");
    CHECK_THAT(savedDecay(), WithinAbs(900.0f, 0.1f));
    search->setText("night kick");
    search->onTextChange();
    REQUIRE(browser->rowName(0) == "Night Kick");
    auto* list = dynamic_cast<juce::ListBox*>(findId(*browser, "presetList"));
    auto* remove = dynamic_cast<juce::TextButton*>(findId(*editor, "presetDelete"));
    REQUIRE(list != nullptr);
    REQUIRE(remove != nullptr);
    list->selectRow(0);
    remove->onClick();
    CHECK(remove->getButtonText() == "Delete?");
    REQUIRE(saved.existsAsFile());
    remove->onClick();
    REQUIRE_FALSE(saved.existsAsFile());
    directory.deleteRecursively();
}

TEST_CASE("Zero-latency limiter switches PDC between 0 and 64 samples and clamps peaks", "[suite][latency][pdc]") {
    OpenEdmKickProcessor processor;
    REQUIRE(processor.getLatencySamples() == 64);
    REQUIRE_FALSE(processor.isZeroLatencyMode());

    processor.setZeroLatencyMode(true);
    REQUIRE(processor.isZeroLatencyMode());
    REQUIRE(processor.getLatencySamples() == 0);

    processor.prepareToPlay(48000.0, 512);
    REQUIRE(processor.getLatencySamples() == 0);
    setParam(processor, "output_gain", 12.0f);
    setParam(processor, "limiter_enabled", 1.0f);
    juce::AudioBuffer<float> audio(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 36, 1.0f), 0);
    processor.processBlock(audio, midi);
    // Zero-latency mode produces immediate attack within the first 16 samples (not delayed by 64 samples).
    REQUIRE(audio.getMagnitude(0, 0, 16) > 0.05f);
    REQUIRE(audio.getMagnitude(0, 0, 512) <= juce::Decibels::decibelsToGain(-0.3f) + 1.0e-3f);

    // Persists through DAW state round-trip
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    OpenEdmKickProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE(restored.isZeroLatencyMode());
    REQUIRE(restored.getLatencySamples() == 0);

    restored.setZeroLatencyMode(false);
    REQUIRE(restored.getLatencySamples() == 64);
}

TEST_CASE("MIDI completeness: Pitch Bend, CC 120/121/123, Sustain, Channel filter, and PC Ignore", "[suite][midi]") {
    OpenEdmKickProcessor processor;
    processor.prepareToPlay(48000.0, 512);
    processor.setZeroLatencyMode(true);
    setParam(processor, "limiter_enabled", 0.0f);

    // Pitch bend + CC 121 reset
    juce::AudioBuffer<float> audio(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::pitchWheel(1, 16383), 0);
    processor.processBlock(audio, midi);
    REQUIRE(processor.currentPitchBendSemitones() > 1.5f);

    midi.clear();
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 121, 0), 0);
    processor.processBlock(audio, midi);
    REQUIRE_THAT(processor.currentPitchBendSemitones(), WithinAbs(0.0f, 0.001f));

    // Sustain pedal holds note in amp_enabled mode; CC 123 releases
    setParam(processor, "amp_enabled", 1.0f);
    setParam(processor, "amp_release_ms", 5.0f);
    midi.clear();
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);
    midi.addEvent(juce::MidiMessage::noteOn(1, 40, 1.0f), 0);
    midi.addEvent(juce::MidiMessage::noteOff(1, 40), 64);
    processor.processBlock(audio, midi);
    midi.clear();
    processor.processBlock(audio, midi);
    REQUIRE(energy(audio) > 1.0f); // still sustained

    // CC 123 All Notes Off stops sustained voice cleanly (letting filter/FX tail decay naturally)
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 123, 0), 0);
    processor.processBlock(audio, midi);
    midi.clear();
    for (int b = 0; b < 6; ++b) processor.processBlock(audio, midi);
    REQUIRE_THAT(energy(audio), WithinAbs(0.0f, 0.05f));

    // CC 120 All Sound Off silences immediately
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(1, 40, 1.0f), 0);
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 120, 0), 128);
    processor.processBlock(audio, midi);
    REQUIRE_THAT(audio.getMagnitude(0, 200, 300), WithinAbs(0.0f, 1.0e-5f));

    // Program Change + Ignore Program Change
    processor.setCurrentProgram(0);
    midi.clear();
    midi.addEvent(juce::MidiMessage::programChange(1, 7), 0);
    processor.processBlock(audio, midi);
    processor.dispatchMidiActions();
    REQUIRE(processor.getCurrentProgram() == 7);

    auto ext = processor.extendedSettings();
    ext.rt.ignoreProgramChange = true;
    ext.rt.midiChannelFilter = 3;
    processor.applyExtendedSettings(ext);
    midi.clear();
    midi.addEvent(juce::MidiMessage::programChange(3, 12), 0);
    processor.processBlock(audio, midi);
    processor.dispatchMidiActions();
    REQUIRE(processor.getCurrentProgram() == 7); // ignored

    // Channel filter blocks non-matching channel notes
    setParam(processor, "amp_enabled", 0.0f);
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(1, 36, 1.0f), 0);
    processor.processBlock(audio, midi);
    REQUIRE_THAT(energy(audio), WithinAbs(0.0f, 1.0e-5f));
}

TEST_CASE("Patch library supports favorites-only filter, playlists, bank reorder, hash dedup, and zip/fxp export", "[suite][library]") {
    auto tmpDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                      .getChildFile("openkicker-lib-test-" + juce::String(juce::Time::currentTimeMillis()));
    tmpDir.deleteRecursively();
    tmpDir.createDirectory();

    // PresetLibrary favorites-only filter
    suite::PresetLibrary quickLib("openEDMKick", { "Uplifting / First Light", "Rolling / Pocket" });
    quickLib.setDirectory(tmpDir);
    REQUIRE(quickLib.setFavorite("Rolling / Pocket", true));
    const auto favOnly = quickLib.list({}, true);
    REQUIRE(favOnly.size() == 1);
    REQUIRE(favOnly.front().name == "Rolling / Pocket");

    // Commercial PatchBankManager features
    OpenEdmKickProcessor processor;
    auto& pm = processor.patchManager();
    pm.setDatabaseFile(tmpDir.getChildFile("patch-db.json"));
    REQUIRE(pm.banks().size() >= 2);
    const auto firstBankId = pm.banks()[0].id;
    const auto secondBankId = pm.banks()[1].id;
    REQUIRE(pm.moveBank(1, 0));
    REQUIRE(pm.banks()[0].id == secondBankId);
    REQUIRE(pm.banks()[1].id == firstBankId);

    const auto uri = pm.banks()[1].patches.front().uri;
    pm.toggleFavorite(uri);
    REQUIRE(pm.isFavorite(uri));
    const auto plId = pm.createPlaylist("Live Set");
    REQUIRE(plId.isNotEmpty());
    REQUIRE(pm.addToPlaylist(plId, uri, 5));
    REQUIRE(pm.resolvePlaylistProgramChange(plId, 5) == uri);

    suite::PatchQueryFilter favFilter;
    favFilter.favoritesOnly = true;
    const auto matchedFavs = pm.query(favFilter);
    REQUIRE(matchedFavs.size() == 1);
    REQUIRE(matchedFavs.front().uri == uri);

    // FXP & ZIP pack export/import
    const auto fxpFile = tmpDir.getChildFile("test.fxp");
    REQUIRE(suite::PatchBankManager::writeFxpChunk(fxpFile, 0x4F65646Bu, "Club Sub", processor.captureSoundState()));
    juce::MemoryBlock chunk;
    juce::String fxpName;
    REQUIRE(suite::PatchBankManager::readFxpChunk(fxpFile, fxpName, chunk));
    REQUIRE(fxpName == "Club Sub");
    REQUIRE(chunk.getSize() > 0);

    const auto zipFile = tmpDir.getChildFile("pack.zip");
    REQUIRE(processor.exportPatchPackZip(zipFile));
    REQUIRE(zipFile.existsAsFile());

    // Lock-respecting mutate
    setParam(processor, "decay_ms", 420.0f);
    processor.routing().setLocked("decay_ms", true);
    processor.mutateCurrentPatch(0.5f);
    REQUIRE_THAT(raw(processor, "decay_ms"), WithinAbs(420.0f, 0.1f));

    tmpDir.deleteRecursively();
}

TEST_CASE("Editor toolbar exposes Panic, Library, Setup overlays and HoverInfoBar", "[suite][ui][commercial]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    auto* kickEd = dynamic_cast<OpenEdmKickEditor*>(editor.get());
    REQUIRE(kickEd != nullptr);
    REQUIRE(findId(*editor, "panic") != nullptr);
    REQUIRE(findId(*editor, "library") != nullptr);
    REQUIRE(findId(*editor, "settings") != nullptr);
    auto* hoverBar = dynamic_cast<suite::HoverInfoBar*>(findId(*editor, "hoverInfoBar"));
    REQUIRE(hoverBar != nullptr);
    CHECK(hoverBar->versionText() == "v" JucePlugin_VersionString);

    kickEd->togglePatchLibrary();
    auto* lib = findId(*editor, "patchLibraryOverlay");
    REQUIRE(lib != nullptr);
    REQUIRE(lib->isVisible());
    REQUIRE(editor->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)));
    REQUIRE_FALSE(lib->isVisible());

    kickEd->toggleExtendedSettings();
    auto* dlg = findId(*editor, "extendedSettingsOverlay");
    REQUIRE(dlg != nullptr);
    REQUIRE(dlg->isVisible());
    REQUIRE(editor->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)));
    REQUIRE_FALSE(dlg->isVisible());
}

TEST_CASE("lockMasterSection preserves master output and limiter across state restore and program change", "[suite][masterlock]") {
    OpenEdmKickProcessor src;
    setParam(src, "output_gain", 3.0f);
    setParam(src, "limiter_enabled", 0.0f);
    setParam(src, "limiter_ceiling", -0.2f);
    auto extSrc = src.extendedSettings();
    extSrc.rt.lockMasterSection = false;
    extSrc.rt.masterVolumeDb = 1.5f;
    extSrc.rt.limiterMode = 0;
    extSrc.rt.limiterCeilingDb = -0.1f;
    src.applyExtendedSettings(extSrc);
    juce::MemoryBlock state;
    src.getStateInformation(state);

    OpenEdmKickProcessor dst;
    setParam(dst, "output_gain", -6.0f);
    setParam(dst, "limiter_enabled", 1.0f);
    setParam(dst, "limiter_ceiling", -2.5f);
    auto extDst = dst.extendedSettings();
    extDst.rt.lockMasterSection = true;
    extDst.rt.masterVolumeDb = -4.5f;
    extDst.rt.limiterMode = 2;
    extDst.rt.limiterCeilingDb = -1.8f;
    dst.applyExtendedSettings(extDst);

    dst.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE(dst.extendedSettings().rt.lockMasterSection);
    REQUIRE_THAT(dst.extendedSettings().rt.masterVolumeDb, WithinAbs(-4.5f, 0.05f));
    REQUIRE(dst.extendedSettings().rt.limiterMode == 2);
    REQUIRE_THAT(dst.extendedSettings().rt.limiterCeilingDb, WithinAbs(-1.8f, 0.05f));
    REQUIRE_THAT(raw(dst, "output_gain"), WithinAbs(-6.0f, 0.1f));
    REQUIRE_THAT(raw(dst, "limiter_enabled"), WithinAbs(1.0f, 0.01f));
    REQUIRE_THAT(raw(dst, "limiter_ceiling"), WithinAbs(-2.5f, 0.1f));

    dst.setCurrentProgram(3);
    REQUIRE_THAT(raw(dst, "output_gain"), WithinAbs(-6.0f, 0.1f));
    REQUIRE_THAT(raw(dst, "limiter_enabled"), WithinAbs(1.0f, 0.01f));
    REQUIRE_THAT(raw(dst, "limiter_ceiling"), WithinAbs(-2.5f, 0.1f));
}

TEST_CASE("The preset browser keeps the selected preset while its rows move", "[suite][presets][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    auto* browser = dynamic_cast<suite::PresetBrowser*>(findId(*editor, "presetBrowser"));
    auto* list = dynamic_cast<juce::ListBox*>(findId(*editor, "presetList"));
    auto* search = dynamic_cast<juce::TextEditor*>(findId(*editor, "presetSearch"));
    auto* name = dynamic_cast<juce::TextEditor*>(findId(*editor, "presetName"));
    auto* save = dynamic_cast<juce::TextButton*>(findId(*editor, "presetSave"));
    auto* remove = dynamic_cast<juce::TextButton*>(findId(*editor, "presetDelete"));
    REQUIRE((browser != nullptr && list != nullptr && search != nullptr && name != nullptr && save != nullptr && remove != nullptr));
    const auto directory = juce::File::getSpecialLocation(juce::File::tempDirectory)
                               .getChildFile("openkicker-rows-" + juce::String(juce::Time::currentTimeMillis()));
    browser->setDirectory(directory);
    name->setText("Zed One");
    save->onClick();
    name->setText("Zed Two");
    save->onClick();
    search->setText("zed");
    search->onTextChange();
    REQUIRE(browser->rowName(1) == "Zed Two");

    list->selectRow(0);
    search->setText("zed two");
    search->onTextChange();
    CHECK(list->getSelectedRow() == -1);
    search->setText("zed");
    search->onTextChange();

    // A click on the star moves Zed Two to the top.
    const auto now = juce::Time::getCurrentTime();
    const juce::Point<float> star(static_cast<float>(list->getWidth() - 10), 5.0f);
    const juce::MouseEvent click(juce::Desktop::getInstance().getMainMouseSource(), star,
        juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0, list, list, now, star, now, 1, false);
    list->getListBoxModel()->listBoxItemClicked(1, click);
    CHECK(list->getSelectedRow() == 0);
    remove->onClick();
    remove->onClick();
    CHECK(directory.getChildFile("Zed One.oekpreset").existsAsFile());
    CHECK_FALSE(directory.getChildFile("Zed Two.oekpreset").existsAsFile());
    directory.deleteRecursively();
}

TEST_CASE("Validators and test hosts leave the last session alone", "[suite][session]") {
    CHECK(suite::LastSessionState::isPluginHelperProcessName("auvaltool"));
    CHECK(suite::LastSessionState::isPluginHelperProcessName("pluginval"));
    CHECK(suite::LastSessionState::isPluginHelperProcessName("vst3plugintesthost"));
    CHECK(suite::LastSessionState::isPluginHelperProcessName("python"));
    CHECK(suite::LastSessionState::isPluginHelperProcessName("python3"));
    CHECK(suite::LastSessionState::isPluginHelperProcessName("pythonw"));
    CHECK_FALSE(suite::LastSessionState::isPluginHelperProcessName("live"));
}

TEST_CASE("Crash recovery checks the file the Standalone app saves", "[suite][session]") {
#if JUCE_MAC
    CHECK(suite::LastSessionState::standaloneSettingsFile()
          == juce::File("~/Library/Application Support/" JucePlugin_Name ".settings"));
#endif
}

TEST_CASE("Extended Settings hides buttons that have no callback", "[suite][settings]") {
    juce::ScopedJuceInitialiser_GUI gui;
    const auto visibleButtons = [](const ::suite::ExtendedSettingsDialog::Callbacks& callbacks) {
        ::suite::ExtendedSettingsDialog dialog({}, nullptr, nullptr, {}, callbacks);
        juce::StringArray texts;
        const auto visit = [&texts](auto&& self, juce::Component& parent) -> void {
            for (auto* child : parent.getChildren()) {
                if (auto* button = dynamic_cast<juce::TextButton*>(child); button != nullptr && button->isVisible())
                    texts.add(button->getButtonText());
                self(self, *child);
            }
        };
        for (auto* child : dialog.getChildren())
            if (auto* tabs = dynamic_cast<juce::TabbedComponent*>(child))
                for (int index = 0; index < tabs->getNumTabs(); ++index) visit(visit, *tabs->getTabContentComponent(index));
        return texts;
    };
    const auto none = visibleButtons({});
    for (const char* text : { "Load Scala (.scl)...", "Load Keyboard Map (.kbm)...", "Load AnaMark (.tun)...",
                              "Reset to 12-TET", "Save CC Profile", "Load CC Profile" }) {
        CAPTURE(text);
        CHECK_FALSE(none.contains(text));
    }
    ::suite::ExtendedSettingsDialog::Callbacks callbacks;
    callbacks.onResetTuning = [] {};
    callbacks.onLoadCcProfile = [](const juce::File&) {};
    const auto some = visibleButtons(callbacks);
    CHECK(some.contains("Reset to 12-TET"));
    CHECK(some.contains("Load CC Profile"));
}

TEST_CASE("The LIM button lights only while a limiter mode is on", "[suite][ui]") {
    juce::ScopedJuceInitialiser_GUI gui;
    ::suite::SuiteToolbar toolbar({});
    const auto button = [&toolbar](const juce::String& title) -> juce::TextButton* {
        for (auto* child : toolbar.getChildren())
            if (auto* found = dynamic_cast<juce::TextButton*>(child); found != nullptr && found->getTitle() == title) return found;
        return nullptr;
    };
    auto* limiter = button("Safety Limiter");
    REQUIRE(limiter != nullptr);
    REQUIRE(button("Undo") != nullptr);
    const auto unlit = button("Undo")->findColour(juce::TextButton::buttonColourId);
    // The toolbar starts at SOFT, so four clicks run BRKW, LOOK, LIM:- and SOFT.
    for (const bool lit : { true, true, false, true }) {
        limiter->onClick();
        CHECK((limiter->findColour(juce::TextButton::buttonColourId) != unlit) == lit);
    }
    toolbar.setMasterState(0.0f, 2, false);
    CHECK(limiter->findColour(juce::TextButton::buttonColourId) != unlit);
    toolbar.setMasterState(0.0f, 0, false);
    CHECK(limiter->findColour(juce::TextButton::buttonColourId) == unlit);
}

TEST_CASE("The Guide tab names only file types the editor accepts", "[suite][settings]") {
    juce::ScopedJuceInitialiser_GUI gui;
    ::suite::ExtendedSettingsDialog dialog({}, nullptr, nullptr, {}, {});
    juce::String guide;
    for (auto* child : dialog.getChildren())
        if (auto* tabs = dynamic_cast<juce::TabbedComponent*>(child))
            for (auto* text : tabs->getTabContentComponent(tabs->getNumTabs() - 1)->getChildren())
                if (auto* box = dynamic_cast<juce::TextEditor*>(text)) guide = box->getText();
    REQUIRE(guide.contains("Drag & Drop"));
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    auto* target = dynamic_cast<juce::FileDragAndDropTarget*>(editor.get());
    REQUIRE(target != nullptr);
    juce::StringArray words;
    words.addTokens(guide, " ,\n", "");
    int types = 0;
    for (const auto& word : words) {
        if (!word.startsWithChar('.') || word.length() < 2) continue;
        CAPTURE(word);
        CHECK(target->isInterestedInFileDrag({ "/tmp/sound" + word }));
        ++types;
    }
    CHECK(types >= 3);
}

TEST_CASE("Extended Settings shows only the settings openKicker reads", "[suite][settings]") {
    juce::ScopedJuceInitialiser_GUI gui;
    OpenEdmKickProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    dynamic_cast<OpenEdmKickEditor&>(*editor).toggleExtendedSettings();
    auto* dialog = findId(*editor, "extendedSettingsOverlay");
    REQUIRE(dialog != nullptr);
    juce::StringArray shown;
    for (auto* child : dialog->getChildren())
        if (auto* tabs = dynamic_cast<juce::TabbedComponent*>(child)) {
            shown.addArray(tabs->getTabNames());
            for (int tab = 0; tab < tabs->getNumTabs(); ++tab)
                for (auto* control : tabs->getTabContentComponent(tab)->getChildren()) {
                    if (!control->isVisible()) continue;
                    if (auto* button = dynamic_cast<juce::Button*>(control)) shown.add(button->getButtonText());
                    if (auto* label = dynamic_cast<juce::Label*>(control)) shown.add(label->getText());
                }
        }
    REQUIRE(shown.contains("Velocity Curve:"));
    REQUIRE(shown.contains("Show Docked Bottom Hover Parameter Bar"));
    for (const char* unread : {
             "Realtime Quality:",
             "Offline Render Quality:",
             "HW Safety Buffer:",
             "Turbo MIDI (vs Authentic 31.25 kbps UART)",
             "CPU Multicore Processing",
             "OpenGL UI Acceleration (restart editor)",
             "Aftertouch Curve:",
             "Enable MPE (Per-Note Bend / Slide CC74 / Pressure)",
             "Assignable Macros (1-8):",
             "Polyphony Limit (0=Def):",
             "Vintage Drift:",
             "Voice Steal Priority:",
             "Mono Note Priority:",
             "Stereo Voice Spread:",
             "Authentic Hardware DAC Character",
             "Enable Mouse Scroll-Wheel on Knobs",
             "Show Tooltips",
             "Show On-Screen Keyboard",
             "Post-FX" }) {
        CAPTURE(unread);
        CHECK_FALSE(shown.contains(unread));
    }
}

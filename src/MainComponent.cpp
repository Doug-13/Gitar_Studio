#include "MainComponent.h"
#include <BinaryData.h>
#include <cmath>

static int encontrarIndiceComboBox (const juce::ComboBox& box, const juce::String& text)
{
    for (int i = 0; i < box.getNumItems(); ++i)
        if (box.getItemText (i) == text) return i;
    return -1;
}


namespace {
const char* pedalTitles[] { "NOISE GATE", "OVERDRIVE / BOOST", "HIGH GAIN AMP", "CABINET SIM", "DELAY", "REVERB" };
const char* controlNames[][6] {
    { "Threshold", "Strength", "", "", "", "" },
    { "Drive", "Tone", "Level", "", "", "" },
    { "Gain", "Bass", "Mid", "Treble", "Presence", "Level" },
    { "Cab type", "Level", "", "", "", "" },
    { "Time", "Feedback", "Mix", "", "", "" },
    { "Size", "Decay", "Mix", "", "", "" }
};
const int controlsPerPedal[] { 2, 3, 6, 2, 3, 3 };
const juce::Colour background = juce::Colour::fromRGB (17, 20, 27);
const juce::Colour panel = juce::Colour::fromRGB (31, 37, 48);
const juce::Colour cyan = juce::Colour::fromRGB (75, 175, 242);
}

MainComponent::MainComponent()
{
    setOpaque (true);
    setSize (1240, 850);
    addAndMakeVisible (viewport);
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (14);
    viewport.setWantsKeyboardFocus (false);
    heading.setText ("GUITAR STUDIO   /   v0.3.3", juce::dontSendNotification);
    heading.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    subtitle.setText ("PEDALEIRA VIRTUAL   >   GATE  >  BOOST  >  AMP  >  CAB  >  DELAY  >  REVERB", juce::dontSendNotification);
    for (auto* l : { &heading, &subtitle, &status, &trackInfo, &inputText, &masterText, &presetText })
    {
        l->setColour (juce::Label::textColourId, juce::Colours::white);
        content.addAndMakeVisible (*l);
    }
    status.setColour (juce::Label::textColourId, juce::Colours::lightgreen);
    subtitle.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    inputText.setText ("ENTRADA", juce::dontSendNotification);
    masterText.setText ("MASTER", juce::dontSendNotification);
    presetText.setText ("PRESET", juce::dontSendNotification);
    addKnob (inputSlider, inputText, "ENTRADA", board.inputGain);
    addKnob (masterSlider, masterText, "MASTER", board.master);
    for (int i = 0; i < Pedalboard::count; ++i)
    {
        auto& ui = pedals[(size_t) i];
        ui.knobCount = controlsPerPedal[i];
        ui.title.setText (pedalTitles[i], juce::dontSendNotification);
        ui.title.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        ui.title.setColour (juce::Label::textColourId, juce::Colours::white);
        content.addAndMakeVisible (ui.title);
        content.addAndMakeVisible (ui.power);
        ui.power.setToggleState (board.modules[(size_t) i].enabled.load(), juce::dontSendNotification);
        ui.power.onClick = [this, i] { board.modules[(size_t) i].enabled.store (pedals[(size_t) i].power.getToggleState()); content.repaint(); };
        for (int k = 0; k < ui.knobCount; ++k)
            addKnob (ui.knobs[(size_t) k], ui.names[(size_t) k], controlNames[i][k], board.modules[(size_t) i].params[(size_t) k]);
    }
    for (auto* b : { &audioSettings, &savePreset, &playButton, &stopButton, &record1, &record2, &clear1, &clear2, &exportButton })
        content.addAndMakeVisible (*b);
    content.addAndMakeVisible (presetList);
    content.addAndMakeVisible (mainPower);
    mainPower.setColour (juce::TextButton::buttonColourId, juce::Colour::fromRGB (85, 32, 39));
    mainPower.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    mainPower.onClick = [this] { setPower (! audioEnabled.load()); };
    content.addAndMakeVisible (guitarMonitorButton);
    guitarMonitorButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    guitarMonitorButton.onClick = [this]
    {
        guitarMonitorEnabled.store (! guitarMonitorEnabled.load(), std::memory_order_release);
        updateGuitarMonitorUI();
    };
    updateGuitarMonitorUI();
    audioSettings.onClick = [this] { openAudioSettings(); };
    savePreset.onClick = [this] { saveCurrentPreset(); };
    presetList.onChange = [this] { if (presetList.getSelectedId() > 0) loadPreset (presetList.getText()); };
    playButton.onClick = [this] { if (audioEnabled.load()) pendingCommand.store (cmdPlay); };
    stopButton.onClick = [this] { pendingCommand.store (cmdStop); };
    record1.onClick = [this] { if (audioEnabled.load()) pendingCommand.store (cmdRec1); };
    record2.onClick = [this] { if (audioEnabled.load()) pendingCommand.store (cmdRec2); };
    clear1.onClick = [this] { pendingCommand.store (cmdClear1); };
    clear2.onClick = [this] { pendingCommand.store (cmdClear2); };
    exportButton.onClick = [this] { exportMix(); };
    // Pad controls are hosted inside the scrollable canvas.
    for (auto* label : { &padHeading, &padDetails, &padInfo, &keyCaption, &scaleCaption, &textureCaption })
    {
        label->setColour (juce::Label::textColourId, juce::Colours::white);
        content.addAndMakeVisible (*label);
    }
    padHeading.setText ("AMBIENT PAD  /  BASE HARMONICA", juce::dontSendNotification);
    padHeading.setFont (juce::FontOptions (21.0f, juce::Font::bold));
    padDetails.setText ("WAV em loop continuo | Stop imediato | Menor usa relativo maior quando nao ha WAV proprio.", juce::dontSendNotification);
    padDetails.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    keyCaption.setText ("TOM", juce::dontSendNotification);
    scaleCaption.setText ("ESCALA", juce::dontSendNotification);
    textureCaption.setText ("TEXTURA", juce::dontSendNotification);
    static const char* keys[] { "C / Do", "C# / Do#", "D / Re", "D# / Re#", "E / Mi", "F / Fa",
        "F# / Fa#", "G / Sol", "G# / Sol#", "A / La", "A# / La#", "B / Si" };
    for (int i = 0; i < 12; ++i) padKey.addItem (keys[i], i + 1);
    padScale.addItem ("Maior", 1); padScale.addItem ("Menor", 2);
    padTexture.addItem ("Warm", 1); padTexture.addItem ("Ambient", 2);
    padTexture.addItem ("Cinematic", 3); padTexture.addItem ("Worship", 4);
    for (auto* combo : { &padKey, &padScale, &padTexture }) content.addAndMakeVisible (*combo);
    padKey.setSelectedId (1, juce::dontSendNotification);
    padScale.setSelectedId (1, juce::dontSendNotification);
    padTexture.setSelectedId (4, juce::dontSendNotification);
    padKey.onChange = [this] { ambientPad.key.store (juce::jmax (0, padKey.getSelectedId() - 1)); updatePadUI(); };
    padScale.onChange = [this] { ambientPad.minor.store (padScale.getSelectedId() == 2); updatePadUI(); };
    padTexture.onChange = [this] { ambientPad.texture.store (juce::jmax (0, padTexture.getSelectedId() - 1)); updatePadUI(); };
    content.addAndMakeVisible (padPower);
    padPower.onClick = [this] {
        if (! audioEnabled.load())
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon,
                "Audio desligado", "Clique primeiro em LIGAR AUDIO para ouvir o PAD.");
            return;
        }
        if (ambientPad.playing.load (std::memory_order_acquire))
            ambientPad.stopPad();
        else
            ambientPad.startPad();
        updatePadUI();
    };
    addPadSlider (padVolume, padVolumeLabel, "VOLUME", 0.0, 1.0, .22, ambientPad.volume);
    addPadSlider (padAttack, padAttackLabel, "ATTACK (s)", 0.1, 10.0, 4.0, ambientPad.attack);
    // O Stop agora e imediato; o antigo slider Release nao e mais exibido.
    padReleaseLabel.setText ("STOP: IMEDIATO", juce::dontSendNotification);
    padReleaseLabel.setColour (juce::Label::textColourId, juce::Colours::lightgreen);
    content.addAndMakeVisible (padReleaseLabel);
    updatePadUI();
    refreshPresets();
    const auto exeFolder = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
    // The release build and the customer ZIP both include the pads folder next to the executable.
    ambientPad.loadBank (exeFolder.getChildFile ("pads"));
    setAudioChannels (1, 2);
    startTimerHz (10);
    resized();
}

MainComponent::~MainComponent() { stopTimer(); shutdownAudio(); }

void MainComponent::setPower (bool enabled)
{
    // Audio callback checks this flag before reading or processing input.
    // Device remains initialized so settings can be changed while audio is OFF.
    audioEnabled.store (enabled, std::memory_order_release);
    if (! enabled)
    {
        pendingCommand.store (cmdStop);
        running.store (false);
        recordingIndex.store (-1);
        inputLevel.store (0);
        outputLevel.store (0);
    }
    mainPower.setButtonText (enabled ? "DESLIGAR AUDIO" : "LIGAR AUDIO");
    mainPower.setColour (juce::TextButton::buttonColourId,
        enabled ? juce::Colour::fromRGB (30, 105, 78) : juce::Colour::fromRGB (85, 32, 39));
    if (! enabled) ambientPad.stopPad();
    updatePadUI();
    content.repaint();
}


void MainComponent::updateGuitarMonitorUI()
{
    const bool enabled = guitarMonitorEnabled.load (std::memory_order_acquire);
    guitarMonitorButton.setButtonText (enabled ? "MONITOR GUITARRA: ON" : "MONITOR GUITARRA: OFF");
    guitarMonitorButton.setColour (juce::TextButton::buttonColourId,
        enabled ? juce::Colour::fromRGB (30, 105, 78) : juce::Colour::fromRGB (85, 32, 39));
}

void MainComponent::addKnob (juce::Slider& s, juce::Label& name, const juce::String& title, std::atomic<float>& value)
{
    name.setText (title, juce::dontSendNotification);
    name.setJustificationType (juce::Justification::centred);
    name.setColour (juce::Label::textColourId, juce::Colours::white);
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 53, 19);
    s.setRange (0.0, 1.0, 0.01);
    s.setValue (value.load());
    s.onValueChange = [&s, &value] { value.store ((float) s.getValue(), std::memory_order_relaxed); };
    s.setColour (juce::Slider::rotarySliderFillColourId, cyan);
    content.addAndMakeVisible (s);
    content.addAndMakeVisible (name);
}

void MainComponent::prepareToPlay (int, double sr)
{
    currentSampleRate = sr;
    displayedSampleRate.store (sr);
    board.prepare (sr);
    ambientPad.prepare (sr);
    const auto capacity = (size_t) (sr * maxSeconds);
    for (int i = 0; i < 2; ++i)
    {
        tracks[(size_t) i].samples.assign (capacity, 0.0f);
        tracks[(size_t) i].length = 0;
        visibleLengths[i].store (0);
    }
    running.store (false);
    recordingIndex.store (-1);
    pendingCommand.store (none);
    playhead = 0;
    visiblePosition.store (0);
}

void MainComponent::releaseResources() {}

void MainComponent::getNextAudioBlock (const juce::AudioSourceChannelInfo& info)
{
    auto& b = *info.buffer;
    if (! audioEnabled.load (std::memory_order_acquire))
    {
        b.clear (info.startSample, info.numSamples);
        inputLevel.store (0);
        outputLevel.store (0);
        return;
    }
    const auto cmd = pendingCommand.exchange (none);
    if (cmd != none)
    {
        if (cmd == cmdStop) { running.store (false); recordingIndex.store (-1); playhead = 0; }
        else if (cmd == cmdPlay) { running.store (true); recordingIndex.store (-1); playhead = 0; }
        else if (cmd == cmdRec1 || cmd == cmdRec2)
        {
            const int t = cmd == cmdRec1 ? 0 : 1;
            // Only modify track memory from the audio callback.
            tracks[(size_t) t].length = 0;
            visibleLengths[t].store (0);
            playhead = 0;
            running.store (true);
            recordingIndex.store (t);
        }
        else if (cmd == cmdClear1 || cmd == cmdClear2)
        {
            const int t = cmd == cmdClear1 ? 0 : 1;
            if (recordingIndex.load() == t) { running.store (false); recordingIndex.store (-1); }
            tracks[(size_t) t].length = 0;
            visibleLengths[t].store (0);
            playhead = 0;
        }
    }
    const int rec = recordingIndex.load (std::memory_order_relaxed);
    const bool active = running.load (std::memory_order_relaxed);
    const int longest = juce::jmax (tracks[0].length, tracks[1].length);
    const int capacity = (int) tracks[0].samples.size();
    float inPeak = 0, outPeak = 0;
    // Safe on common mono-in/stereo-out devices. JUCE audio buffer input is channel 0.
    for (int i = 0; i < info.numSamples; ++i)
    {
        const int sample = info.startSample + i;
        const float dry = b.getNumChannels() > 0 ? b.getSample (0, sample) : 0.0f;
        inPeak = juce::jmax (inPeak, std::abs (dry));
        // PAD and guitar are independent: do not amplify a noisy PC input when
        // the guitar monitor is OFF. Raw input level is still shown for diagnosis.
        const auto padSample = ambientPad.processStereo();
        const float guitarSample = guitarMonitorEnabled.load (std::memory_order_relaxed)
            ? board.process (dry) : 0.0f;
        // Keep guitar centered; keep the sampled PAD stereo.
        const float processed = Pedalboard::clamp (guitarSample + 0.5f * (padSample.left + padSample.right));
        float out = processed;
        if (active)
        {
            for (int t = 0; t < 2; ++t)
            {
                auto& track = tracks[(size_t) t];
                if (t == rec)
                {
                    if (playhead < capacity)
                    {
                        track.samples[(size_t) playhead] = processed;
                        track.length = juce::jmax (track.length, playhead + 1);
                    }
                }
                else if (track.length > 0)
                {
                    const int p = rec >= 0 ? playhead : playhead % track.length;
                    if (p < track.length) out += track.samples[(size_t) p] * 0.65f;
                }
            }
            ++playhead;
            if (rec >= 0 && playhead >= capacity)
                { running.store (false); recordingIndex.store (-1); playhead = 0; }
            else if (rec < 0 && longest > 0 && playhead >= longest)
                playhead = 0;
        }
        out = Pedalboard::clamp (out);
        outPeak = juce::jmax (outPeak, std::abs (out));
        // Stereo PAD is monitored without feeding guitar effects. Track recording remains mono.
        const float monoPad = 0.5f * (padSample.left + padSample.right);
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            const float side = (ch == 0 ? padSample.left : padSample.right) - monoPad;
            b.setSample (ch, sample, Pedalboard::clamp (out + side));
        }
    }
    inputLevel.store (inPeak);
    outputLevel.store (outPeak);
    visiblePosition.store (playhead);
    for (int t = 0; t < 2; ++t) visibleLengths[t].store (tracks[(size_t) t].length);
}

void MainComponent::timerCallback()
{
    const double sr = juce::jmax (1.0, displayedSampleRate.load());
    const auto mode = ! audioEnabled.load() ? "AUDIO DESLIGADO" : recordingIndex.load() == 0 ? "GRAVANDO PISTA 1" : recordingIndex.load() == 1 ? "GRAVANDO PISTA 2" : running.load() ? "REPRODUZINDO" : (guitarMonitorEnabled.load() ? "PRONTO / GUITARRA ON" : "PRONTO / GUITARRA OFF");
    status.setText (juce::String (mode) + "    |    " + juce::String (visiblePosition.load() / sr, 1) + " s"
       + "    |    IN: " + juce::String (inputLevel.load(), 2) + "    OUT: " + juce::String (outputLevel.load(), 2), juce::dontSendNotification);
    padInfo.setText ("PAD: " + juce::String (ambientPad.playing.load() ? "TOCANDO" : "PARADO")
        + "   |   Samples: " + juce::String (ambientPad.clipsLoaded) + "/24   |   Tom: " + padKey.getText() + "   |   " + padScale.getText(), juce::dontSendNotification);
    trackInfo.setText ("Pista 1: " + juce::String (visibleLengths[0].load() / sr, 1) + " s"
        + "      |      Pista 2: " + juce::String (visibleLengths[1].load() / sr, 1) + " s"
        + "      |      Maximo: 120 s por pista", juce::dontSendNotification);
}

void MainComponent::openAudioSettings()
{
    juce::DialogWindow::LaunchOptions opts;
    opts.dialogTitle = "Configurar entrada e saida";
    opts.dialogBackgroundColour = panel;
    opts.escapeKeyTriggersCloseButton = true;
    opts.useNativeTitleBar = true;
    opts.resizable = false;
    opts.content.setOwned (new juce::AudioDeviceSelectorComponent (deviceManager, 0, 2, 0, 2, false, false, true, false));
    opts.content->setSize (580, 440);
    opts.launchAsync();
}

juce::File MainComponent::presetsFolder() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("GuitarStudio").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

void MainComponent::refreshPresets()
{
    const juce::String oldSelection = presetList.getText();
    presetList.clear (juce::dontSendNotification);
    int id = 1;
    for (const auto& name : { "Clean Bright", "Crunch Rock", "Heavy Rhythm", "Lead High Gain", "Ambient Solo" })
        presetList.addItem (name, id++);
    for (const auto& f : presetsFolder().findChildFiles (juce::File::findFiles, false, "*.json"))
        if (encontrarIndiceComboBox (presetList, f.getFileNameWithoutExtension()) < 0)
            presetList.addItem (f.getFileNameWithoutExtension(), id++);
    if (encontrarIndiceComboBox (presetList, oldSelection) >= 0)
        presetList.setText (oldSelection, juce::dontSendNotification);
    else
        presetList.setSelectedId (3, juce::dontSendNotification);
}

void MainComponent::loadPreset (const juce::String& name)
{
    juce::var root;
    auto file = presetsFolder().getChildFile (juce::File::createLegalFileName (name) + ".json");
    if (file.existsAsFile()) root = juce::JSON::parse (file);
    else
    {
        // Built-in snapshots are generated deterministically, and can be edited and saved.
        const int choice = name == "Clean Bright" ? 0 : name == "Crunch Rock" ? 1 : name == "Heavy Rhythm" ? 2 : name == "Lead High Gain" ? 3 : 4;
        const float gains[] { .08f, .45f, .79f, .89f, .19f };
        const bool active[][6] {
            { true, false, true, true, false, true },
            { true, true, true, true, false, false },
            { true, true, true, true, false, false },
            { true, true, true, true, true, true },
            { true, false, true, true, true, true }
        };
        board.modules[Pedalboard::amp].params[0].store (gains[choice]);
        board.modules[Pedalboard::delay].params[2].store (choice == 3 ? .22f : .35f);
        board.modules[Pedalboard::reverb].params[2].store (choice == 4 ? .38f : .14f);
        for (int i = 0; i < Pedalboard::count; ++i)
            board.modules[(size_t) i].enabled.store (active[choice][i]);
    }
    if (auto* obj = root.getDynamicObject())
    {
        board.inputGain.store ((float) (double) obj->getProperty ("input"));
        board.master.store ((float) (double) obj->getProperty ("master"));
        auto modules = obj->getProperty ("modules");
        if (auto* arr = modules.getArray())
            for (int i = 0; i < Pedalboard::count && i < arr->size(); ++i)
                if (auto* m = (*arr)[i].getDynamicObject())
                {
                    board.modules[(size_t) i].enabled.store ((bool) m->getProperty ("enabled"));
                    {
                        juce::var valuesVar = m->getProperty ("values");
                        if (auto* values = valuesVar.getArray())
                            for (int k = 0; k < 6 && k < values->size(); ++k)
                                board.modules[(size_t) i].params[(size_t) k].store (juce::jlimit (0.0f, 1.0f, (float) (double) (*values)[k]));
                    }
                }
    }
    inputSlider.setValue (board.inputGain.load(), juce::dontSendNotification);
    masterSlider.setValue (board.master.load(), juce::dontSendNotification);
    for (int i = 0; i < Pedalboard::count; ++i)
    {
        pedals[(size_t) i].power.setToggleState (board.modules[(size_t) i].enabled.load(), juce::dontSendNotification);
        for (int k = 0; k < pedals[(size_t) i].knobCount; ++k)
            pedals[(size_t) i].knobs[(size_t) k].setValue (board.modules[(size_t) i].params[(size_t) k].load(), juce::dontSendNotification);
    }
}

void MainComponent::saveCurrentPreset()
{
    juce::String name = juce::File::createLegalFileName (presetList.getText().trim());
    if (name.isEmpty()) name = "Meu Preset";
    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty ("version", "0.3.1");
    root->setProperty ("input", board.inputGain.load());
    root->setProperty ("master", board.master.load());
    juce::Array<juce::var> modules;
    for (int i = 0; i < Pedalboard::count; ++i)
    {
        juce::DynamicObject::Ptr m = new juce::DynamicObject();
        m->setProperty ("enabled", board.modules[(size_t) i].enabled.load());
        juce::Array<juce::var> values;
        for (int k = 0; k < 6; ++k) values.add (board.modules[(size_t) i].params[(size_t) k].load());
        m->setProperty ("values", juce::var (values));
        modules.add (juce::var (m.get()));
    }
    root->setProperty ("modules", juce::var (modules));
    const auto target = presetsFolder().getChildFile (name + ".json");
    if (! target.replaceWithText (juce::JSON::toString (juce::var (root.get()), true)))
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Erro", "Nao foi possivel salvar o preset.");
    else
    {
        refreshPresets();
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Preset salvo", "Salvo em:\n" + target.getFullPathName());
    }
}

void MainComponent::exportMix()
{
    juce::AudioSampleBuffer mix;
    int count = 0;
    double sr = 44100.0;
    {
        const juce::ScopedLock lock (deviceManager.getAudioCallbackLock());
        running.store (false);
        recordingIndex.store (-1);
        pendingCommand.store (none);
        count = juce::jmax (tracks[0].length, tracks[1].length);
        sr = currentSampleRate;
        if (count > 0)
        {
            mix.setSize (2, count);
            for (int s = 0; s < count; ++s)
            {
                float v = 0;
                for (const auto& t : tracks) if (s < t.length) v += t.samples[(size_t) s] * 0.65f;
                v = Pedalboard::clamp (v);
                mix.setSample (0, s, v);
                mix.setSample (1, s, v);
            }
        }
    }
    if (count == 0)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Sem gravacoes", "Grave uma pista antes de exportar.");
        return;
    }
    const auto target = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getNonexistentChildFile ("GuitarStudio_Mix", ".wav", false);
    juce::WavAudioFormat format;
    auto stream = std::unique_ptr<juce::FileOutputStream> (target.createOutputStream());
    if (! stream) { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Erro", "Nao foi possivel criar o WAV."); return; }
    std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (stream.get(), sr, 2, 16, {}, 0));
    if (! writer) { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Erro", "Falha ao preparar WAV."); return; }
    stream.release();
    const bool ok = writer->writeFromAudioSampleBuffer (mix, 0, count);
    writer.reset();
    juce::AlertWindow::showMessageBoxAsync (ok ? juce::MessageBoxIconType::InfoIcon : juce::MessageBoxIconType::WarningIcon,
        ok ? "Exportacao concluida" : "Erro na exportacao", ok ? "Arquivo salvo em:\n" + target.getFullPathName() : "Erro ao salvar WAV.");
}

void MainComponent::addPadSlider (juce::Slider& slider, juce::Label& label, const juce::String& name,
                                  double low, double high, double initial, std::atomic<float>& value)
{
    label.setText (name, juce::dontSendNotification);
    label.setColour (juce::Label::textColourId, juce::Colours::white);
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 65, 25);
    slider.setRange (low, high, .01);
    slider.setValue (initial, juce::dontSendNotification);
    slider.setColour (juce::Slider::trackColourId, cyan);
    slider.onValueChange = [&slider, &value] { value.store ((float) slider.getValue()); };
    value.store ((float) initial);
    content.addAndMakeVisible (label);
    content.addAndMakeVisible (slider);
}

void MainComponent::updatePadUI()
{
    padPower.setButtonText (ambientPad.playing.load() ? "STOP PAD" : "PLAY PAD");
    padPower.setColour (juce::TextButton::buttonColourId,
        ambientPad.playing.load() ? juce::Colour::fromRGB (135, 54, 75) : juce::Colour::fromRGB (43, 104, 83));
    content.repaint();
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (background);
}

void MainComponent::paintCanvas (juce::Graphics& g)
{
    g.fillAll (background);
    const int w = content.getWidth();
    for (int i = 0; i < Pedalboard::count; ++i)
    {
        const int col = i % 3, row = i / 3;
        const int x = 25 + col * ((w - 40) / 3);
        const int width = (w - 40) / 3 - 15;
        const int y = 160 + row * 255;
        g.setColour (panel);
        g.fillRoundedRectangle ((float) x, (float) y, (float) width, 238.0f, 12.0f);
        const void* images[] { BinaryData::gate_png, BinaryData::boost_png,
            BinaryData::amp_png, BinaryData::cab_png, BinaryData::delay_png, BinaryData::reverb_png };
        const int sizes[] { BinaryData::gate_pngSize, BinaryData::boost_pngSize,
            BinaryData::amp_pngSize, BinaryData::cab_pngSize, BinaryData::delay_pngSize, BinaryData::reverb_pngSize };
        const auto artwork = juce::ImageCache::getFromMemory (images[i], sizes[i]);
        if (artwork.isValid())
        {
            g.setOpacity (pedals[(size_t) i].power.getToggleState() ? 1.0f : 0.55f);
            g.drawImageWithin (artwork, x + 14, y + 51, 112, 160, juce::RectanglePlacement::centred, false);
            g.setOpacity (1.0f);
        }
        g.setColour (pedals[(size_t) i].power.getToggleState() ? cyan : juce::Colours::darkgrey);
        g.fillRoundedRectangle ((float) x + 13.0f, (float) y + 12.0f, 5.0f, 31.0f, 2.0f);
    }
    g.setColour (panel);
    g.fillRoundedRectangle (25.0f, 678.0f, (float) w - 50.0f, 175.0f, 12.0f);
    g.setColour (panel);
    g.fillRoundedRectangle (25.0f, 878.0f, (float) w - 50.0f, 315.0f, 12.0f);
    g.setColour (cyan);
    g.fillRoundedRectangle (40.0f, 896.0f, 5.0f, 36.0f, 2.0f);
    g.setColour (juce::Colours::darkgrey);
    g.drawLine (42.0f, 1206.0f, (float) w - 42.0f, 1206.0f);
}

void MainComponent::resized()
{
    viewport.setBounds (0, 0, getWidth(), getHeight());
    const int oldY = viewport.getViewPositionY();
    const int w = juce::jmax (1100, getWidth() - 17);
    content.setSize (w, 1250);
    viewport.setViewPosition (0, oldY);
    heading.setBounds (25, 12, 420, 40);
    subtitle.setBounds (27, 53, w - 50, 25);
    audioSettings.setBounds (w - 226, 20, 200, 36);
    mainPower.setBounds (w - 425, 20, 185, 36);
    guitarMonitorButton.setBounds (450, 101, 235, 36);
    inputText.setBounds (25, 91, 80, 20);
    inputSlider.setBounds (104, 80, 116, 75);
    masterText.setBounds (229, 91, 80, 20);
    masterSlider.setBounds (309, 80, 116, 75);
    presetText.setBounds (w - 520, 101, 60, 25);
    presetList.setBounds (w - 455, 100, 255, 28);
    savePreset.setBounds (w - 192, 99, 164, 30);
    const int columnWidth = (w - 40) / 3;
    for (int i = 0; i < Pedalboard::count; ++i)
    {
        const int x = 25 + (i % 3) * columnWidth;
        const int y = 160 + (i / 3) * 255;
        const int inner = columnWidth - 30;
        auto& ui = pedals[(size_t) i];
        ui.title.setBounds (x + 25, y + 13, inner - 110, 28);
        ui.power.setBounds (x + inner - 80, y + 14, 85, 27);
        const int perRow = ui.knobCount > 3 ? 3 : ui.knobCount;
        const int slotWidth = (inner - 110) / juce::jmax (1, perRow);
        for (int k = 0; k < ui.knobCount; ++k)
        {
            const int col = k % 3;
            const int row = k / 3;
            const int actualCol = ui.knobCount <= 3 ? k : col;
            const int px = x + 132 + actualCol * slotWidth;
            const int py = y + 55 + row * 87;
            ui.names[(size_t) k].setBounds (px, py, slotWidth - 7, 20);
            ui.knobs[(size_t) k].setBounds (px + juce::jmax (0, (slotWidth - 72) / 2), py + 20, 72, 65);
        }
    }
    trackInfo.setBounds (43, 685, w - 80, 30);
    const int slot = (w - 110) / 4;
    auto place = [slot] (juce::TextButton& b, int col, int row) { b.setBounds (42 + col * (slot + 9), 727 + row * 47, slot, 38); };
    place (playButton, 0, 0); place (stopButton, 1, 0); place (record1, 2, 0); place (record2, 3, 0);
    place (clear1, 0, 1); place (clear2, 1, 1);
    exportButton.setBounds (42 + 2 * (slot + 9), 774, 2 * slot + 9, 38);
    status.setBounds (30, 855, w - 50, 23);

    padHeading.setBounds (56, 890, 480, 36);
    padDetails.setBounds (56, 930, w - 120, 25);
    keyCaption.setBounds (55, 974, 62, 25);
    padKey.setBounds (112, 974, 160, 30);
    scaleCaption.setBounds (292, 974, 72, 25);
    padScale.setBounds (364, 974, 140, 30);
    textureCaption.setBounds (524, 974, 80, 25);
    padTexture.setBounds (604, 974, 180, 30);
    padPower.setBounds (w - 236, 970, 181, 38);
    padVolumeLabel.setBounds (56, 1030, 120, 25);
    padVolume.setBounds (172, 1025, 350, 38);
    padAttackLabel.setBounds (56, 1080, 120, 25);
    padAttack.setBounds (172, 1075, 350, 38);
    padReleaseLabel.setBounds (550, 1080, 310, 25);
    padRelease.setBounds (673, 1075, 350, 38);
    padInfo.setBounds (56, 1148, w - 110, 28);
}

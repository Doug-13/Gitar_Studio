#pragma once
#include <JuceHeader.h>
#include "dsp/Pedalboard.h"
#include "dsp/AmbientPad.h"
#include <array>
#include <atomic>
#include <vector>

class MainComponent final : public juce::AudioAppComponent, private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;
    void prepareToPlay (int, double) override;
    void getNextAudioBlock (const juce::AudioSourceChannelInfo&) override;
    void releaseResources() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    static constexpr int maxSeconds = 120;
    struct Track { std::vector<float> samples; int length = 0; };
    enum Command { none, cmdPlay, cmdStop, cmdRec1, cmdRec2, cmdClear1, cmdClear2 };
    std::array<Track, 2> tracks;
    std::atomic<int> pendingCommand { none }, recordingIndex { -1 }, visiblePosition { 0 }, visibleLengths[2] {};
    std::atomic<bool> running { false }, audioEnabled { false }, guitarMonitorEnabled { false };
    std::atomic<float> inputLevel { 0 }, outputLevel { 0 };
    std::atomic<double> displayedSampleRate { 44100.0 };
    double currentSampleRate = 44100.0;
    int playhead = 0;
    Pedalboard board;
    AmbientPad ambientPad;
    class ContentCanvas final : public juce::Component
    {
    public:
        explicit ContentCanvas (MainComponent& o) : owner (o) {}
        void paint (juce::Graphics& g) override { owner.paintCanvas (g); }
    private:
        MainComponent& owner;
    };
    juce::Viewport viewport;
    ContentCanvas content { *this };
    void paintCanvas (juce::Graphics&);
    struct PedalUI
    {
        juce::Label title;
        juce::ToggleButton power { "LIGADO" };
        std::array<juce::Slider, 6> knobs;
        std::array<juce::Label, 6> names;
        int knobCount = 0;
    };
    std::array<PedalUI, Pedalboard::count> pedals;
    juce::Label heading, subtitle, status, trackInfo, inputText, masterText, presetText;
    juce::Slider inputSlider, masterSlider;
    juce::ComboBox presetList;
    juce::Label padHeading, padDetails, padInfo;
    juce::Label keyCaption, scaleCaption, textureCaption;
    juce::ComboBox padKey, padScale, padTexture;
    juce::TextButton padPower { "PLAY PAD" };
    juce::Slider padVolume, padAttack, padRelease;
    juce::Label padVolumeLabel, padAttackLabel, padReleaseLabel;
    void addPadSlider (juce::Slider&, juce::Label&, const juce::String&, double, double, double, std::atomic<float>&);
    void updatePadUI();
    juce::TextButton mainPower { "LIGAR AUDIO" };
    juce::TextButton guitarMonitorButton { "MONITOR GUITARRA: OFF" };
    juce::TextButton audioSettings { "Dispositivos de audio" }, savePreset { "Salvar preset" },
        playButton { "PLAY" }, stopButton { "STOP" }, record1 { "GRAVAR PISTA 1" }, record2 { "GRAVAR PISTA 2" },
        clear1 { "Limpar 1" }, clear2 { "Limpar 2" }, exportButton { "Exportar WAV" };
    void timerCallback() override;
    void setPower (bool enabled);
    void updateGuitarMonitorUI();
    void addKnob (juce::Slider&, juce::Label&, const juce::String&, std::atomic<float>&);
    void openAudioSettings();
    void exportMix();
    void loadPreset (const juce::String&);
    void saveCurrentPreset();
    juce::File presetsFolder() const;
    void refreshPresets();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

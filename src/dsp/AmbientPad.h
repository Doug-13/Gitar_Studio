#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cmath>

// WAV-based worship PAD player. 24 stereo loops loaded on GUI thread before audio starts.
// Supply properly licensed WAV files using the names C_major.wav ... B_minor.wav.
// Processing callback: no locks, heap allocation, filesystem or decoding.
struct AmbientPad
{
    struct Stereo { float left = 0.0f, right = 0.0f; };
    struct Clip { juce::AudioBuffer<float> audio; double sampleRate = 22050.0; };
    std::array<Clip, 24> bank;
    std::atomic<bool> playing { false }, minor { false }, restartRequested { false };
    std::atomic<int> key { 0 }, texture { 3 };
    std::atomic<float> volume { 0.20f }, attack { 4.0f }, release { 9.0f };
    double sampleRate = 44100.0;
    double position = 0.0, previousPosition = 0.0;
    float envelope = 0.0f, transition = 1.0f;
    float filterL = 0.0f, filterR = 0.0f;
    int currentClip = -1, previousClip = -1;
    int clipsLoaded = 0;

    void loadBank (const juce::File& folder)
    {
        juce::AudioFormatManager manager;
        manager.registerBasicFormats();
        static constexpr const char* names[] { "C", "Cs", "D", "Ds", "E", "F", "Fs", "G", "Gs", "A", "As", "B" };
        clipsLoaded = 0;
        for (int mode = 0; mode < 2; ++mode)
        for (int k = 0; k < 12; ++k)
        {
            const auto filename = juce::String (names[k]) + (mode == 0 ? "_major.wav" : "_minor.wav");
            auto file = folder.getChildFile (filename);
            std::unique_ptr<juce::AudioFormatReader> reader (manager.createReaderFor (file));
            if (reader == nullptr || reader->lengthInSamples < 1000 || reader->lengthInSamples > (juce::int64) reader->sampleRate * 120)
                continue;
            auto& clip = bank[(size_t) (mode * 12 + k)];
            const int length = (int) reader->lengthInSamples;
            clip.audio.setSize (2, length);
            clip.sampleRate = reader->sampleRate;
            if (reader->read (&clip.audio, 0, length, 0, true, true))
            {
                if (reader->numChannels == 1)
                    clip.audio.copyFrom (1, 0, clip.audio, 0, 0, length);
                ++clipsLoaded;
            }
            else clip.audio.setSize (0, 0);
        }
    }

    // Nao altera posicoes a partir da thread da interface: o callback faz o reset.
    void startPad() noexcept
    {
        restartRequested.store (true, std::memory_order_release);
        playing.store (true, std::memory_order_release);
    }

    void stopPad() noexcept
    {
        playing.store (false, std::memory_order_release);
    }

    void prepare (double sr) noexcept
    {
        sampleRate = juce::jmax (8000.0, sr);
        position = previousPosition = 0.0;
        envelope = 0.0f;
        transition = 1.0f;
        currentClip = previousClip = -1;
        filterL = filterR = 0.0f;
    }

    static double wrap (double x, double length) noexcept
    {
        while (x >= length) x -= length;
        return x;
    }

    Stereo readClip (int index, double p) const noexcept
    {
        if (index < 0 || index >= 24) return {};
        const auto& clip = bank[(size_t) index];
        const int size = clip.audio.getNumSamples();
        if (size < 1000) return {};
        const int overlap = juce::jlimit (1, size / 4, (int) clip.sampleRate);
        const double loop = (double) (size - overlap);
        p = wrap (p, loop);
        const int i = (int) p;
        const float fraction = (float) (p - (double) i);
        Stereo result;
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* data = clip.audio.getReadPointer (ch);
            auto lerp = [data, size] (int a, float f) noexcept
            {
                return data[a] + (data[juce::jmin (size - 1, a + 1)] - data[a]) * f;
            };
            float v = lerp (i, fraction);
            if (i < overlap)
            {
                // Crossfade the loop seam with audio from the final second.
                const float blend = (float) p / (float) overlap;
                v = lerp (size - overlap + i, fraction) * (1.0f - blend) + v * blend;
            }
            if (ch == 0) result.left = v;
            else result.right = v;
        }
        return result;
    }

    Stereo processStereo() noexcept
    {
        const bool enabled = playing.load (std::memory_order_acquire);
        // STOP REAL: nenhuma cauda, nenhum release e nenhuma amostra adicional.
        // O audio zera no proximo sample processado pelo callback.
        if (! enabled)
        {
            position = previousPosition = 0.0;
            envelope = 0.0f;
            transition = 1.0f;
            currentClip = previousClip = -1;
            filterL = filterR = 0.0f;
            return {};
        }
        if (restartRequested.exchange (false, std::memory_order_acq_rel))
        {
            position = previousPosition = 0.0;
            envelope = 0.0f;
            transition = 1.0f;
            currentClip = previousClip = -1;
            filterL = filterR = 0.0f;
        }
        const int selectedKey = juce::jlimit (0, 11, key.load (std::memory_order_relaxed));
        const bool isMinor = minor.load (std::memory_order_relaxed);
        int wanted = selectedKey + (isMinor ? 12 : 0);
        // Se nao existir arquivo menor, utilizar seu relativo maior.
        // Ex.: Em -> G_major.wav; Dm -> F_major.wav.
        if (isMinor && bank[(size_t) wanted].audio.getNumSamples() < 1000)
            wanted = (selectedKey + 3) % 12;
        if (wanted != currentClip)
        {
            previousClip = currentClip;
            previousPosition = position;
            currentClip = wanted;
            position = 0.0;
            transition = previousClip < 0 ? 1.0f : 0.0f;
        }
        // Attack suave apenas no PLAY. STOP nao executa fade-out.
        const float seconds = juce::jmax (0.1f, attack.load (std::memory_order_relaxed));
        const float step = 1.0f - std::exp (-1.0f / (seconds * (float) sampleRate));
        envelope += (1.0f - envelope) * step;
        auto now = readClip (currentClip, position);
        const auto& clip = bank[(size_t) currentClip];
        if (clip.audio.getNumSamples() > 1000)
        {
            position = wrap (position + clip.sampleRate / sampleRate,
                (double) (clip.audio.getNumSamples() - juce::jlimit (1, clip.audio.getNumSamples() / 4, (int) clip.sampleRate)));
        }
        if (transition < 1.0f)
        {
            auto before = readClip (previousClip, previousPosition);
            const auto& old = bank[(size_t) previousClip];
            if (old.audio.getNumSamples() > 1000)
            {
                previousPosition = wrap (previousPosition + old.sampleRate / sampleRate,
                    (double) (old.audio.getNumSamples() - juce::jlimit (1, old.audio.getNumSamples() / 4, (int) old.sampleRate)));
            }
            const float a = std::sin (transition * juce::MathConstants<float>::halfPi);
            const float b = std::cos (transition * juce::MathConstants<float>::halfPi);
            now.left = now.left * a + before.left * b;
            now.right = now.right * a + before.right * b;
            transition = juce::jmin (1.0f, transition + 1.0f / (2.0f * (float) sampleRate));
        }
        // Texture adjusts warmth without adding oscillator hiss.
        const int t = juce::jlimit (0, 3, texture.load (std::memory_order_relaxed));
        const float cutoffs[] { 900.0f, 1500.0f, 1200.0f, 1700.0f };
        const float alpha = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * cutoffs[t] / (float) sampleRate);
        filterL += (now.left - filterL) * alpha;
        filterR += (now.right - filterR) * alpha;
        const float level = envelope * juce::jlimit (0.0f, 1.0f, volume.load (std::memory_order_relaxed)) * 0.70f;
        return { filterL * level, filterR * level };
    }
};

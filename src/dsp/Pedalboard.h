#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

// Single audio-thread-owned DSP state. The UI only touches atomic parameters.
struct Pedalboard
{
    enum Id { gate, boost, amp, cabinet, delay, reverb, count };
    struct Module
    {
        std::atomic<bool> enabled { true };
        std::array<std::atomic<float>, 6> params;
        Module() { for (auto& p : params) p.store (0.5f); }
    };
    std::array<Module, count> modules;
    std::atomic<float> inputGain { 0.35f }, master { 0.30f };
    double sampleRate = 44100.0;
    float envelope = 0, gateGain = 0, inputLowState = 0, driveToneState = 0, ampLow = 0, ampMidLow = 0, cabLow = 0, cabHigh = 0;
    std::vector<float> delayLine, reverbLine;
    int delayIndex = 0, reverbIndex = 0;

    Pedalboard()
    {
        const float defaults[count][6] = {
            { .15f, .65f }, { .42f, .55f, .55f },
            { .76f, .65f, .57f, .65f, .56f, .65f },
            { .75f, .58f }, { .31f, .27f, .18f }, { .45f, .40f, .15f }
        };
        for (int i = 0; i < count; ++i)
            for (int j = 0; j < 6; ++j) modules[(size_t) i].params[(size_t) j].store (defaults[i][j]);
        modules[(size_t) delay].enabled.store (false);
        modules[(size_t) reverb].enabled.store (false);
    }
    static float clamp (float x) noexcept { return juce::jlimit (-1.0f, 1.0f, x); }
    static float lpStep (float x, float& state, float hz, float sr) noexcept
    {
        const float a = 1.0f - std::exp (-6.2831853f * hz / sr);
        state += a * (x - state);
        return state;
    }
    void prepare (double sr)
    {
        sampleRate = juce::jmax (8000.0, sr);
        delayLine.assign ((size_t) (sampleRate * 1.5), 0);
        reverbLine.assign ((size_t) (sampleRate * 1.2), 0);
        delayIndex = reverbIndex = 0;
        envelope = gateGain = inputLowState = driveToneState = ampLow = ampMidLow = cabLow = cabHigh = 0;
    }
    float process (float in) noexcept
    {
        const float sr = (float) sampleRate;
        auto p = [this] (Id id, int index) noexcept { return modules[(size_t) id].params[(size_t) index].load (std::memory_order_relaxed); };
        auto on = [this] (Id id) noexcept { return modules[(size_t) id].enabled.load (std::memory_order_relaxed); };
        // Remove sub-bass/rumble before amplification (one-pole HP around 75 Hz).
        inputLowState = lpStep (in, inputLowState, 75.0f, sr);
        float x = (in - inputLowState) * (0.3f + 5.0f * inputGain.load (std::memory_order_relaxed));
        if (on (gate))
        {
            // The former gate kept up to 35% of the hiss even when fully closed.
            // This gate reaches true silence below the threshold; its envelope
            // and gain are smoothed separately to prevent abrupt switching.
            const float amplitude = std::abs (x);
            envelope += (amplitude - envelope) * (amplitude > envelope ? 0.018f : 0.0004f);
            const float threshold = 0.001f + p (gate, 0) * 0.095f;
            const float openness = juce::jlimit (0.0f, 1.0f, (envelope - threshold) / 0.014f);
            const float targetGain = std::pow (openness, 1.0f + 3.0f * p (gate, 1));
            gateGain += (targetGain - gateGain) * (targetGain > gateGain ? 0.016f : 0.0015f);
            if (gateGain < 0.000001f && targetGain == 0.0f) gateGain = 0.0f;
            x *= gateGain;
        }
        if (on (boost))
        {
            const float drive = 1.0f + p (boost, 0) * 16.0f;
            x = std::tanh (x * drive) / std::tanh (drive);
            x = lpStep (x, driveToneState, 950.0f + p (boost, 1) * 9000.0f, sr);
            x *= 0.30f + p (boost, 2) * 1.2f;
        }
        if (on (amp))
        {
            const float drive = 1.0f + p (amp, 0) * 80.0f;
            x = std::tanh (x * drive) * (0.3f + p (amp, 5) * 0.9f);
            const float low = lpStep (x, ampLow, 170.0f, sr);
            const float midLow = lpStep (x, ampMidLow, 1500.0f, sr);
            const float mid = midLow - low;
            const float high = x - midLow;
            x = low * (0.3f + p (amp, 1) * 1.4f)
              + mid * (0.3f + p (amp, 2) * 1.4f)
              + high * (0.3f + p (amp, 3) * 1.4f);
            x = std::tanh (x * (0.7f + p (amp, 4) * 1.1f));
        }
        if (on (cabinet))
        {
            // Approximation only; not a measured speaker impulse response.
            const int type = juce::jlimit (0, 2, (int) std::round (p (cabinet, 0) * 2.0f));
            const float cutoff[] { 4200.0f, 5400.0f, 6600.0f };
            const float low = lpStep (x, cabLow, cutoff[type], sr);
            const float bass = lpStep (low, cabHigh, 95.0f, sr);
            x = (low - bass * 0.65f) * (0.4f + p (cabinet, 1) * 0.85f);
        }
        if (on (delay) && ! delayLine.empty())
        {
            const int length = (int) delayLine.size();
            const int offset = juce::jlimit (1, length - 1, (int) ((0.07f + p (delay, 0) * 0.9f) * sr));
            const int readIndex = (delayIndex + length - offset) % length;
            const float echo = delayLine[(size_t) readIndex];
            delayLine[(size_t) delayIndex] = clamp (x + echo * p (delay, 1) * 0.8f);
            delayIndex = (delayIndex + 1) % length;
            x = x * (1.0f - p (delay, 2)) + echo * p (delay, 2);
        }
        if (on (reverb) && ! reverbLine.empty())
        {
            const int length = (int) reverbLine.size();
            const int offset = juce::jlimit (1, length - 1, (int) ((0.07f + p (reverb, 0) * 0.38f) * sr));
            const int readIndex = (reverbIndex + length - offset) % length;
            const float wet = reverbLine[(size_t) readIndex];
            reverbLine[(size_t) reverbIndex] = clamp (x + wet * (0.18f + p (reverb, 1) * 0.70f));
            reverbIndex = (reverbIndex + 1) % length;
            x = x * (1.0f - p (reverb, 2)) + wet * p (reverb, 2);
        }
        return clamp (x * master.load (std::memory_order_relaxed));
    }
};

#pragma once
#include <JuceHeader.h>
#include <atomic>

class BackverbAudioProcessor : public juce::AudioProcessor,
                               public juce::AudioProcessorValueTreeState::Listener
{
public:
    BackverbAudioProcessor();
    ~BackverbAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int index) override { juce::ignoreUnused (index); }
    const juce::String getProgramName (int index) override { juce::ignoreUnused (index); return {}; }
    void changeProgramName (int index, const juce::String& newName) override { juce::ignoreUnused (index, newName); }

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    // Transport ve Capture kontrolleri
    void triggerCapture();
    void togglePlay();
    void triggerPreview();
    void renderReverseReverb();
    juce::File exportWavToTempFile();

    // Arayuz icin durum bilgileri
    std::atomic<bool> isCapturing { false };
    std::atomic<bool> hasCapture { false };
    std::atomic<bool> isPlaying { false };
    std::atomic<bool> isLooping { false };
    std::atomic<bool> needsReprocess { false };
    std::atomic<double> currentBpm { 120.0 };
    std::atomic<int> timeSigNum { 4 };
    std::atomic<int> timeSigDen { 4 };

    float getCaptureProgress() const;
    float getPlaybackProgress() const;
    std::vector<float> getWaveformPeaks (int numPoints);

    juce::AudioProcessorValueTreeState apvts;

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    int calculateTargetSamples() const;

    double currentSampleRate = 44100.0;
    static constexpr int maxBufferSeconds = 16;

    juce::AudioBuffer<float> captureBuffer;
    juce::AudioBuffer<float> processedBuffer;
    juce::CriticalSection bufferLock;

    std::atomic<int> captureWritePos { 0 };
    std::atomic<int> captureTargetSamples { 88200 };
    std::atomic<int> playbackPos { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BackverbAudioProcessor)
};
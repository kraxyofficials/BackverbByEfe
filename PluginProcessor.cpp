#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <algorithm>

BackverbAudioProcessor::BackverbAudioProcessor()
    : AudioProcessor (BusesProperties()
                      .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout())
{
    for (auto* id : { "source", "length", "size", "tone", "width", "tremolo", "tremRate", "tremOn", "lowCut" })
        apvts.addParameterListener (id, this);
}

BackverbAudioProcessor::~BackverbAudioProcessor()
{
    for (auto* id : { "source", "length", "size", "tone", "width", "tremolo", "tremRate", "tremOn", "lowCut" })
        apvts.removeParameterListener (id, this);
}

juce::AudioProcessorValueTreeState::ParameterLayout BackverbAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterChoice> ("source", "Source", juce::StringArray { "VOCAL", "INSTRUMENT" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("length", "Length", juce::StringArray { "1/2 BAR", "1 BAR", "2 BARS", "4 BARS" }, 1));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("size", "Size", 0.0f, 1.0f, 0.50f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("tone", "Tone", 0.0f, 1.0f, 0.50f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("width", "Width", 0.0f, 1.0f, 0.56f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("tremolo", "Tremolo", 0.0f, 1.0f, 0.75f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("tremRate", "Tremolo Rate", juce::StringArray { "1/4", "1/8", "1/16", "1/32" }, 2));
    params.push_back (std::make_unique<juce::AudioParameterBool>   ("tremOn", "Tremolo On", false));
    params.push_back (std::make_unique<juce::AudioParameterBool>   ("lowCut", "Low Cut", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("output", "Output", -24.0f, 12.0f, -1.2f));

    return { params.begin(), params.end() };
}

void BackverbAudioProcessor::parameterChanged (const juce::String& parameterID, float)
{
    juce::ignoreUnused (parameterID);
    if (hasCapture.load())
        needsReprocess.store (true);
}

void BackverbAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (samplesPerBlock);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    int maxSamples = static_cast<int> (currentSampleRate * maxBufferSeconds);

    const juce::ScopedLock sl (bufferLock);
    captureBuffer.setSize (2, maxSamples);
    captureBuffer.clear();
    processedBuffer.setSize (2, maxSamples);
    processedBuffer.clear();
}

int BackverbAudioProcessor::calculateTargetSamples() const
{
    double bpm = currentBpm.load();
    if (bpm < 30.0 || bpm > 300.0)
        bpm = 120.0;

    int num = timeSigNum.load();
    if (num <= 0) num = 4;

    int lenIdx = static_cast<int> (apvts.getRawParameterValue ("length")->load());
    double bars = 1.0;
    if (lenIdx == 0) bars = 0.5;
    else if (lenIdx == 1) bars = 1.0;
    else if (lenIdx == 2) bars = 2.0;
    else if (lenIdx == 3) bars = 4.0;

    double secondsPerBeat = 60.0 / bpm;
    double totalSeconds = secondsPerBeat * static_cast<double> (num) * bars;
    int samples = static_cast<int> (totalSeconds * currentSampleRate);
    int maxSamples = static_cast<int> (currentSampleRate * maxBufferSeconds) - 1;
    return juce::jlimit (1024, maxSamples, samples);
}

void BackverbAudioProcessor::triggerCapture()
{
    if (isCapturing.load())
    {
        isCapturing.store (false);
        if (captureWritePos.load() > 1024)
        {
            captureTargetSamples.store (captureWritePos.load());
            hasCapture.store (true);
            needsReprocess.store (true);
        }
        return;
    }

    isPlaying.store (false);
    isLooping.store (false);
    hasCapture.store (false);
    captureWritePos.store (0);
    captureTargetSamples.store (calculateTargetSamples());
    isCapturing.store (true);
}

void BackverbAudioProcessor::togglePlay()
{
    if (! hasCapture.load()) return;

    if (isPlaying.load() && isLooping.load())
    {
        isPlaying.store (false);
        isLooping.store (false);
    }
    else
    {
        playbackPos.store (0);
        isLooping.store (true);
        isPlaying.store (true);
    }
}

void BackverbAudioProcessor::triggerPreview()
{
    if (! hasCapture.load()) return;
    playbackPos.store (0);
    isLooping.store (false);
    isPlaying.store (true);
}

void BackverbAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    if (auto* playHead = getPlayHead())
    {
        if (auto pos = playHead->getPosition())
        {
            if (auto bpm = pos->getBpm())
                currentBpm.store (*bpm);
            if (auto ts = pos->getTimeSignature())
            {
                timeSigNum.store (ts->numerator);
                timeSigDen.store (ts->denominator);
            }
        }
    }

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    float outDb = apvts.getRawParameterValue ("output")->load();
    float outGain = juce::Decibels::decibelsToGain (outDb);

    // 1. Capture kaydi
    if (isCapturing.load())
    {
        int wPos = captureWritePos.load();
        int target = captureTargetSamples.load();

        for (int i = 0; i < numSamples; ++i)
        {
            if (wPos < target)
            {
                float l = numChannels > 0 ? buffer.getSample (0, i) : 0.0f;
                float r = numChannels > 1 ? buffer.getSample (1, i) : l;
                captureBuffer.setSample (0, wPos, l);
                captureBuffer.setSample (1, wPos, r);
                ++wPos;
            }
            else
            {
                isCapturing.store (false);
                hasCapture.store (true);
                needsReprocess.store (true);
                break;
            }
        }
        captureWritePos.store (wPos);
    }

    // 2. Islenmis Reverse Reverb oynatma
    if (isPlaying.load() && hasCapture.load())
    {
        const juce::ScopedTryLock stl (bufferLock);
        if (stl.isLocked())
        {
            int target = captureTargetSamples.load();
            int pPos = playbackPos.load();

            for (int i = 0; i < numSamples; ++i)
            {
                if (pPos >= target)
                {
                    if (isLooping.load())
                        pPos = 0;
                    else
                    {
                        isPlaying.store (false);
                        break;
                    }
                }

                float wl = processedBuffer.getSample (0, pPos) * outGain;
                float wr = processedBuffer.getSample (1, pPos) * outGain;

                if (numChannels > 0) buffer.addSample (0, i, wl);
                if (numChannels > 1) buffer.addSample (1, i, wr);
                ++pPos;
            }
            playbackPos.store (pPos);
        }
    }
}

void BackverbAudioProcessor::renderReverseReverb()
{
    int N = captureTargetSamples.load();
    if (N <= 1024) return;

    juce::AudioBuffer<float> work (2, N);
    {
        const juce::ScopedLock sl (bufferLock);
        for (int ch = 0; ch < 2; ++ch)
            work.copyFrom (ch, 0, captureBuffer, ch, 0, N);
    }

    int sourceMode = static_cast<int> (apvts.getRawParameterValue ("source")->load());
    float sizeVal  = apvts.getRawParameterValue ("size")->load();
    float toneVal  = apvts.getRawParameterValue ("tone")->load();
    float widthVal = apvts.getRawParameterValue ("width")->load();
    float tremAmt  = apvts.getRawParameterValue ("tremolo")->load();
    int tremRateIdx = static_cast<int> (apvts.getRawParameterValue ("tremRate")->load());
    bool tremOn    = apvts.getRawParameterValue ("tremOn")->load() > 0.5f;
    bool lowCutOn  = apvts.getRawParameterValue ("lowCut")->load() > 0.5f;

    // Vocal modunda alt frekans temizligi
    if (sourceMode == 0)
    {
        juce::IIRFilter hpL, hpR;
        hpL.setCoefficients (juce::IIRCoefficients::makeHighPass (currentSampleRate, 110.0));
        hpR.setCoefficients (juce::IIRCoefficients::makeHighPass (currentSampleRate, 110.0));
        hpL.processSamples (work.getWritePointer (0), N);
        hpR.processSamples (work.getWritePointer (1), N);
    }

    // Adim 1: Sesi ters cevir
    for (int ch = 0; ch < 2; ++ch)
    {
        auto* data = work.getWritePointer (ch);
        std::reverse (data, data + N);
    }

    // Adim 2: Ters sesin uzerine Reverb uygula
    juce::Reverb reverb;
    reverb.setSampleRate (currentSampleRate);
    juce::Reverb::Parameters revParams;
    revParams.roomSize   = juce::jlimit (0.1f, 0.98f, 0.25f + sizeVal * 0.72f);
    revParams.damping    = juce::jlimit (0.05f, 0.95f, 1.0f - toneVal * 0.85f);
    revParams.wetLevel   = 0.85f;
    revParams.dryLevel   = 0.35f;
    revParams.width      = widthVal;
    revParams.freezeMode = 0.0f;
    reverb.setParameters (revParams);

    const int blockSize = 512;
    for (int pos = 0; pos < N; pos += blockSize)
    {
        int len = std::min (blockSize, N - pos);
        reverb.processStereo (work.getWritePointer (0, pos), work.getWritePointer (1, pos), len);
    }

    // Adim 3: Tekrar ters cevir (Gercek Reverse Reverb Swell etkisi!)
    for (int ch = 0; ch < 2; ++ch)
    {
        auto* data = work.getWritePointer (ch);
        std::reverse (data, data + N);
    }

    // Adim 4: Low Cut filtresi
    if (lowCutOn)
    {
        juce::IIRFilter lcL, lcR;
        lcL.setCoefficients (juce::IIRCoefficients::makeHighPass (currentSampleRate, 165.0));
        lcR.setCoefficients (juce::IIRCoefficients::makeHighPass (currentSampleRate, 165.0));
        lcL.processSamples (work.getWritePointer (0), N);
        lcR.processSamples (work.getWritePointer (1), N);
    }

    // Adim 5: BPM senkronlu kesik kesik Tremolo / Chopper
    if (tremOn && tremAmt > 0.01f)
    {
        double bpm = currentBpm.load();
        if (bpm < 30.0) bpm = 120.0;
        double beatsPerSec = bpm / 60.0;
        double mult = 4.0; // 1/16
        if (tremRateIdx == 0) mult = 1.0;      // 1/4
        else if (tremRateIdx == 1) mult = 2.0; // 1/8
        else if (tremRateIdx == 2) mult = 4.0; // 1/16
        else if (tremRateIdx == 3) mult = 8.0; // 1/32

        double freqHz = beatsPerSec * mult;
        auto* dL = work.getWritePointer (0);
        auto* dR = work.getWritePointer (1);

        for (int i = 0; i < N; ++i)
        {
            double phase = std::fmod ((static_cast<double> (i) / currentSampleRate) * freqHz, 1.0);
            // Yumusak kenarli ritmik kesici (chopper)
            float gate = (phase < 0.5) ? 1.0f : 0.0f;
            if (phase < 0.05) gate = static_cast<float> (phase / 0.05);
            else if (phase > 0.45 && phase < 0.55) gate = static_cast<float> ((0.55 - phase) / 0.10);

            float gain = 1.0f - tremAmt * (1.0f - gate);
            dL[i] *= gain;
            dR[i] *= gain;
        }
    }

    // Citirti onleyici giris/cikis yumusatmasi
    int fadeLen = std::min (256, N / 10);
    for (int i = 0; i < fadeLen; ++i)
    {
        float f = static_cast<float> (i) / static_cast<float> (fadeLen);
        work.setSample (0, i, work.getSample (0, i) * f);
        work.setSample (1, i, work.getSample (1, i) * f);
        work.setSample (0, N - 1 - i, work.getSample (0, N - 1 - i) * f);
        work.setSample (1, N - 1 - i, work.getSample (1, N - 1 - i) * f);
    }

    const juce::ScopedLock sl (bufferLock);
    for (int ch = 0; ch < 2; ++ch)
        processedBuffer.copyFrom (ch, 0, work, ch, 0, N);
}

juce::File BackverbAudioProcessor::exportWavToTempFile()
{
    int N = captureTargetSamples.load();
    if (! hasCapture.load() || N <= 1024)
        return {};

    auto tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory);
    for (const auto& oldFile : tempDir.findChildFiles (juce::File::findFiles, false, "Backverb_by_Efe_*.wav"))
        oldFile.deleteFile();

    auto uniqueName = "Backverb_by_Efe_" + juce::String (juce::Time::getCurrentTime().toMilliseconds()) + ".wav";
    auto tempFile = tempDir.getChildFile (uniqueName);

    juce::WavAudioFormat wavFormat;
    std::unique_ptr<juce::FileOutputStream> stream (tempFile.createOutputStream());
    if (stream == nullptr)
        return {};

    std::unique_ptr<juce::AudioFormatWriter> writer (
        wavFormat.createWriterFor (stream.get(), currentSampleRate, 2, 24, {}, 0));

    if (writer != nullptr)
    {
        stream.release();
        float outGain = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load());
        juce::AudioBuffer<float> exportBuf (2, N);
        {
            const juce::ScopedLock sl (bufferLock);
            for (int ch = 0; ch < 2; ++ch)
            {
                exportBuf.copyFrom (ch, 0, processedBuffer, ch, 0, N);
                exportBuf.applyGain (ch, 0, N, outGain);
            }
        }
        writer->writeFromAudioSampleBuffer (exportBuf, 0, N);
    }

    return tempFile;
}

float BackverbAudioProcessor::getCaptureProgress() const
{
    int target = captureTargetSamples.load();
    if (target <= 0) return 0.0f;
    return juce::jlimit (0.0f, 1.0f, static_cast<float> (captureWritePos.load()) / static_cast<float> (target));
}

float BackverbAudioProcessor::getPlaybackProgress() const
{
    int target = captureTargetSamples.load();
    if (target <= 0) return 0.0f;
    return juce::jlimit (0.0f, 1.0f, static_cast<float> (playbackPos.load()) / static_cast<float> (target));
}

std::vector<float> BackverbAudioProcessor::getWaveformPeaks (int numPoints)
{
    std::vector<float> peaks (static_cast<size_t> (numPoints), 0.0f);
    int N = captureTargetSamples.load();
    if (N <= 0 || numPoints <= 0) return peaks;

    const juce::ScopedTryLock stl (bufferLock);
    if (! stl.isLocked()) return peaks;

    const auto& src = isCapturing.load() ? captureBuffer : processedBuffer;
    int step = std::max (1, N / numPoints);

    for (int p = 0; p < numPoints; ++p)
    {
        int start = p * step;
        if (start >= N) break;
        int end = std::min (N, start + step);
        float maxVal = 0.0f;
        for (int i = start; i < end; i += 4)
            maxVal = std::max (maxVal, std::abs (src.getSample (0, i)));
        peaks[static_cast<size_t> (p)] = maxVal;
    }
    return peaks;
}

void BackverbAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void BackverbAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessorEditor* BackverbAudioProcessor::createEditor()
{
    return new BackverbAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BackverbAudioProcessor();
}

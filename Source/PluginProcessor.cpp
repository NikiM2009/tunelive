#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::StringArray AutotuneProcessor::noteNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static const float kVoiceHz[5] = { 70.f, 85.f, 100.f, 120.f, 160.f };
static const std::vector<std::vector<int>> kScales {
    { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 4, 7, 9 },
    { 0, 3, 5, 7, 10 }, { 0, 3, 5, 6, 7, 10 }, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } };

juce::AudioProcessorValueTreeState::ParameterLayout AutotuneProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pid = [] (const String& s) { return ParameterID { s, 1 }; };
    l.add (std::make_unique<AudioParameterFloat> (pid ("rt"),   "Retune",    NormalisableRange<float> (0.f, 400.f, 0.5f, 0.6f), 40.f));
    l.add (std::make_unique<AudioParameterFloat> (pid ("flex"), "Flex-Tune", NormalisableRange<float> (0.f, 50.f, 0.5f), 10.f));
    l.add (std::make_unique<AudioParameterFloat> (pid ("vib"),  "Vibrato",   NormalisableRange<float> (0.f, 100.f, 1.f), 100.f));
    l.add (std::make_unique<AudioParameterFloat> (pid ("str"),  juce::String::fromUTF8 ("Stärke"),    NormalisableRange<float> (0.f, 100.f, 1.f), 100.f));
    l.add (std::make_unique<AudioParameterFloat> (pid ("mix"),  "Mix",       NormalisableRange<float> (0.f, 100.f, 1.f), 100.f));
    l.add (std::make_unique<AudioParameterFloat> (pid ("ref"),  "Ref. A",    NormalisableRange<float> (415.f, 466.f, 0.1f), 440.f));
    l.add (std::make_unique<AudioParameterChoice> (pid ("key"), "Tonart", noteNames, 0));
    l.add (std::make_unique<AudioParameterChoice> (pid ("scale"), "Skala",
           StringArray { "Dur", "Moll", "Pentatonik Dur", "Pentatonik Moll", "Blues", "Chromatisch", "Eigene Auswahl" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (pid ("voice"), "Stimmlage",
           StringArray { "Bass (70 Hz)", "Bariton (85 Hz)", "Tenor (100 Hz)", "Alt (120 Hz)", "Sopran (160 Hz)" }, 2));
    l.add (std::make_unique<AudioParameterBool> (pid ("bypass"), "Bypass", false));
    for (int i = 0; i < 12; ++i)
        l.add (std::make_unique<AudioParameterBool> (pid ("n" + String (i)), "Note " + noteNames[i], false));
    return l;
}

AutotuneProcessor::AutotuneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pRt = g ("rt"); pFlex = g ("flex"); pVib = g ("vib"); pStr = g ("str"); pMix = g ("mix"); pRef = g ("ref");
    pKey = g ("key"); pScale = g ("scale"); pVoice = g ("voice"); pBypass = g ("bypass");
    for (int i = 0; i < 12; ++i) pNote[(size_t) i] = apvts.getRawParameterValue ("n" + juce::String (i));
}

bool AutotuneProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && o == l.getMainInputChannelSet();
}

void AutotuneProcessor::prepareToPlay (double sr, int bs)
{
    for (size_t i = 0; i < engines.size(); ++i) engines[i].prepare (sr, kVoiceHz[i]);
    const auto n = (size_t) juce::jlimit (256, 2048, bs);
    mono.assign (n, 0.f); wet.assign (n, 0.f);
    curVoice = juce::jlimit (0, 4, (int) pVoice->load());
    setLatencySamples (engines[(size_t) curVoice].latency());
}

std::array<bool, 12> AutotuneProcessor::effectiveMask() const
{
    std::array<bool, 12> m {};
    const int sc = (int) pScale->load(), key = (int) pKey->load();
    if (sc >= (int) kScales.size()) { for (size_t i = 0; i < 12; ++i) m[i] = pNote[i]->load() > .5f; }
    else for (int x : kScales[(size_t) sc]) m[(size_t) ((x + key) % 12)] = true;
    return m;
}

TunerParams AutotuneProcessor::makeParams() const
{
    TunerParams p;
    const auto m = effectiveMask();
    for (int i = 0; i < 12; ++i) if (m[(size_t) i]) p.cls[(size_t) p.nCls++] = i;
    p.rt = pRt->load() / 1000.f;
    p.flex = pFlex->load() / 100.f;
    p.vib = pVib->load() / 100.f;
    p.str = pStr->load() / 100.f;
    p.mix = pBypass->load() > .5f ? 0.f : pMix->load() / 100.f;
    p.ref = pRef->load();
    return p;
}

void AutotuneProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int nCh = buf.getNumChannels(), nIn = juce::jmin (getTotalNumInputChannels(), nCh), N = buf.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buf.clear (c, 0, N);

    const int v = juce::jlimit (0, 4, (int) pVoice->load());
    if (v != curVoice) { curVoice = v; engines[(size_t) v].reset(); triggerAsyncUpdate(); }
    auto& e = engines[(size_t) curVoice];
    e.setParams (makeParams());

    const int chunk = (int) mono.size();
    for (int start = 0; start < N; start += chunk)
    {
        const int L = juce::jmin (chunk, N - start);
        for (int i = 0; i < L; ++i) mono[(size_t) i] = 0.f;
        for (int c = 0; c < nIn; ++c)
        {
            const float* in = buf.getReadPointer (c) + start;
            for (int i = 0; i < L; ++i) mono[(size_t) i] += in[i];
        }
        if (nIn > 1) for (int i = 0; i < L; ++i) mono[(size_t) i] /= (float) nIn;

        e.process (mono.data(), wet.data(), L, [this] (const PitchFrame& f)
        {
            int s1, n1, s2, n2;
            fifo.prepareToWrite (1, s1, n1, s2, n2);
            if (n1 > 0) { fifoData[(size_t) s1] = f; fifo.finishedWrite (1); }
        });

        for (int c = 0; c < nCh; ++c)
            std::copy (wet.begin(), wet.begin() + L, buf.getWritePointer (c) + start);
    }
}

bool AutotuneProcessor::popFrame (PitchFrame& f)
{
    int s1, n1, s2, n2;
    fifo.prepareToRead (1, s1, n1, s2, n2);
    if (n1 <= 0) return false;
    f = fifoData[(size_t) s1];
    fifo.finishedRead (1);
    return true;
}

void AutotuneProcessor::getStateInformation (juce::MemoryBlock& d)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, d);
}

void AutotuneProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* AutotuneProcessor::createEditor() { return new AutotuneEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AutotuneProcessor(); }

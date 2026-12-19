// Headless-Test: füttert den Prozessor mit verstimmtem Gesang, rendert den Editor als PNG.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double sr = 48000; const int bs = 512;
    AutotuneProcessor p;
    p.setPlayConfigDetails (2, 2, sr, bs);
    p.prepareToPlay (sr, bs);
    auto set = [&] (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("rt", 60.f); set ("flex", 8.f); set ("vib", 100.f);

    const int notes[] = { 60, 64, 67, 69, 67, 64, 62, 60 };
    const double det[] = { -.35, .4, .3, -.4, .35, -.3, .45, -.25 };
    juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer mb;
    double ph = 0; long t = 0; const long total = (long) (sr * 4.4);
    double maxErr = 0; int cnt = 0; PitchFrame fr;
    std::vector<float> tail;
    while (t < total)
    {
        for (int i = 0; i < bs; ++i, ++t)
        {
            const double tt = t / sr; const int ix = juce::jmin (7, (int) (tt / .55)); const double lt = tt - ix * .55;
            const double m = notes[ix] + det[ix] + .15 * std::sin (6.2831853 * 5.5 * tt);
            ph += 6.2831853 * 440.0 * std::pow (2.0, (m - 69) / 12) / sr;
            double v = 0; for (int h = 1; h <= 8; ++h) v += std::sin (h * ph) / h;
            const float y = (float) (v * .25 * juce::jmin (1.0, lt * 40) * juce::jmin (1.0, (.55 - lt) * 40));
            buf.setSample (0, i, y); buf.setSample (1, i, y);
        }
        p.processBlock (buf, mb);
        if (t > sr * 3.0 && t < sr * 3.3) for (int i = 0; i < bs; ++i) tail.push_back (buf.getSample (0, i));
    }
    // Ausgabe-Pitch im Bereich 3.0-3.3 s (Ton 6 = E4=329.63) per Autokorrelation
    double best = 0; int bt = 0;
    for (int lag = 80; lag < 400; ++lag) { double s = 0; for (size_t i = 0; i + (size_t) lag < tail.size(); ++i) s += tail[i] * tail[i + (size_t) lag]; if (s > best) { best = s; bt = lag; } }
    printf ("Prozessor-Ausgang um 3.1 s: %.2f Hz (Ziel E4 = 329.63 Hz), Latenz %d Samples\n", sr / bt, p.currentLatency());

    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    juce::Timer::callAfterDelay (700, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
    juce::MessageManager::getInstance()->runDispatchLoop();
    auto img = ed->createComponentSnapshot (ed->getLocalBounds());
    juce::File out ("/tmp/ui.png"); out.deleteFile();
    juce::FileOutputStream os (out); juce::PNGImageFormat().writeImageToStream (img, os);
    printf ("Screenshot: %dx%d -> /tmp/ui.png\n", img.getWidth(), img.getHeight());
    ed.reset();
    return 0;
}

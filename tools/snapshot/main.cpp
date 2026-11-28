// Rend l'interface de DFX dans un PNG (verification visuelle sans Logic).
// DFXSnapshot sortie.png [categorie] [index_du_son_dans_la_categorie] [longueur 0..3]
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String out = argc > 1 ? argv[1] : "snapshot.png";
    DFXProcessor p;
    p.prepareToPlay (48000.0, 512);
    if (argc > 2) p.selectCategory (juce::String (argv[2]).getIntValue());
    if (argc > 3 && p.bankLoaded())
    {
        auto list = p.bank().itemsIn (p.bank().categories[(size_t) p.category()]);
        const int i = juce::String (argv[3]).getIntValue();
        if (i >= 0 && i < (int) list.size()) p.selectItem (list[(size_t) i]);
    }
    if (argc > 4) p.params.getParameter ("longueur")->setValueNotifyingHost (p.params.getParameter ("longueur")->convertTo0to1 ((float) juce::String (argv[4]).getIntValue()));
    for (int i = 0; i < 200 && (p.current() == nullptr || p.current()->itemIndex != p.selectedItem()); ++i) juce::Thread::sleep (50);
    juce::Thread::sleep (300);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    juce::Image img (juce::Image::ARGB, ed->getWidth() * 2, ed->getHeight() * 2, true);
    {
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        ed->paintEntireComponent (g, true);
    }
    juce::File f (out); f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat().writeImageToStream (img, os);
    auto r = p.current();
    std::printf ("bank=%d items=%zu rendered=%d bars=%d len=%.2fs impact=%.3fs\n", p.bankLoaded() ? 1 : 0, p.bank().items.size(),
                 r ? r->itemIndex : -1, r ? r->barsUsed : 0, r ? r->r.audio.size() / 48000.0 : 0.0, r ? r->r.impactSample / 48000.0 : 0.0);
    return 0;
}

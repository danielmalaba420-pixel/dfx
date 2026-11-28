// DFX by Danova — lien avec Logic et les autres logiciels : tempo, lecture, banque, rendu en arriere-plan.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <set>
#include <functional>
#include <map>

#include "BankIndex.h"
#include "DFXEngine.h"

class DFXProcessor : public juce::AudioProcessor,
                     private juce::AudioProcessorValueTreeState::Listener,
                     private juce::Thread
{
public:
    DFXProcessor();
    ~DFXProcessor() override;

    // --- AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "DFX"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- ce que l'interface utilise
    juce::AudioProcessorValueTreeState params;

    struct Result
    {
        dfx::Rendered r;                       // rendu a 48 kHz (sert a l'export et a la forme d'onde)
        juce::AudioBuffer<float> play;         // le meme, a la frequence du logiciel (pour l'ecoute)
        int itemIndex = -1;
        int barsUsed = 2;
    };
    std::shared_ptr<const Result> current() const { return std::atomic_load (&result); }

    const dfx::BankIndex& bank() const { return bankIndex; }
    bool bankLoaded() const { return bankOk; }
    juce::File bankFolder() const { return bankDir; }

    int category() const { return currentCategory.load(); }
    int selectedItem() const { return currentItem.load(); }         // index global dans la banque
    void selectCategory (int cat);
    void selectItem (int globalIndex);

    double tempo() const { return effectiveBpm.load(); }
    int lengthBars() const;                                           // 1, 2, 4 ou 8
    bool lengthAllowed (int bars) const;

    bool isFavourite (int globalIndex) const;
    void toggleFavourite (int globalIndex);
    int favouriteCount (int cat) const;
    bool showFavouritesOnly = false;

    void play() { startRequest.store (true); }
    bool isPlaying() const { return playing.load(); }
    double playProgress() const;                                      // 0..1 pendant l'ecoute

    // ecrit le rendu actuel en WAV (frequence du logiciel) pour le glisser-deposer
    juce::File exportCurrent();

    std::atomic<int> uiVersion { 0 };                                 // change quand l'interface doit se redessiner

private:
    void parameterChanged (const juce::String&, float) override;
    void run() override;                                              // fil du rendu
    void requestRender() { renderVersion.fetch_add (1); notify(); }
    void loadBank();
    const dfx::Stereo* sourceFor (int globalIndex);
    void loadFavourites();
    void saveFavourites() const;
    juce::String favKey (int globalIndex) const;

    dfx::BankIndex bankIndex;
    dfx::Assets assets;
    bool bankOk = false;
    juce::File bankDir;
    juce::AudioFormatManager formats;
    std::map<int, std::unique_ptr<dfx::Stereo>> sources;
    std::function<bool (const juce::File&, dfx::Stereo&)> sourceLoader;             // sons deja charges (fil du rendu uniquement)

    std::atomic<int> currentCategory { 0 }, currentItem { 0 };
    std::vector<int> lastItemOfCategory;

    std::shared_ptr<const Result> result;
    std::atomic<int> renderVersion { 1 };
    int renderedVersion = 0;

    std::atomic<double> hostBpm { 120.0 }, effectiveBpm { 120.0 }, renderedBpm { 0.0 };
    std::atomic<double> hostRate { 48000.0 };
    std::atomic<bool> startRequest { false }, playing { false };
    std::atomic<int> playPos { 0 };
    std::shared_ptr<const Result> playingResult;                      // tenu par le fil audio pendant l'ecoute

    mutable std::mutex favMutex;
    std::set<juce::String> favourites;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DFXProcessor)
};

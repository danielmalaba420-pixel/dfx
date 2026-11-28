// DFX by Danova — lien avec Logic et les autres logiciels.
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 100)) + " %"; });
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "taille", 1 }, "Taille", NormalisableRange<float> (0, 1), 0.5f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "brillance", 1 }, "Brillance", NormalisableRange<float> (0, 1), 0.5f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "espace", 1 }, "Espace", NormalisableRange<float> (0, 1), 0.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume", NormalisableRange<float> (0, 1), 0.8f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "longueur", 1 }, "Longueur (mesures)", StringArray { "1", "2", "4", "8" }, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "sync", 1 }, "Sync tempo", true));
    return l;
}

juce::File defaultBankDir()
{
    if (auto* env = std::getenv ("DFX_BANK")) return juce::File (juce::String (env));
   #if JUCE_MAC
    // installateur : pour tout le Mac ; installation directe : dans le dossier de l'utilisateur
    const juce::File system ("/Library/Application Support/Danova/DFX/Banque");
    const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    const juce::File candidates[] = { system,
                                      home.getChildFile ("Library/Application Support/Danova/DFX/Banque"),
                                      home.getChildFile ("Library/Audio/Danova/DFX/Banque") };
    for (auto& c : candidates)
        if (c.getChildFile ("bank.txt").existsAsFile()) return c;
    return system;
   #elif JUCE_WINDOWS
    return juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory).getChildFile ("Danova/DFX/Banque");
   #else
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".danova/DFX/Banque");
   #endif
}

juce::File userDir()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Danova/DFX");
}
} // namespace

DFXProcessor::DFXProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Sortie", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("DFX rendu"),
      params (*this, nullptr, "DFX", makeLayout())
{
    formats.registerBasicFormats();
    for (auto id : { "taille", "brillance", "espace", "volume", "longueur", "sync" }) params.addParameterListener (id, this);
    loadBank();
    loadFavourites();
    startThread (juce::Thread::Priority::normal);
    requestRender();
}

DFXProcessor::~DFXProcessor()
{
    for (auto id : { "taille", "brillance", "espace", "volume", "longueur", "sync" }) params.removeParameterListener (id, this);
    signalThreadShouldExit(); notify();
    stopThread (4000);
}

// ---------------------------------------------------------------- banque
void DFXProcessor::loadBank()
{
    bankDir = defaultBankDir();
    std::string path = bankDir.getChildFile ("bank.txt").getFullPathName().toStdString();
    bankOk = bankIndex.load (path);
    if (! bankOk) return;

    auto readStereo = [this] (const juce::File& f, dfx::Stereo& s) -> bool
    {
        juce::File file = f;
        if (! file.existsAsFile()) file = f.withFileExtension ("flac");
        std::unique_ptr<juce::AudioFormatReader> rd (formats.createReaderFor (file));
        if (rd == nullptr || rd->lengthInSamples <= 0) return false;
        juce::AudioBuffer<float> b ((int) rd->numChannels, (int) rd->lengthInSamples);
        rd->read (&b, 0, (int) rd->lengthInSamples, 0, true, true);
        const int n = b.getNumSamples();
        dfx::Stereo raw; raw.resize (n);
        for (int i = 0; i < n; ++i)
        {
            raw.l[(size_t) i] = b.getSample (0, i);
            raw.r[(size_t) i] = b.getSample (juce::jmin (1, b.getNumChannels() - 1), i);
        }
        if (std::abs (rd->sampleRate - dfx::kSampleRate) < 1.0) { s = std::move (raw); return true; }
        // banque prevue a 48 kHz : reechantillonnage de securite si un fichier ne l'est pas
        const double ratio = rd->sampleRate / dfx::kSampleRate;
        const int m = (int) (n / ratio);
        s.resize (m);
        juce::LagrangeInterpolator li, ri;
        li.process (ratio, raw.l.data(), s.l.data(), m); ri.process (ratio, raw.r.data(), s.r.data(), m);
        return true;
    };

    for (auto& c : bankIndex.clapFiles)
    {
        dfx::Stereo s; if (readStereo (bankDir.getChildFile (c), s)) assets.claps.push_back (std::move (s));
    }
    for (auto& it : bankIndex.items)
        if (! it.bed.empty() && assets.bed (it.bed) == nullptr)
        {
            dfx::Stereo s; if (readStereo (bankDir.getChildFile (it.bed), s)) assets.beds.push_back ({ it.bed, std::move (s) });
        }
    lastItemOfCategory.assign (bankIndex.categories.size(), -1);
    // lecture paresseuse des sons eux-memes : voir sourceFor()
    sourceLoader = readStereo;
}

const dfx::Stereo* DFXProcessor::sourceFor (int gi)
{
    if (gi < 0 || gi >= (int) bankIndex.items.size()) return nullptr;
    auto it = sources.find (gi);
    if (it != sources.end()) return it->second.get();
    auto s = std::make_unique<dfx::Stereo>();
    if (! sourceLoader (bankDir.getChildFile (bankIndex.items[(size_t) gi].file), *s)) return nullptr;
    auto* p = s.get(); sources[gi] = std::move (s);
    return p;
}

void DFXProcessor::selectCategory (int cat)
{
    if (! bankOk || cat < 0 || cat >= (int) bankIndex.categories.size()) return;
    if (currentCategory.load() < (int) lastItemOfCategory.size()) lastItemOfCategory[(size_t) currentCategory.load()] = currentItem.load();
    currentCategory.store (cat);
    const auto list = bankIndex.itemsIn (bankIndex.categories[(size_t) cat]);
    int gi = lastItemOfCategory[(size_t) cat];
    if (gi < 0 && ! list.empty()) gi = list.front();
    currentItem.store (gi);
    uiVersion.fetch_add (1);
    requestRender();
}

void DFXProcessor::selectItem (int gi)
{
    if (! bankOk || gi < 0 || gi >= (int) bankIndex.items.size()) return;
    currentItem.store (gi);
    uiVersion.fetch_add (1);
    requestRender();
}

int DFXProcessor::lengthBars() const
{
    static const int b[] = { 1, 2, 4, 8 };
    return b[juce::jlimit (0, 3, (int) params.getRawParameterValue ("longueur")->load())];
}

bool DFXProcessor::lengthAllowed (int bars) const
{
    const int gi = currentItem.load();
    if (! bankOk || gi < 0 || gi >= (int) bankIndex.items.size()) return true;
    const auto& it = bankIndex.items[(size_t) gi];
    return dfx::lengthAllowed (it, bars, effectiveBpm.load()) || ! dfx::anyLengthAllowed (it, effectiveBpm.load());
}

// ---------------------------------------------------------------- favoris (communs a tous les projets)
juce::String DFXProcessor::favKey (int gi) const
{
    const auto& it = bankIndex.items[(size_t) gi];
    return juce::String (it.category) + "/" + juce::String (it.name);
}

bool DFXProcessor::isFavourite (int gi) const
{
    if (gi < 0 || gi >= (int) bankIndex.items.size()) return false;
    std::lock_guard<std::mutex> lk (favMutex);
    return favourites.count (favKey (gi)) > 0;
}

void DFXProcessor::toggleFavourite (int gi)
{
    if (gi < 0 || gi >= (int) bankIndex.items.size()) return;
    {
        std::lock_guard<std::mutex> lk (favMutex);
        const auto k = favKey (gi);
        if (favourites.count (k)) favourites.erase (k); else favourites.insert (k);
    }
    saveFavourites();
    uiVersion.fetch_add (1);
}

int DFXProcessor::favouriteCount (int cat) const
{
    if (cat < 0 || cat >= (int) bankIndex.categories.size()) return 0;
    int n = 0;
    for (int gi : bankIndex.itemsIn (bankIndex.categories[(size_t) cat])) n += isFavourite (gi) ? 1 : 0;
    return n;
}

void DFXProcessor::loadFavourites()
{
    juce::StringArray lines; lines.addLines (userDir().getChildFile ("favoris.txt").loadFileAsString());
    std::lock_guard<std::mutex> lk (favMutex);
    for (auto& l : lines) if (l.trim().isNotEmpty()) favourites.insert (l.trim());
}

void DFXProcessor::saveFavourites() const
{
    juce::StringArray lines;
    { std::lock_guard<std::mutex> lk (favMutex); for (auto& f : favourites) lines.add (f); }
    userDir().createDirectory();
    userDir().getChildFile ("favoris.txt").replaceWithText (lines.joinIntoString ("\n"));
}

// ---------------------------------------------------------------- rendu (fil separe)
void DFXProcessor::parameterChanged (const juce::String& id, float)
{
    if (id == "sync") effectiveBpm.store (params.getRawParameterValue ("sync")->load() > 0.5f ? hostBpm.load() : 120.0);
    requestRender();
    uiVersion.fetch_add (1);
}

void DFXProcessor::run()
{
    while (! threadShouldExit())
    {
        wait (60);
        if (threadShouldExit()) break;

        // le tempo du logiciel a change ?
        const double bpm = effectiveBpm.load();
        if (std::abs (bpm - renderedBpm.load()) > 0.005) renderVersion.fetch_add (1);

        const int v = renderVersion.load();
        if (v == renderedVersion || ! bankOk) continue;
        // petite attente : on ne rend qu'une fois quand on tourne un bouton
        wait (90);
        if (renderVersion.load() != v) continue;
        renderedVersion = v;

        const int gi = currentItem.load();
        const dfx::Stereo* src = sourceFor (gi);
        if (src == nullptr) continue;

        dfx::Knobs k;
        k.taille = params.getRawParameterValue ("taille")->load();
        k.brillance = params.getRawParameterValue ("brillance")->load();
        k.espace = params.getRawParameterValue ("espace")->load();
        k.volume = params.getRawParameterValue ("volume")->load();

        auto res = std::make_shared<Result>();
        res->itemIndex = gi;
        res->r = dfx::render (bankIndex.items[(size_t) gi], *src, assets, bpm, lengthBars(), k);
        res->barsUsed = res->r.bars;

        // copie a la frequence du logiciel pour l'ecoute
        const double rate = hostRate.load();
        const auto& a = res->r.audio;
        if (std::abs (rate - dfx::kSampleRate) < 1.0)
        {
            res->play.setSize (2, a.size());
            res->play.copyFrom (0, 0, a.l.data(), a.size()); res->play.copyFrom (1, 0, a.r.data(), a.size());
        }
        else
        {
            const double ratio = dfx::kSampleRate / rate;
            const int m = (int) (a.size() / ratio);
            res->play.setSize (2, m);
            juce::LagrangeInterpolator li, ri;
            li.process (ratio, a.l.data(), res->play.getWritePointer (0), m);
            ri.process (ratio, a.r.data(), res->play.getWritePointer (1), m);
        }
        renderedBpm.store (bpm);
        std::atomic_store (&result, std::shared_ptr<const Result> (res));
        uiVersion.fetch_add (1);
    }
}

// ---------------------------------------------------------------- audio
void DFXProcessor::prepareToPlay (double sampleRate, int)
{
    if (std::abs (sampleRate - hostRate.load()) > 1.0) { hostRate.store (sampleRate); requestRender(); }
}

bool DFXProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DFXProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    buffer.clear();

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                if (*b > 20.0 && *b < 400.0) hostBpm.store (*b);
    effectiveBpm.store (params.getRawParameterValue ("sync")->load() > 0.5f ? hostBpm.load() : 120.0);

    for (const auto m : midi)
        if (m.getMessage().isNoteOn()) startRequest.store (true);      // une touche du clavier joue le FX
    midi.clear();

    if (startRequest.exchange (false))
    {
        playingResult = std::atomic_load (&result);
        playPos.store (0);
        playing.store (playingResult != nullptr);
    }
    if (! playing.load() || playingResult == nullptr) return;

    const auto& src = playingResult->play;
    const int pos = playPos.load();
    const int n = juce::jmin (buffer.getNumSamples(), src.getNumSamples() - pos);
    if (n <= 0) { playing.store (false); return; }
    for (int c = 0; c < juce::jmin (2, buffer.getNumChannels()); ++c) buffer.copyFrom (c, 0, src, c, pos, n);
    playPos.store (pos + n);
    if (pos + n >= src.getNumSamples()) playing.store (false);
}

double DFXProcessor::playProgress() const
{
    auto r = current();
    if (! playing.load() || r == nullptr || r->play.getNumSamples() == 0) return -1.0;
    return (double) playPos.load() / r->play.getNumSamples();
}

// ---------------------------------------------------------------- export pour le glisser-deposer
juce::File DFXProcessor::exportCurrent()
{
    auto r = current();
    if (r == nullptr || r->itemIndex < 0) return {};
    const auto& it = bankIndex.items[(size_t) r->itemIndex];
    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("DFX Exports");
    dir.createDirectory();
    const juce::String name = juce::File::createLegalFileName ("DFX - " + juce::String (it.name) + " - "
                              + juce::String (juce::roundToInt (r->r.bpm)) + " BPM - " + juce::String (r->barsUsed)
                              + (r->barsUsed > 1 ? " mesures" : " mesure") + ".wav");
    auto file = dir.getChildFile (name);
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> os (file.createOutputStream());
    if (os == nullptr) return {};
    juce::WavAudioFormat wav;
    const double rate = hostRate.load();
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), rate, 2, 24, {}, 0));
    if (w == nullptr) return {};
    os.release();
    w->writeFromAudioSampleBuffer (r->play, 0, r->play.getNumSamples());
    w.reset();
    return file;
}

// ---------------------------------------------------------------- etat du projet
void DFXProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto st = params.copyState();
    st.setProperty ("categorie", currentCategory.load(), nullptr);
    st.setProperty ("fx", currentItem.load() >= 0 && bankOk ? juce::var (favKey (currentItem.load())) : juce::var(), nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}

void DFXProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto st = juce::ValueTree::fromXml (*xml);
        if (! st.isValid()) return;
        params.replaceState (st);
        const juce::String key = st.getProperty ("fx").toString();
        if (bankOk)
            for (int i = 0; i < (int) bankIndex.items.size(); ++i)
                if (favKey (i) == key)
                {
                    const auto& cats = bankIndex.categories;
                    const int c = (int) (std::find (cats.begin(), cats.end(), bankIndex.items[(size_t) i].category) - cats.begin());
                    currentCategory.store (c); currentItem.store (i);
                    break;
                }
        uiVersion.fetch_add (1);
        requestRender();
    }
}

juce::AudioProcessorEditor* DFXProcessor::createEditor() { return new DFXEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DFXProcessor(); }

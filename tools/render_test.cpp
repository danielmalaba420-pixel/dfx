// Test du moteur DFX hors de Logic : rend des FX a plusieurs tempos et verifie longueur et point d'impact.
// g++ -O2 -std=c++17 -I Source/Engine -I third_party/signalsmith-stretch/include -I third_party tools/render_test.cpp -o render_test
#include <cstdio>
#include <cstring>
#include <map>
#include "BankIndex.h"

using namespace dfx;

static bool readWav (const std::string& path, Stereo& s)
{
    FILE* f = std::fopen (path.c_str(), "rb"); if (! f) return false;
    std::vector<unsigned char> d; unsigned char buf[65536]; size_t n;
    while ((n = std::fread (buf, 1, sizeof buf, f)) > 0) d.insert (d.end(), buf, buf + n);
    std::fclose (f);
    int ch = 2, bits = 24, fmt = 1; size_t p = 12, dataPos = 0, dataLen = 0;
    while (p + 8 <= d.size())
    {
        const std::string id ((char*) &d[p], 4); uint32_t len; std::memcpy (&len, &d[p + 4], 4);
        if (id == "fmt ") { uint16_t v; std::memcpy (&v, &d[p + 8], 2); fmt = v; std::memcpy (&v, &d[p + 10], 2); ch = v; std::memcpy (&v, &d[p + 22], 2); bits = v; }
        if (id == "data") { dataPos = p + 8; dataLen = len; break; }
        p += 8 + len + (len & 1);
    }
    const int bps = bits / 8, frames = (int) (dataLen / (size_t) (bps * ch));
    s.resize (frames);
    for (int i = 0; i < frames; ++i)
        for (int c = 0; c < 2; ++c)
        {
            const unsigned char* q = &d[dataPos + (size_t) ((i * ch + std::min (c, ch - 1)) * bps)];
            float v = 0;
            if (fmt == 3 && bits == 32) std::memcpy (&v, q, 4);
            else if (bits == 24) { int32_t x = (q[0] << 8) | (q[1] << 16) | (q[2] << 24); v = (float) (x / 2147483648.0); }
            else if (bits == 16) { int16_t x; std::memcpy (&x, q, 2); v = x / 32768.0f; }
            (c == 0 ? s.l : s.r)[(size_t) i] = v;
        }
    return true;
}

static void writeWav (const std::string& path, const Stereo& s)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    const uint32_t frames = (uint32_t) s.size(), dataLen = frames * 2 * 3, riff = 36 + dataLen, sr = 48000, br = sr * 6, fl = 16;
    const uint16_t pcm = 1, ch = 2, ba = 6, bits = 24;
    std::fwrite ("RIFF", 1, 4, f); std::fwrite (&riff, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f); std::fwrite (&fl, 4, 1, f);
    std::fwrite (&pcm, 2, 1, f); std::fwrite (&ch, 2, 1, f); std::fwrite (&sr, 4, 1, f); std::fwrite (&br, 4, 1, f);
    std::fwrite (&ba, 2, 1, f); std::fwrite (&bits, 2, 1, f); std::fwrite ("data", 1, 4, f); std::fwrite (&dataLen, 4, 1, f);
    for (uint32_t i = 0; i < frames; ++i)
        for (int c = 0; c < 2; ++c)
        {
            const float v = std::clamp ((c ? s.r : s.l)[i], -1.0f, 1.0f);
            const int32_t x = (int32_t) std::lrint (v * 8388607.0);
            const unsigned char b[3] = { (unsigned char) (x & 255), (unsigned char) ((x >> 8) & 255), (unsigned char) ((x >> 16) & 255) };
            std::fwrite (b, 1, 3, f);
        }
    std::fclose (f);
}

int main (int argc, char** argv)
{
    const std::string root = argc > 1 ? argv[1] : "/home/claude/dfx/DFX_Banque";
    const std::string out = argc > 2 ? argv[2] : "/tmp/dfx_test";
    BankIndex bank; if (! bank.load (root + "/bank.txt")) { std::printf ("bank.txt illisible\n"); return 1; }
    Assets assets;
    for (auto& c : bank.clapFiles) { Stereo s; if (readWav (root + "/" + c, s)) assets.claps.push_back (s); }
    for (auto& it : bank.items) if (! it.bed.empty() && ! assets.bed (it.bed)) { Stereo s; readWav (root + "/" + it.bed, s); assets.beds.push_back ({ it.bed, s }); }
    std::printf ("%zu FX, %zu claps, %zu foules\n", bank.items.size(), assets.claps.size(), assets.beds.size());

    int fails = 0, checked = 0;
    const double tempos[] = { 75, 90, 120, 140 };
    const int lengths[] = { 1, 2, 4, 8 };
    for (auto& it : bank.items)
    {
        Stereo src; if (! readWav (root + "/" + it.file, src)) { std::printf ("ILLISIBLE %s\n", it.file.c_str()); ++fails; continue; }
        for (double bpm : tempos)
            for (int bars : lengths)
            {
                const bool ok = lengthAllowed (it, bars, bpm) || ! anyLengthAllowed (it, bpm);
                if (! ok) continue;
                Knobs k; Rendered r = render (it, src, assets, bpm, bars, k);
                ++checked;
                const double beat = beatSeconds (bpm) * kSampleRate;
                float peak = 0; bool nan = false;
                for (int i = 0; i < r.audio.size(); ++i) { peak = std::max ({ peak, std::abs (r.audio.l[(size_t) i]), std::abs (r.audio.r[(size_t) i]) }); nan |= ! std::isfinite (r.audio.l[(size_t) i]); }
                const bool onBeat = std::abs (r.impactSample - std::llround (std::llround (r.impactSample / beat) * beat)) <= 1;
                bool lenOk = true;
                if (it.type == SoundType::Evolue && it.part == StretchPart::Pre && anyLengthAllowed (it, bpm)) lenOk = r.impactSample == (int) std::llround (bars * barSeconds (bpm) * kSampleRate);
                if (it.type == SoundType::Ambiance) lenOk = std::abs (r.audio.size() - (int) std::llround (bars * barSeconds (bpm) * kSampleRate)) <= 1;
                if (nan || peak > 0.97f || peak < 0.05f || ! onBeat || ! lenOk || r.audio.size() == 0)
                {
                    ++fails;
                    std::printf ("ECHEC %-13s %-28s %3.0f BPM %d mes : pic %.3f nan %d surTemps %d long %d\n", it.category.c_str(), it.name.c_str(), bpm, bars, peak, nan, onBeat, lenOk);
                }
            }
    }
    std::printf ("%d rendus verifies, %d echecs\n", checked, fails);

    // quelques exemples a ecouter
    if (std::system (("mkdir -p '" + out + "'").c_str())) {}
    struct Ex { const char* name; double bpm; int bars; Knobs k; };
    const Ex ex[] = { { "Aigle", 90, 2, {} }, { "Aigle", 140, 2, {} }, { "Claps 2 et 4 + Foule", 75, 2, {} },
                      { "Claps 2 et 4 + Foule", 140, 4, {} }, { "Descente Ralenti 1 - Transformation", 100, 2, {} },
                      { "Impact", 120, 1, { 0.8f, 0.6f, 0.4f, 0.8f } }, { "Pluie sur Tole", 120, 8, {} } };
    for (auto& e : ex)
        for (auto& it : bank.items)
            if (it.name == e.name)
            {
                Stereo src; readWav (root + "/" + it.file, src);
                Rendered r = render (it, src, assets, e.bpm, e.bars, e.k);
                char fn[512]; std::snprintf (fn, sizeof fn, "%s/%s - %.0f BPM - %d mes.wav", out.c_str(), e.name, e.bpm, e.bars);
                writeWav (fn, r.audio);
                std::printf ("%-50s %.2f s, impact a %.3f s\n", fn, r.audio.size() / kSampleRate, r.impactSample / kSampleRate);
                break;
            }
    return fails ? 2 : 0;
}

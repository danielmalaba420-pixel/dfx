// DFX by Danova — moteur de rendu des FX au tempo du projet.
// Pur C++17 (sans JUCE) pour pouvoir etre teste hors de Logic.
// Etirement : Signalsmith Stretch (licence MIT).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "signalsmith-stretch/signalsmith-stretch.h"

namespace dfx
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kPi_2 = kPi / 2.0;


constexpr double kSampleRate = 48000.0;

// ---------------------------------------------------------------- donnees
enum class SoundType { Evolue, Frappe, Rythme, Ambiance };
enum class StretchPart { Pre, Post, Peak, None, Loop, Pattern };

struct Stereo
{
    std::vector<float> l, r;
    int size() const { return (int) l.size(); }
    void resize (int n) { l.assign ((size_t) n, 0.0f); r.assign ((size_t) n, 0.0f); }
};

struct ClapHit { double beat = 0; float vel = 1.0f; };

struct Item
{
    std::string category, name, file;
    SoundType type = SoundType::Frappe;
    StretchPart part = StretchPart::None;
    double impact = 0.0;      // secondes : le moment qui doit tomber sur le temps
    double duration = 0.0;    // secondes
    // motif rythmique (type Rythme)
    std::vector<ClapHit> hits;
    std::string bed;
    float bedDb = -4.0f;
};

struct Knobs
{
    float taille = 0.5f;      // 0..1, 0,5 = neutre
    float brillance = 0.5f;   // 0..1, 0,5 = neutre
    float espace = 0.0f;      // 0..1, 0 = sec
    float volume = 0.8f;      // 0..1, 0,8 = 0 dB
};

struct Rendered
{
    Stereo audio;
    int impactSample = 0;     // position du point d'impact dans le rendu (sur un debut de temps)
    double bpm = 120.0;
    int bars = 2;
};

inline double barSeconds (double bpm) { return 4.0 * 60.0 / bpm; }
inline double beatSeconds (double bpm) { return 60.0 / bpm; }

// ------------------------------------------------- longueurs autorisees
// Un son qui evolue ne peut etre etire qu'entre x0,5 et x2 (sinon il s'abime) : le bouton de mesure est grise.
constexpr double kMinStretch = 0.5, kMaxStretch = 2.0;

inline double stretchedSeconds (const Item& it)
{
    if (it.part == StretchPart::Pre)  return it.impact;
    if (it.part == StretchPart::Post) return it.duration - it.impact;
    return it.duration;
}

inline bool lengthAllowed (const Item& it, int bars, double bpm)
{
    if (it.type != SoundType::Evolue) return true;
    const double natural = stretchedSeconds (it);
    if (natural <= 0.05) return false;
    const double ratio = bars * barSeconds (bpm) / natural;
    return ratio >= kMinStretch && ratio <= kMaxStretch;
}

// la longueur autorisee la plus proche de celle demandee (utilisee si l'utilisateur choisit un bouton grise)
inline int nearestAllowedBars (const Item& it, int wanted, double bpm)
{
    static const int choices[] = { 1, 2, 4, 8 };
    int best = -1; double bestDist = 1e9;
    for (int b : choices)
        if (lengthAllowed (it, b, bpm))
        {
            const double d = std::abs (std::log2 ((double) b / wanted));
            if (d < bestDist) { bestDist = d; best = b; }
        }
    return best > 0 ? best : wanted;
}

// Un son qui evolue trop court pour tenir 1 mesure (ou trop long pour 8) a ce tempo :
// on le joue a sa vitesse naturelle, son point d'impact cale sur un temps (comme un son qui frappe).
inline bool anyLengthAllowed (const Item& it, double bpm)
{
    for (int b : { 1, 2, 4, 8 }) if (lengthAllowed (it, b, bpm)) return true;
    return false;
}

// ---------------------------------------------------------------- outils
inline Stereo slice (const Stereo& s, int a, int b)
{
    a = std::clamp (a, 0, s.size()); b = std::clamp (b, a, s.size());
    Stereo o; o.l.assign (s.l.begin() + a, s.l.begin() + b); o.r.assign (s.r.begin() + a, s.r.begin() + b); return o;
}

inline void append (Stereo& dst, const Stereo& src)
{
    dst.l.insert (dst.l.end(), src.l.begin(), src.l.end());
    dst.r.insert (dst.r.end(), src.r.begin(), src.r.end());
}

inline void fadeIn (Stereo& s, int n)
{
    n = std::min (n, s.size());
    for (int i = 0; i < n; ++i) { const float g = (float) i / (float) n; s.l[(size_t) i] *= g; s.r[(size_t) i] *= g; }
}

inline void fadeOut (Stereo& s, int n)
{
    n = std::min (n, s.size());
    const int st = s.size() - n;
    for (int i = 0; i < n; ++i) { const float g = 1.0f - (float) i / (float) n; s.l[(size_t) (st + i)] *= g * g; s.r[(size_t) (st + i)] *= g * g; }
}

inline float rms (const Stereo& s)
{
    double a = 0; for (int i = 0; i < s.size(); ++i) a += 0.5 * (s.l[(size_t) i] * s.l[(size_t) i] + s.r[(size_t) i] * s.r[(size_t) i]);
    return (float) std::sqrt (a / std::max (1, s.size())) + 1e-9f;
}

// Etirement de haute qualite a une longueur exacte (hauteur conservee).
inline Stereo stretchTo (const Stereo& in, int outLen)
{
    Stereo out; out.resize (outLen);
    if (in.size() < 64 || outLen < 64) return out;
    if (in.size() == outLen) return in;
    signalsmith::stretch::SignalsmithStretch<float> st;
    st.presetDefault (2, (float) kSampleRate);
    std::vector<float*> inPtr { const_cast<float*> (in.l.data()), const_cast<float*> (in.r.data()) };
    std::vector<float*> outPtr { out.l.data(), out.r.data() };
    if (! st.exact (inPtr, in.size(), outPtr, outLen))
    {
        // trop court pour l'etirement exact : lecture a vitesse variable (repli)
        const double step = (double) in.size() / outLen;
        for (int i = 0; i < outLen; ++i)
        {
            const double p = i * step; const int a = std::min ((int) p, in.size() - 1), b = std::min (a + 1, in.size() - 1);
            const float f = (float) (p - a);
            out.l[(size_t) i] = in.l[(size_t) a] * (1 - f) + in.l[(size_t) b] * f;
            out.r[(size_t) i] = in.r[(size_t) a] * (1 - f) + in.r[(size_t) b] * f;
        }
    }
    return out;
}

// ---------------------------------------------------------------- filtres (RBJ)
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] = { 0, 0 }, z2[2] = { 0, 0 };
    void shelf (double f0, double gainDb, bool high)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2 * kPi * f0 / kSampleRate;
        const double c = std::cos (w), s = std::sin (w), al = s / 2 * std::sqrt (2.0), sq = 2 * std::sqrt (A) * al;
        double B0, B1, B2, A0, A1, A2;
        if (high)
        {
            B0 = A * ((A + 1) + (A - 1) * c + sq); B1 = -2 * A * ((A - 1) + (A + 1) * c); B2 = A * ((A + 1) + (A - 1) * c - sq);
            A0 = (A + 1) - (A - 1) * c + sq; A1 = 2 * ((A - 1) - (A + 1) * c); A2 = (A + 1) - (A - 1) * c - sq;
        }
        else
        {
            B0 = A * ((A + 1) - (A - 1) * c + sq); B1 = 2 * A * ((A - 1) - (A + 1) * c); B2 = A * ((A + 1) - (A - 1) * c - sq);
            A0 = (A + 1) + (A - 1) * c + sq; A1 = -2 * ((A - 1) + (A + 1) * c); A2 = (A + 1) + (A - 1) * c - sq;
        }
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    void highpass (double f0, double q = 0.707)
    {
        const double w = 2 * kPi * f0 / kSampleRate, c = std::cos (w), al = std::sin (w) / (2 * q), A0 = 1 + al;
        b0 = (1 + c) / 2 / A0; b1 = -(1 + c) / A0; b2 = (1 + c) / 2 / A0; a1 = -2 * c / A0; a2 = (1 - al) / A0;
    }
    inline float run (float x, int ch)
    {
        const double y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch]; z2[ch] = b2 * x - a2 * y;
        return (float) y;
    }
    void process (Stereo& s) { for (int i = 0; i < s.size(); ++i) { s.l[(size_t) i] = run (s.l[(size_t) i], 0); s.r[(size_t) i] = run (s.r[(size_t) i], 1); } }
};

// ---------------------------------------------------------------- reverb (8 lignes de retard)
inline void addSpace (Stereo& s, float amount)
{
    if (amount <= 0.001f) return;
    const double decay = 0.8 + 3.2 * amount;                         // secondes (RT60)
    const int tail = (int) (decay * kSampleRate);
    Stereo out = s; out.l.resize ((size_t) (s.size() + tail), 0.0f); out.r.resize ((size_t) (s.size() + tail), 0.0f);
    static const int base[8] = { 1117, 1301, 1489, 1637, 1811, 1973, 2161, 2333 };
    const double size = 1.0 + amount;
    std::vector<std::vector<float>> line (8); std::vector<int> pos (8, 0), len (8);
    std::vector<float> lp (8, 0.0f);
    for (int k = 0; k < 8; ++k) { len[(size_t) k] = (int) (base[k] * size * 2.2); line[(size_t) k].assign ((size_t) len[(size_t) k], 0.0f); }
    std::vector<float> g (8);
    for (int k = 0; k < 8; ++k) g[(size_t) k] = (float) std::pow (10.0, -3.0 * len[(size_t) k] / (decay * kSampleRate));
    const float damp = 0.35f - 0.15f * amount;
    const int pre = (int) (0.015 * kSampleRate);
    const float wet = 0.18f + 0.5f * amount;
    float v[8];
    for (int i = 0; i < out.size(); ++i)
    {
        const int j = i - pre;
        const float inL = (j >= 0 && j < s.size()) ? s.l[(size_t) j] : 0.0f, inR = (j >= 0 && j < s.size()) ? s.r[(size_t) j] : 0.0f;
        float sum = 0;
        for (int k = 0; k < 8; ++k) { v[k] = line[(size_t) k][(size_t) pos[(size_t) k]]; sum += v[k]; }
        const float h = sum * 0.25f;                                  // matrice de Householder
        float oL = 0, oR = 0;
        for (int k = 0; k < 8; ++k)
        {
            float x = (v[k] - h) * g[(size_t) k];
            lp[(size_t) k] += (1.0f - damp) * (x - lp[(size_t) k]); x = lp[(size_t) k];
            x += (k & 1) ? inR : inL;
            line[(size_t) k][(size_t) pos[(size_t) k]] = x;
            if (++pos[(size_t) k] >= len[(size_t) k]) pos[(size_t) k] = 0;
            if (k & 1) oR += v[k]; else oL += v[k];
        }
        out.l[(size_t) i] += wet * 0.3f * oL; out.r[(size_t) i] += wet * 0.3f * oR;
    }
    // coupe la queue devenue inaudible
    int last = out.size() - 1;
    while (last > s.size() && std::abs (out.l[(size_t) last]) < 1e-5f && std::abs (out.r[(size_t) last]) < 1e-5f) --last;
    out.l.resize ((size_t) last + 1); out.r.resize ((size_t) last + 1);
    fadeOut (out, std::min ((int) (0.05 * kSampleRate), out.size() / 4));
    s = std::move (out);
}

// TAILLE, BRILLANCE, ESPACE, VOLUME puis limiteur doux (jamais de saturation numerique)
inline void applyKnobs (Stereo& s, const Knobs& k)
{
    const float t = (k.taille - 0.5f) * 2.0f;                          // -1..+1
    Biquad body; body.shelf (110.0, 6.0 * t, false); body.process (s);
    if (t > 0)
    {
        const float drive = 1.0f + 3.0f * t;
        for (int i = 0; i < s.size(); ++i)
        {
            s.l[(size_t) i] = std::tanh (drive * s.l[(size_t) i]) / std::tanh (drive);
            s.r[(size_t) i] = std::tanh (drive * s.r[(size_t) i]) / std::tanh (drive);
        }
    }
    else
    {
        for (int i = 0; i < s.size(); ++i)                              // plus petit : un peu plus etroit
        {
            const float m = 0.5f * (s.l[(size_t) i] + s.r[(size_t) i]), d = 0.5f * (s.l[(size_t) i] - s.r[(size_t) i]) * (1.0f + 0.5f * t);
            s.l[(size_t) i] = m + d; s.r[(size_t) i] = m - d;
        }
    }
    const float b = (k.brillance - 0.5f) * 2.0f;
    Biquad hi; hi.shelf (3200.0, 9.0 * b, true); hi.process (s);
    Biquad lo; lo.shelf (250.0, -3.0 * b, false); lo.process (s);
    Biquad hp; hp.highpass (22.0); hp.process (s);

    addSpace (s, k.espace);

    const float gain = std::pow (std::max (0.0f, k.volume) / 0.8f, 2.0f);
    float peak = 0;
    for (int i = 0; i < s.size(); ++i) { s.l[(size_t) i] *= gain; s.r[(size_t) i] *= gain; peak = std::max ({ peak, std::abs (s.l[(size_t) i]), std::abs (s.r[(size_t) i]) }); }
    const float ceiling = 0.966f;                                      // -0,3 dBFS
    if (peak > ceiling)
        for (int i = 0; i < s.size(); ++i)
        {
            s.l[(size_t) i] = ceiling * std::tanh (s.l[(size_t) i] / ceiling);
            s.r[(size_t) i] = ceiling * std::tanh (s.r[(size_t) i] / ceiling);
        }
}

// ---------------------------------------------------------------- rendu principal
struct Assets
{
    std::vector<Stereo> claps;                                        // claps de Dan, meme salle
    std::vector<std::pair<std::string, Stereo>> beds;                // foules de fond (boucles)
    const Stereo* bed (const std::string& n) const { for (auto& b : beds) if (b.first == n) return &b.second; return nullptr; }
};

// Rend le FX au tempo. Le fichier commence toujours sur un debut de temps,
// et son point d'impact tombe exactement sur un debut de temps (impactSample).
inline Rendered render (const Item& itIn, const Stereo& src, const Assets& assets, double bpm, int bars, const Knobs& knobs)
{
    Rendered r; r.bpm = bpm; r.bars = bars;
    Item it = itIn;
    if (it.type == SoundType::Evolue && ! anyLengthAllowed (it, bpm)) it.type = SoundType::Frappe;
    else if (it.type == SoundType::Evolue && ! lengthAllowed (it, bars, bpm)) r.bars = bars = nearestAllowedBars (it, bars, bpm);
    const double beatLenD = beatSeconds (bpm) * kSampleRate;
    const int target = (int) std::llround (bars * barSeconds (bpm) * kSampleRate);
    // un impact a moins de 10 ms du debut est considere comme au debut (pas de silence inutile)
    const int imp = it.impact < 0.01 ? 0 : (int) std::llround (it.impact * kSampleRate);
    // silence a ajouter devant pour que l'impact tombe exactement sur un debut de temps
    auto padFor = [&] (int headLen) { if (headLen <= 0) return 0; const double k = std::ceil (headLen / beatLenD - 1e-9);
                                      return (int) std::llround (k * beatLenD) - headLen; };
    Stereo out;

    switch (it.type)
    {
        case SoundType::Evolue:
        {
            if (it.part == StretchPart::Pre)                          // monte jusqu'a l'impact : impact = fin de la derniere mesure
            {
                out = stretchTo (slice (src, 0, imp), target);
                append (out, slice (src, imp, src.size()));
                r.impactSample = target;
            }
            else                                                      // frappe puis descend : l'impact est au debut
            {
                Stereo head = slice (src, 0, imp);
                out.resize (padFor (head.size())); append (out, head);
                r.impactSample = out.size();
                append (out, stretchTo (slice (src, imp, src.size()), target));
            }
            break;
        }
        case SoundType::Frappe:
        {
            // pas d'etirement : on cale l'impact sur un temps, LONGUEUR = longueur de la queue
            Stereo head = slice (src, 0, imp);
            out.resize (padFor (head.size())); append (out, head);
            r.impactSample = out.size();
            Stereo tail = slice (src, imp, src.size());
            if (tail.size() > target)
            {
                tail = slice (tail, 0, target);
                fadeOut (tail, std::min ((int) (0.35 * tail.size()), (int) (0.6 * kSampleRate)));
            }
            append (out, tail);
            break;
        }
        case SoundType::Ambiance:
        {
            // prolongee en boucle douce (fondu enchaine a puissance constante) jusqu'a la longueur voulue
            const int xf = std::min ((int) (0.6 * kSampleRate), src.size() / 3);
            out = slice (src, 0, std::min (src.size(), target));
            while (out.size() < target)
            {
                const int start = std::min ((int) (0.25 * src.size()), src.size() - xf - 1);
                Stereo seg = slice (src, start, src.size());
                const int o0 = out.size() - xf;
                for (int i = 0; i < xf; ++i)
                {
                    const float a = (float) i / xf, gIn = std::sin (a * (float) kPi_2), gOut = std::cos (a * (float) kPi_2);
                    out.l[(size_t) (o0 + i)] = out.l[(size_t) (o0 + i)] * gOut + seg.l[(size_t) i] * gIn;
                    out.r[(size_t) (o0 + i)] = out.r[(size_t) (o0 + i)] * gOut + seg.r[(size_t) i] * gIn;
                }
                append (out, slice (seg, xf, seg.size()));
            }
            out = slice (out, 0, target);
            fadeIn (out, (int) (0.02 * kSampleRate));
            fadeOut (out, (int) (0.4 * kSampleRate));
            r.impactSample = 0;
            break;
        }
        case SoundType::Rythme:
        {
            // les claps sont rejoues au tempo (pas etires) + la foule de fond
            const int tailLen = (int) (1.2 * kSampleRate);
            out.resize (target + tailLen);
            std::mt19937 rng (1234u + (unsigned) it.name.size());
            std::uniform_int_distribution<int> pick (0, std::max (0, (int) assets.claps.size() - 1));
            std::normal_distribution<float> jitter (0.0f, 0.003f);
            std::uniform_real_distribution<float> velVar (-1.2f, 0.0f);
            for (int b = 0; b < bars; ++b)
                for (auto& h : it.hits)
                {
                    if (assets.claps.empty()) break;
                    const Stereo& c = assets.claps[(size_t) pick (rng)];
                    const int at = std::max (0, (int) std::llround ((b * 4 + h.beat) * beatLenD + jitter (rng) * kSampleRate));
                    const float v = h.vel * std::pow (10.0f, velVar (rng) / 20.0f);
                    for (int i = 0; i < c.size() && at + i < out.size(); ++i)
                    { out.l[(size_t) (at + i)] += v * c.l[(size_t) i]; out.r[(size_t) (at + i)] += v * c.r[(size_t) i]; }
                }
            if (const Stereo* bed = assets.bed (it.bed))
            {
                Stereo bd; bd.resize (out.size());
                for (int i = 0; i < bd.size(); ++i) { bd.l[(size_t) i] = bed->l[(size_t) (i % bed->size())]; bd.r[(size_t) i] = bed->r[(size_t) (i % bed->size())]; }
                fadeIn (bd, (int) (0.05 * kSampleRate));
                Stereo claps = slice (out, 0, target);
                const float g = rms (claps) / rms (bd) * std::pow (10.0f, it.bedDb / 20.0f);
                for (int i = 0; i < out.size(); ++i) { out.l[(size_t) i] += g * bd.l[(size_t) i]; out.r[(size_t) i] += g * bd.r[(size_t) i]; }
            }
            fadeOut (out, tailLen);
            r.impactSample = 0;
            break;
        }
    }

    // niveau de depart identique pour tous les sons (-1 dBFS) avant les boutons
    float peak = 1e-9f;
    for (int i = 0; i < out.size(); ++i) peak = std::max ({ peak, std::abs (out.l[(size_t) i]), std::abs (out.r[(size_t) i]) });
    const float norm = 0.891f / peak;
    for (int i = 0; i < out.size(); ++i) { out.l[(size_t) i] *= norm; out.r[(size_t) i] *= norm; }

    applyKnobs (out, knobs);
    r.audio = std::move (out);
    return r;
}

} // namespace dfx

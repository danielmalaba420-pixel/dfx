// DFX by Danova — interface Obsidienne.
#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
const juce::Colour kEmerald (34, 230, 140), kInk (190, 196, 194), kDim (95, 102, 100), kGreenDim (90, 150, 120);
const juce::Colour kOrange (255, 120, 30), kRed (232, 32, 28), kStar (255, 150, 40);

struct CatInfo { const char* key; const char* label; const char* sub; };
const CatInfo kCats[] = {
    { "MONTEES", "MONTÉES", "RISERS" }, { "DESCENTES", "DESCENTES", "DOWNLIFTERS" }, { "IMPACTS", "IMPACTS", "HITS" },
    { "SUB DROPS", "SUB DROPS", "BASS DROPS" }, { "WHOOSH", "WHOOSH", "TRANSITIONS" }, { "REVERSE", "REVERSE", "REVERSE FX" },
    { "SWELLS", "SWELLS", "SWELLS" }, { "STOPS", "STOPS", "TAPE STOPS" }, { "GLITCH", "GLITCH", "GLITCH FX" },
    { "TEXTURES", "TEXTURES", "AMBIENCES" }, { "VOIX", "VOIX", "VOCAL FX" }, { "TRANSFORMERS", "TRANSFORMERS", "MECHANICAL FX" },
    { "ACCLAMATIONS", "ACCLAMATIONS", "CROWD" } };

const CatInfo* catInfo (const std::string& key)
{
    for (auto& c : kCats) if (key == c.key) return &c;
    return nullptr;
}

juce::Colour ringColour (float t) { return kOrange.interpolatedWith (kRed, juce::jlimit (0.0f, 1.0f, t)); }

void star (juce::Graphics& g, float cx, float cy, float r, juce::Colour c, bool filled)
{
    juce::Path p;
    for (int k = 0; k < 10; ++k)
    {
        const float a = -juce::MathConstants<float>::halfPi + k * juce::MathConstants<float>::pi / 5.0f;
        const float rr = (k % 2 == 0) ? r : r * 0.45f;
        if (k == 0) p.startNewSubPath (cx + rr * std::cos (a), cy + rr * std::sin (a)); else p.lineTo (cx + rr * std::cos (a), cy + rr * std::sin (a));
    }
    p.closeSubPath();
    g.setColour (c);
    if (filled) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (1.2f));
}

// knobs : centres et rayon de l'anneau (coordonnees 1000 x 640)
const float kKnobX[4] = { 310, 425, 540, 655 };
constexpr float kKnobY = 517.5f, kRingR = 50.0f;
const char* kKnobIds[4] = { "taille", "brillance", "espace", "volume" };
} // namespace

DFXEditor::DFXEditor (DFXProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    skin = juce::ImageCache::getFromMemory (BinaryData::skin_bg_png, BinaryData::skin_bg_pngSize);
    faces[0] = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_otf, BinaryData::InterSemiBold_otfSize);
    faces[1] = juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf, BinaryData::InterMedium_otfSize);
    faces[2] = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_otf, BinaryData::InterBold_otfSize);
    faces[3] = juce::Typeface::createSystemTypefaceFor (BinaryData::InterDisplaySemiBold_otf, BinaryData::InterDisplaySemiBold_otfSize);
    setSize (kW, kH);
    startTimerHz (30);
}

juce::Font DFXEditor::font (int which, float size) const
{
    return juce::Font (juce::FontOptions (faces[juce::jlimit (0, 3, which)]).withHeight (size));
}

void DFXEditor::drawSpaced (juce::Graphics& g, const juce::String& t, float x, float y, juce::Justification j, float spacing)
{
    // texte espace comme sur la facade (lettres ecartees)
    juce::GlyphArrangement ga; ga.addLineOfText (g.getCurrentFont(), t, 0, 0);
    float total = 0;
    for (int i = 0; i < ga.getNumGlyphs(); ++i) total += ga.getGlyph (i).getRight() - ga.getGlyph (i).getLeft();
    total += spacing * (float) juce::jmax (0, t.length() - 1);
    float cx = x;
    if (j.testFlags (juce::Justification::horizontallyCentred)) cx -= total / 2; else if (j.testFlags (juce::Justification::right)) cx -= total;
    const float base = y + g.getCurrentFont().getAscent() * 0.5f - g.getCurrentFont().getDescent() * 0.5f;
    for (int i = 0; i < t.length(); ++i)
    {
        const juce::String ch = t.substring (i, i + 1);
        g.drawSingleLineText (ch, juce::roundToInt (cx), juce::roundToInt (base));
        cx += g.getCurrentFont().getStringWidthFloat (ch) + spacing;
    }
}

void DFXEditor::timerCallback()
{
    const int v = proc.uiVersion.load();
    if (v != lastUi || proc.isPlaying()) { lastUi = v; repaint(); }
}

// ---------------------------------------------------------------- dessin
void DFXEditor::paint (juce::Graphics& g)
{
    g.drawImage (skin, getLocalBounds().toFloat());
    drawCategories (g);
    drawScreen (g);
    drawKnobs (g);
    drawLengths (g);
    drawButtons (g);

    // ecrans du haut
    g.setColour (kEmerald);
    g.setFont (font (3, 15.0f));
    g.drawText (juce::String (proc.tempo(), proc.tempo() == std::floor (proc.tempo()) ? 0 : 1) + " BPM", 724, 38, 88, 30, juce::Justification::centredRight);
    g.drawText (juce::String ((int) proc.bank().items.size()) + " FX", 844, 38, 88, 30, juce::Justification::centredRight);
}

void DFXEditor::drawCategories (juce::Graphics& g)
{
    const auto& cats = proc.bank().categories;
    for (int i = 0; i < (int) cats.size() && i < 13; ++i)
    {
        const float yc = (188.0f + i * 62.0f + 27.0f) / 2.0f;
        const auto* ci = catInfo (cats[(size_t) i]);
        const juce::String label = juce::String::fromUTF8 (ci ? ci->label : cats[(size_t) i].c_str());
        const bool on = i == proc.category();
        if (on)
        {
            // voyant vert sous le verre
            g.setColour (kEmerald.withAlpha (0.25f)); g.fillRoundedRectangle (40.5f, yc - 9, 8, 18, 3);
            g.setColour (kEmerald); g.fillRoundedRectangle (43.0f, yc - 6.5f, 3.5f, 13, 1.7f);
        }
        g.setFont (font (0, 10.0f));
        g.setColour (on ? kEmerald : kInk);
        drawSpaced (g, label, 56, yc, juce::Justification::left, 1.5f);
        g.setFont (font (1, 7.0f)); g.setColour (kDim);
        g.drawText (juce::String (i + 1).paddedLeft ('0', 2), 180, (int) yc - 6, 25, 12, juce::Justification::centredRight);
    }
    // sync tempo
    const bool sync = proc.params.getRawParameterValue ("sync")->load() > 0.5f;
    g.setColour (sync ? kEmerald : juce::Colour (40, 48, 45));
    g.fillEllipse (195.5f, 524.5f, 7, 7);
    if (sync) { g.setColour (kEmerald.withAlpha (0.25f)); g.fillEllipse (192, 521, 14, 14); }
}

std::vector<int> DFXEditor::visibleItems() const
{
    const auto& b = proc.bank();
    if (proc.category() < 0 || proc.category() >= (int) b.categories.size()) return {};
    auto all = b.itemsIn (b.categories[(size_t) proc.category()]);
    if (! proc.showFavouritesOnly) return all;
    std::vector<int> f; for (int i : all) if (proc.isFavourite (i)) f.push_back (i);
    return f;
}

void DFXEditor::drawScreen (juce::Graphics& g)
{
    if (! proc.bankLoaded())
    {
        g.setColour (kEmerald); g.setFont (font (0, 16.0f));
        g.drawText ("Banque de sons introuvable", screenR.reduced (20).withHeight (40).translated (0, 90), juce::Justification::centred);
        g.setColour (kGreenDim); g.setFont (font (1, 10.0f));
        g.drawText (juce::String::fromUTF8 ("Réinstalle DFX : les sons vont dans ") + proc.bankFolder().getFullPathName(), screenR.reduced (20).withHeight (30).translated (0, 130), juce::Justification::centred);
        return;
    }
    const auto& b = proc.bank();
    const int cat = proc.category();
    const auto* ci = catInfo (b.categories[(size_t) cat]);

    // titre de la categorie
    g.setFont (font (3, 17.0f)); g.setColour (kEmerald);
    const juce::String title = juce::String::fromUTF8 (ci ? ci->label : b.categories[(size_t) cat].c_str());
    drawSpaced (g, title, 260, 118, juce::Justification::left, 2.0f);
    const float tw = font (3, 17.0f).getStringWidthFloat (title) + 2.0f * (float) title.length();
    g.setFont (font (1, 9.0f)); g.setColour (kGreenDim);
    drawSpaced (g, ci ? ci->sub : "", 264 + tw, 119, juce::Justification::left, 2.0f);
    const auto all = b.itemsIn (b.categories[(size_t) cat]);
    const juce::String info = juce::String ((int) all.size()) + juce::String::fromUTF8 (" FX  ·  ") + juce::String (proc.favouriteCount (cat)) + " FAVORIS"
                            + (proc.showFavouritesOnly ? juce::String::fromUTF8 ("  ·  ★ SEULS") : juce::String());
    drawSpaced (g, info, 940, 119, juce::Justification::right, 1.2f);

    // liste des sons
    const auto items = visibleItems();
    listScroll = juce::jlimit (0, juce::jmax (0, (int) items.size() - kRows), listScroll);
    for (int row = 0; row < kRows && row + listScroll < (int) items.size(); ++row)
    {
        const int gi = items[(size_t) (row + listScroll)];
        const float yc = 154.0f + row * 24.0f;
        const bool sel = gi == proc.selectedItem();
        if (sel)
        {
            g.setColour (juce::Colour (14, 90, 56).withAlpha (0.7f)); g.fillRoundedRectangle (254, yc - 10.5f, 182, 21, 5);
        }
        else if (row == hoverRow)
        {
            g.setColour (juce::Colour (14, 90, 56).withAlpha (0.25f)); g.fillRoundedRectangle (254, yc - 10.5f, 182, 21, 5);
        }
        const int number = (int) (std::find (all.begin(), all.end(), gi) - all.begin()) + 1;
        g.setFont (font (sel ? 0 : 1, 8.5f)); g.setColour (sel ? juce::Colour (160, 255, 200) : juce::Colour (70, 110, 92));
        g.drawText (juce::String (number).paddedLeft ('0', 2), 262, (int) yc - 7, 20, 14, juce::Justification::centredLeft);
        g.setFont (font (sel ? 0 : 1, 11.5f)); g.setColour (sel ? juce::Colour (215, 255, 232) : juce::Colour (150, 175, 162));
        g.drawText (juce::String::fromUTF8 (b.items[(size_t) gi].name.c_str()), 286, (int) yc - 9, sel ? 118 : 134, 18, juce::Justification::centredLeft, true);
        if (proc.isFavourite (gi)) star (g, sel ? 406.0f : 423.0f, yc, 4.0f, kStar, true);
        if (sel)
        {
            juce::Path tri; tri.addTriangle (423, yc - 4, 429, yc, 423, yc + 4);
            g.setColour (kEmerald); g.fillPath (tri);
        }
    }
    if ((int) items.size() > kRows)                               // barre de defilement
    {
        const float h = 240.0f * kRows / items.size(), y = 142.0f + (240.0f - h) * listScroll / juce::jmax (1, (int) items.size() - kRows);
        g.setColour (kGreenDim.withAlpha (0.5f)); g.fillRoundedRectangle (440, y, 2.5f, h, 1.2f);
    }
    if (items.empty())
    {
        g.setFont (font (1, 10.0f)); g.setColour (kGreenDim);
        g.drawText (juce::String::fromUTF8 ("Aucun favori dans cette catégorie"), listR, juce::Justification::centred);
    }

    // forme d'onde + infos du son choisi
    drawWaveform (g, waveR);

    auto res = proc.current();
    const int gi = proc.selectedItem();
    if (gi >= 0 && gi < (int) b.items.size())
    {
        const auto& it = b.items[(size_t) gi];
        g.setFont (font (0, 11.0f)); g.setColour (juce::Colour (215, 255, 232));
        const juce::String nm = juce::String::fromUTF8 (it.name.c_str()).toUpperCase();
        drawSpaced (g, nm, 465, 345, juce::Justification::left, 1.5f);
        const float nw = font (0, 11.0f).getStringWidthFloat (nm) + 1.5f * (float) nm.length();
        juce::String line;
        if (res != nullptr && res->itemIndex == gi)
        {
            const int bars = res->barsUsed;
            const double secs = res->r.audio.size() / dfx::kSampleRate;
            if (it.type == dfx::SoundType::Evolue || it.type == dfx::SoundType::Rythme || it.type == dfx::SoundType::Ambiance)
                line << bars << (bars > 1 ? " MESURES" : " MESURE") << juce::String::fromUTF8 ("  ·  ");
            line << juce::String (res->r.bpm, 0) << juce::String::fromUTF8 (" BPM  ·  ") << juce::String (secs, 1).replaceCharacter ('.', ',') << " s";
        }
        else line = juce::String::fromUTF8 ("PRÉPARATION...");
        g.setFont (font (1, 9.5f)); g.setColour (juce::Colour (110, 170, 140));
        drawSpaced (g, line, 470 + nw + 10, 345, juce::Justification::left, 1.0f);

        juce::String hint;
        switch (it.type)
        {
            case dfx::SoundType::Evolue:   hint = it.part == dfx::StretchPart::Pre ? juce::String::fromUTF8 ("Monte jusqu'au point d'impact, pile sur le temps") : juce::String::fromUTF8 ("Frappe sur le temps puis descend au tempo"); break;
            case dfx::SoundType::Frappe:   hint = juce::String::fromUTF8 ("Calé sur le temps · LONGUEUR règle la queue du son"); break;
            case dfx::SoundType::Rythme:   hint = juce::String::fromUTF8 ("Claps rejoués au tempo de ton projet"); break;
            case dfx::SoundType::Ambiance: hint = juce::String::fromUTF8 ("Ambiance prolongée en boucle douce"); break;
        }
        g.setFont (font (1, 8.5f)); g.setColour (juce::Colour (80, 125, 104));
        g.drawText (hint, 465, 362, 280, 16, juce::Justification::centredLeft);
    }

    // poignee de glisser-deposer
    g.setColour (juce::Colour (10, 70, 44).withAlpha (0.9f)); g.fillRoundedRectangle (dragR, 8);
    g.setColour (kEmerald.withAlpha (draggingFile ? 1.0f : 0.85f)); g.drawRoundedRectangle (dragR, 8, 1.2f);
    g.setColour (kEmerald.withAlpha (0.18f)); g.drawRoundedRectangle (dragR.expanded (2), 9, 3.0f);
    for (int r = 0; r < 3; ++r) for (int c = 0; c < 2; ++c) { g.setColour (juce::Colour (150, 255, 200)); g.fillEllipse (dragR.getX() + 11.5f + c * 6, dragR.getY() + 11.5f + r * 6, 3, 3); }
    g.setFont (font (2, 9.5f)); g.setColour (juce::Colour (225, 255, 238));
    drawSpaced (g, "GLISSER VERS LA PISTE", dragR.getX() + 32, dragR.getCentreY(), juce::Justification::left, 1.0f);
    juce::Path arrow; const float ax = dragR.getRight() - 13, ay = dragR.getCentreY();
    arrow.startNewSubPath (ax - 8, ay); arrow.lineTo (ax, ay);
    g.strokePath (arrow, juce::PathStrokeType (1.5f));
    juce::Path head; head.addTriangle (ax + 1, ay, ax - 4, ay - 4, ax - 4, ay + 4); g.fillPath (head);
}

void DFXEditor::drawWaveform (juce::Graphics& g, juce::Rectangle<float> r)
{
    auto res = proc.current();
    const float mid = r.getCentreY();
    g.setColour (juce::Colour (22, 60, 44)); g.drawHorizontalLine ((int) mid, r.getX(), r.getRight());
    if (res == nullptr || res->r.audio.size() == 0) return;
    const auto& a = res->r.audio;
    const int n = a.size();
    const double beat = 60.0 / res->r.bpm * dfx::kSampleRate;

    // grille : mesures et temps
    const double barLen = beat * 4;
    const int nBars = (int) std::ceil (n / barLen);
    for (int bIdx = 0; bIdx <= nBars; ++bIdx)
    {
        const float x = r.getX() + (float) (bIdx * barLen / n) * r.getWidth();
        if (x > r.getRight() + 0.5f) break;
        g.setColour (juce::Colour (28, 72, 52)); g.drawVerticalLine ((int) x, r.getY() + 11, r.getBottom());
        if (bIdx < nBars) { g.setFont (font (0, 8.0f)); g.setColour (juce::Colour (80, 150, 115)); g.drawText (juce::String (bIdx + 1), (int) x + 4, (int) r.getY() - 2, 20, 12, juce::Justification::centredLeft); }
        for (int q = 1; q < 4; ++q)
        {
            const float xq = r.getX() + (float) ((bIdx * barLen + q * beat) / n) * r.getWidth();
            if (xq < r.getRight()) { g.setColour (juce::Colour (28, 72, 52)); g.drawVerticalLine ((int) xq, r.getY() + 15, r.getY() + 20); }
        }
    }

    // forme d'onde (enveloppe par colonne)
    const int cols = (int) r.getWidth();
    const float amp = r.getHeight() / 2 - 14;
    float peak = 1e-6f;
    std::vector<float> env ((size_t) cols, 0.0f);
    for (int c = 0; c < cols; ++c)
    {
        const int s0 = (int) ((double) c / cols * n), s1 = juce::jmax (s0 + 1, (int) ((double) (c + 1) / cols * n));
        float m = 0; for (int i = s0; i < s1 && i < n; i += 4) m = juce::jmax (m, std::abs (a.l[(size_t) i]), std::abs (a.r[(size_t) i]));
        env[(size_t) c] = m; peak = juce::jmax (peak, m);
    }
    const double prog = proc.playProgress();
    for (int c = 0; c < cols; c += 2)
    {
        const float t = (float) c / cols, h = env[(size_t) c] / peak * amp;
        auto col = juce::Colour::fromFloatRGBA (0.08f + 0.15f * t, 0.45f + 0.5f * t, 0.28f + 0.3f * t, 1.0f);
        if (prog >= 0 && t > prog) col = col.withMultipliedBrightness (0.55f);
        g.setColour (col.withAlpha (0.35f)); g.fillRect (r.getX() + c - 1, mid - h - 2, 4.0f, 2 * h + 4);
        g.setColour (col); g.fillRect (r.getX() + c, mid - h, 1.6f, 2 * h);
    }

    // point d'impact
    const auto& itemShown = proc.bank().items[(size_t) juce::jlimit (0, (int) proc.bank().items.size() - 1, res->itemIndex)];
    if (itemShown.type == dfx::SoundType::Evolue || itemShown.type == dfx::SoundType::Frappe)
    {
        const float xi = r.getX() + (float) res->r.impactSample / n * r.getWidth();
        g.setColour (juce::Colour (60, 200, 130)); g.drawLine (xi, r.getY() + 11, xi, r.getBottom(), 1.5f);
        g.setFont (font (0, 7.5f)); g.setColour (juce::Colour (120, 230, 170));
        const bool right = xi > r.getCentreX();
        g.drawText ("POINT D'IMPACT", right ? (int) xi - 104 : (int) xi + 5, (int) r.getBottom() - 12, 100, 12,
                    right ? juce::Justification::centredRight : juce::Justification::centredLeft);
    }
    if (prog >= 0)
    {
        const float xp = r.getX() + (float) prog * r.getWidth();
        g.setColour (juce::Colour (40, 200, 120).withAlpha (0.35f)); g.fillRect (xp - 2, r.getY() + 11, 4.0f, r.getHeight() - 11);
        g.setColour (juce::Colour (220, 255, 236)); g.drawVerticalLine ((int) xp, r.getY() + 11, r.getBottom());
    }
}

void DFXEditor::drawKnobs (juce::Graphics& g)
{
    for (int k = 0; k < 4; ++k)
    {
        const float v = proc.params.getRawParameterValue (kKnobIds[k])->load();
        const float cx = kKnobX[k], cy = kKnobY;
        // anneau orange -> rouge : plus rouge quand on monte
        const float a0 = juce::MathConstants<float>::pi * 0.75f;
        const int steps = juce::jmax (2, (int) (90 * v));
        for (int s = 0; s < steps; ++s)
        {
            const float t0 = (float) s / steps * v, t1 = (float) (s + 1) / steps * v;
            juce::Path seg; seg.addCentredArc (cx, cy, kRingR, kRingR, 0, a0 + juce::MathConstants<float>::halfPi + t0 * 1.5f * juce::MathConstants<float>::pi,
                                              a0 + juce::MathConstants<float>::halfPi + t1 * 1.5f * juce::MathConstants<float>::pi + 0.01f, true);
            const auto c = ringColour ((t0 + t1) / 2);
            g.setColour (c.withAlpha (0.22f)); g.strokePath (seg, juce::PathStrokeType (6.0f));
            g.setColour (c); g.strokePath (seg, juce::PathStrokeType (2.5f));
        }
        // trait lumineux sur le bouton (il tourne avec la valeur)
        const float ang = juce::degreesToRadians (-135.0f + 270.0f * v);
        const float sx = std::sin (ang), sy = -std::cos (ang);
        g.setColour (ringColour (v).withAlpha (0.35f)); g.drawLine (cx + sx * 14, cy + sy * 14, cx + sx * 27, cy + sy * 27, 4.0f);
        g.setColour (ringColour (v).brighter (0.3f)); g.drawLine (cx + sx * 15, cy + sy * 15, cx + sx * 26.5f, cy + sy * 26.5f, 2.0f);
        g.setFont (font (1, 8.0f)); g.setColour (ringColour (v));
        g.drawText (juce::String (juce::roundToInt (v * 100)) + " %", (int) cx - 30, 596, 60, 12, juce::Justification::centred);
    }
}

void DFXEditor::drawLengths (juce::Graphics& g)
{
    static const int bars[] = { 1, 2, 4, 8 };
    const int cur = proc.lengthBars();
    for (int i = 0; i < 4; ++i)
    {
        const float x0 = (1420.0f + i * 126.0f) / 2.0f;
        const bool allowed = proc.lengthAllowed (bars[i]);
        const bool sel = bars[i] == cur;
        g.setFont (font (3, 14.0f));
        g.setColour (! allowed ? juce::Colour (55, 60, 58) : sel ? kEmerald : juce::Colour (175, 182, 180));
        g.drawText (juce::String (bars[i]), (int) x0, 450, 55, 30, juce::Justification::centred);
        if (sel)
        {
            g.setColour (kEmerald.withAlpha (allowed ? 0.25f : 0.1f)); g.fillRoundedRectangle (x0 + 15, 473, 25, 6, 3);
            g.setColour (allowed ? kEmerald : kEmerald.withAlpha (0.35f)); g.fillRoundedRectangle (x0 + 17.5f, 475, 20, 3, 1.5f);
        }
    }
}

void DFXEditor::drawButtons (juce::Graphics& g)
{
    // icone ecouter (vert, plus vif pendant l'ecoute)
    juce::Path tri; tri.addTriangle (733, 518.5f, 746, 526, 733, 533.5f);
    g.setColour (kEmerald.withAlpha (proc.isPlaying() ? 0.45f : 0.2f)); g.strokePath (tri, juce::PathStrokeType (5.0f));
    g.setColour (kEmerald); g.fillPath (tri);
    // favori du son choisi
    const bool fav = proc.isFavourite (proc.selectedItem());
    if (fav) { g.setColour (kStar.withAlpha (0.25f)); g.fillEllipse (854, 515, 22, 22); }
    star (g, 865, 526, 8.5f, fav ? kStar : juce::Colour (150, 156, 154), fav);
}

// ---------------------------------------------------------------- souris
int DFXEditor::knobAt (juce::Point<float> p) const
{
    for (int k = 0; k < 4; ++k) if (p.getDistanceFrom ({ kKnobX[k], kKnobY }) < kRingR + 6) return k;
    return -1;
}

juce::RangedAudioParameter* DFXEditor::knobParam (int k) const { return proc.params.getParameter (kKnobIds[k]); }

void DFXEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    draggingFile = false;

    // categories
    if (p.x >= 35 && p.x <= 215 && p.y >= 94 && p.y < 94 + 13 * 31)
    {
        const int i = (int) ((p.y - 94) / 31.0f);
        if (i == proc.category()) proc.showFavouritesOnly = false;
        proc.selectCategory (i); listScroll = 0; repaint(); return;
    }
    if (syncR.contains (p))
    {
        auto* s = proc.params.getParameter ("sync"); s->setValueNotifyingHost (s->getValue() > 0.5f ? 0.0f : 1.0f); repaint(); return;
    }
    // liste
    if (listR.contains (p))
    {
        const int row = (int) ((p.y - listR.getY()) / 24.0f);
        const auto items = visibleItems();
        if (row + listScroll < (int) items.size())
        {
            const int gi = items[(size_t) (row + listScroll)];
            if (p.x > 412) proc.toggleFavourite (gi);                // clic sur l'etoile
            else proc.selectItem (gi);
        }
        repaint(); return;
    }
    // "★ seuls" : clic sur le compteur de favoris
    if (juce::Rectangle<float> (780, 110, 165, 18).contains (p)) { proc.showFavouritesOnly = ! proc.showFavouritesOnly; listScroll = 0; repaint(); return; }
    // longueur
    for (int i = 0; i < 4; ++i)
    {
        const float x0 = (1420.0f + i * 126.0f) / 2.0f;
        if (juce::Rectangle<float> (x0, 450, 55, 34).contains (p))
        {
            static const int bars[] = { 1, 2, 4, 8 };
            if (proc.lengthAllowed (bars[i]))
                if (auto* l = proc.params.getParameter ("longueur")) l->setValueNotifyingHost (l->convertTo0to1 ((float) i));
            repaint(); return;
        }
    }
    if (playR.contains (p)) { proc.play(); repaint(); return; }
    if (favR.contains (p)) { proc.toggleFavourite (proc.selectedItem()); repaint(); return; }
    if (waveR.contains (p)) { proc.play(); return; }                // clic sur la forme d'onde : ecouter

    dragKnob = knobAt (p);
    if (dragKnob >= 0)
    {
        auto* prm = knobParam (dragKnob);
        prm->beginChangeGesture(); dragStartValue = prm->getValue(); dragStartY = p.y;
    }
}

void DFXEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragKnob >= 0)
    {
        const float sens = e.mods.isShiftDown() ? 600.0f : 180.0f;
        knobParam (dragKnob)->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStartValue + (dragStartY - e.position.y) / sens));
        repaint(); return;
    }
    // glisser-deposer du FX vers la piste
    if (! draggingFile && (dragR.contains (e.mouseDownPosition) || waveR.contains (e.mouseDownPosition)) && e.getDistanceFromDragStart() > 4)
    {
        const auto file = proc.exportCurrent();
        if (file.existsAsFile())
        {
            draggingFile = true;
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [this] { draggingFile = false; repaint(); });
        }
    }
}

void DFXEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragKnob >= 0) { knobParam (dragKnob)->endChangeGesture(); dragKnob = -1; }
}

void DFXEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int k = knobAt (e.position);
    if (k >= 0) { auto* prm = knobParam (k); prm->setValueNotifyingHost (prm->getDefaultValue()); repaint(); return; }
    if (listR.contains (e.position)) proc.play();                     // double-clic sur un son : l'ecouter
}

void DFXEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (listR.contains (e.position)) { listScroll += w.deltaY < 0 ? 1 : -1; repaint(); return; }
    const int k = knobAt (e.position);
    if (k >= 0)
    {
        auto* prm = knobParam (k);
        prm->beginChangeGesture(); prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, prm->getValue() + w.deltaY * 0.15f)); prm->endChangeGesture();
        repaint();
    }
}

void DFXEditor::mouseMove (const juce::MouseEvent& e)
{
    const int row = listR.contains (e.position) ? (int) ((e.position.y - listR.getY()) / 24.0f) : -1;
    if (row != hoverRow) { hoverRow = row; repaint(); }
    setMouseCursor (dragR.contains (e.position) ? juce::MouseCursor::DraggingHandCursor
                  : (knobAt (e.position) >= 0 || playR.contains (e.position) || favR.contains (e.position)) ? juce::MouseCursor::PointingHandCursor
                  : juce::MouseCursor::NormalCursor);
}

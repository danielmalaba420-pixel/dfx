// DFX by Danova — lecture de bank.txt (la fiche de chaque FX).
#pragma once

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "DFXEngine.h"

namespace dfx
{

struct BankIndex
{
    std::vector<Item> items;
    std::vector<std::string> clapFiles;          // chemins relatifs au dossier de la banque
    std::vector<std::string> categories;         // dans l'ordre d'affichage

    static std::vector<std::string> split (const std::string& s, char sep)
    {
        std::vector<std::string> out; std::string cur; std::istringstream is (s);
        while (std::getline (is, cur, sep)) out.push_back (cur);
        if (! s.empty() && s.back() == sep) out.push_back ({});
        return out;
    }

    bool parse (std::istream& in)
    {
        items.clear(); clapFiles.clear(); categories.clear();
        std::string line;
        while (std::getline (in, line))
        {
            if (! line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            auto f = split (line, '\t');
            if (f[0] == "CLAP" && f.size() >= 2) { clapFiles.push_back ("_assets/" + f[1]); continue; }
            if (f[0] != "ITEM" || f.size() < 11) continue;
            Item it;
            it.category = f[1]; it.name = f[2]; it.file = f[3];
            const char t = f[4].empty() ? 'F' : f[4][0];
            it.type = t == 'E' ? SoundType::Evolue : t == 'R' ? SoundType::Rythme : t == 'A' ? SoundType::Ambiance : SoundType::Frappe;
            const std::string& p = f[5];
            it.part = p == "pre" ? StretchPart::Pre : p == "post" ? StretchPart::Post : p == "peak" ? StretchPart::Peak
                    : p == "loop" ? StretchPart::Loop : p == "pattern" ? StretchPart::Pattern : StretchPart::None;
            it.impact = std::stod (f[6]); it.duration = std::stod (f[7]);
            if (! f[8].empty())
                for (auto& h : split (f[8], ','))
                {
                    auto bv = split (h, ':');
                    if (bv.size() == 2) it.hits.push_back ({ std::stod (bv[0]), (float) std::stod (bv[1]) });
                }
            it.bed = f[9].empty() ? std::string() : "_assets/" + f[9];
            it.bedDb = f[10].empty() ? 0.0f : (float) std::stod (f[10]);
            if (std::find (categories.begin(), categories.end(), it.category) == categories.end()) categories.push_back (it.category);
            items.push_back (std::move (it));
        }
        return ! items.empty();
    }

    bool load (const std::string& path) { std::ifstream in (path); return in && parse (in); }

    std::vector<int> itemsIn (const std::string& cat) const
    {
        std::vector<int> v; for (int i = 0; i < (int) items.size(); ++i) if (items[(size_t) i].category == cat) v.push_back (i); return v;
    }
};

} // namespace dfx

#include "texto.hpp"

#include <algorithm>

namespace comandos
{
    std::string simples(const std::string& s)
    {
        // U+00C0 a U+00FF, em ordem. '\0' = não é letra que se troque
        static const char* latim = "aaaaaaaceeeeiiiidnooooo\0ouuuuy\0saaaaaaaceeeeiiiidnooooo\0ouuuuy\0y";
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
        {
            const unsigned char c = static_cast<unsigned char>(s[i]);
            if (c >= 'A' && c <= 'Z') r += static_cast<char>(c + 32);
            else if (c == 0xC3 && i + 1 < s.size() && (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80)
            {
                const char letra = latim[static_cast<unsigned char>(s[i + 1]) - 0x80];
                if (letra) r += letra;
                else r += s[i], r += s[i + 1];
                ++i;
            }
            else r += s[i];
        }
        return r;
    }

    std::string aparar(const std::string& s)
    {
        const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
        return a == std::string::npos ? "" : s.substr(a, b - a + 1);
    }

    std::string uma_linha(const std::string& s)
    {
        std::string r = s;
        for (char& c : r)
            if (static_cast<unsigned char>(c) < 32 || c == 127) c = ' ';
        return r;
    }

    std::vector<Palavra> separar(const std::string& s)
    {
        std::vector<Palavra> r;
        size_t i = 0;
        while ((i = s.find_first_not_of(" \t\r\n", i)) != std::string::npos)
        {
            if (s[i] == '"')
            {
                const size_t f = s.find('"', i + 1);
                if (f != std::string::npos)
                {
                    r.push_back({aparar(s.substr(i + 1, f - i - 1)), i, f + 1});
                    i = f + 1;
                    continue;
                }
            }
            const size_t f = std::min(s.find_first_of(" \t\r\n", i), s.size());
            r.push_back({s.substr(i, f - i), i, f});
            i = f;
        }
        return r;
    }

    std::vector<std::string> lista(const std::string& s)
    {
        std::vector<std::string> r;
        for (size_t i = 0; i <= s.size();)
        {
            const size_t f = std::min(s.find(',', i), s.size());
            if (const std::string t = aparar(s.substr(i, f - i)); !t.empty()) r.push_back(t);
            i = f + 1;
        }
        return r;
    }

    std::string tempo(int64_t s)
    {
        if (s < 1) s = 1;
        const auto n = [](int64_t v, const char* u) { return std::to_string(v) + u; };
        if (s < 60) return n(s, " s");
        const int64_t m = (s + 59) / 60; // para cima: "1 min" nunca vira "0 min" com o tempo ainda correndo
        if (m < 60) return n(m, " min");
        if (m < 1440) return n(m / 60, " h") + (m % 60 ? " " + n(m % 60, " min") : "");
        const int64_t h = (m + 59) / 60;
        return n(h / 24, h / 24 == 1 ? " dia" : " dias") + (h % 24 ? " " + n(h % 24, " h") : "");
    }
}

#include "texto.hpp"

#include <algorithm>
#include <set>
#include <utility>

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

    namespace
    {
        constexpr std::pair<const char*, int64_t> UNIDADES[] = {{"d", 86400}, {"h", 3600}, {"min", 60}, {"s", 1}};

        // Um número (até 9 algarismos) e as letras coladas nele, a partir de i
        std::pair<int64_t, std::string> parte(const std::string& s, size_t& i)
        {
            int64_t n = 0;
            for (const size_t a = i; i < s.size() && s[i] >= '0' && s[i] <= '9' && i - a < 9; ++i) n = n * 10 + (s[i] - '0');
            const size_t b = i;
            while (i < s.size() && s[i] >= 'a' && s[i] <= 'z') ++i;
            return {n, s.substr(b, i - b)};
        }
    }

    bool ler_tempo(const std::string& s, int64_t& total)
    {
        total = 0;
        if (s == "sempre") return true;
        size_t i = 0;
        for (const auto& [unidade, vale] : UNIDADES) // com um espaço só entre elas
        {
            size_t f = i;
            if (i >= s.size() || s[i] < '1' || s[i] > '9') break;
            const auto [n, u] = parte(s, f);
            if (u != unidade) continue;
            total += n * vale;
            if (f == s.size()) return total <= TEMPO_MAX;
            if (s[f] != ' ') break;
            i = f + 1;
        }
        return false;
    }

    std::string tempo_escrito(int64_t total)
    {
        std::string r;
        for (const auto& [u, vale] : UNIDADES)
            if (const int64_t n = total / vale; n > 0) r += (r.empty() ? "" : " ") + std::to_string(n) + u, total %= vale;
        return r.empty() ? "sempre" : r;
    }

    std::string tempo_certo(const std::string& escrito)
    {
        static const std::vector<std::pair<int64_t, std::set<std::string>>> NOMES = {
            {1, {"s", "seg", "segundo", "segundos"}}, {60, {"m", "min", "minuto", "minutos"}}, {3600, {"h", "hora", "horas"}},
            {86400, {"d", "dia", "dias"}}, {604800, {"semana", "semanas"}}, {2592000, {"mes", "meses"}}};
        const std::string s = simples(aparar(escrito));
        if (s == "sempre" || s == "sem espera") return "sempre";
        std::string junto; // "1 dia e 12 horas" vira "1dia12horas"
        for (size_t i = 0; i < s.size(); ++i)
        {
            if (s.compare(i, 3, " e ") == 0) i += 2;
            else if (s[i] != ' ') junto += s[i];
        }
        if (junto.empty()) return {};
        int64_t total = 0;
        for (size_t i = 0; i < junto.size();)
        {
            if (junto[i] < '0' || junto[i] > '9') return {};
            const auto [n, u] = parte(junto, i);
            const auto q = std::find_if(NOMES.begin(), NOMES.end(), [&, &u = u](const auto& x) { return x.second.count(u) > 0; });
            if (q == NOMES.end() || (total += n * q->first) > TEMPO_MAX) return {};
        }
        return tempo_escrito(total);
    }
}

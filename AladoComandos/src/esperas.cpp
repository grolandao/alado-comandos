#include "esperas.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>

#include <nlohmann/json.hpp>

namespace comandos
{
    using Json = nlohmann::json;
    namespace { constexpr int64_t GRAVAR_A_PARTIR_DE = 60; } // menos que isto acaba antes de o servidor voltar

    std::string Esperas::carregar(const std::string& arquivo)
    {
        arquivo_ = arquivo;
        std::ifstream f(arquivo);
        if (!f) return {};
        const Json j = Json::parse(f, nullptr, false);
        if (!j.is_object()) return "arquivo estragado; as esperas começam do zero";
        for (const auto& [k, v] : j.items())
            if (v.is_array() && v.size() == 2 && v[0].is_number_integer() && v[1].is_number_integer()) ate_[k] = {v[0], v[1]};
        return {};
    }

    int64_t Esperas::falta(const std::string& uid, const std::string& comando, int64_t espera, int64_t agora) const
    {
        const auto i = ate_.find(uid + " " + comando);
        if (i == ate_.end() || espera <= 0) return 0;
        // Vale a espera do config.json de agora. Relógio da máquina atrasado não pode prender ninguém além dela
        return std::clamp<int64_t>(i->second.usou + espera - agora, 0, espera);
    }

    bool Esperas::usou(const std::string& uid, const std::string& comando, int64_t espera, int64_t agora)
    {
        if (espera <= 0) return true;
        for (auto i = ate_.begin(); i != ate_.end();) i = i->second.usou + i->second.espera <= agora ? ate_.erase(i) : std::next(i);
        ate_[uid + " " + comando] = {agora, espera};
        return espera < GRAVAR_A_PARTIR_DE || gravar();
    }

    bool Esperas::gravar() const
    {
        if (arquivo_.empty()) return true;
        Json j = Json::object();
        for (const auto& [k, v] : ate_)
            if (v.espera >= GRAVAR_A_PARTIR_DE) j[k] = {v.usou, v.espera};
        const std::string novo = arquivo_ + ".novo";
        {
            std::ofstream f(novo, std::ios::trunc);
            f << j.dump(0) << "\n";
            f.flush();
            if (!f) return false;
        }
        return std::rename(novo.c_str(), arquivo_.c_str()) == 0; // troca de uma vez: nunca fica pela metade
    }
}

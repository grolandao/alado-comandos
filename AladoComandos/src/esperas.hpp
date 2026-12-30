// Quando cada jogador usou cada comando. Vai para um arquivo: um !diario não pode voltar porque o servidor reiniciou.
#pragma once

#include <cstdint>
#include <map>
#include <string>

namespace comandos
{
    class Esperas
    {
      public:
        // Vazio = certo, ou ainda não há arquivo; senão o motivo
        std::string carregar(const std::string& arquivo);
        // Segundos que faltam (0 = pode usar)
        int64_t falta(const std::string& uid, const std::string& comando, int64_t espera_s, int64_t agora_s) const;
        // Marca o uso. Espera longa vai para o disco na hora. false = não consegui gravar
        bool usou(const std::string& uid, const std::string& comando, int64_t espera_s, int64_t agora_s);
        size_t quantas() const { return ate_.size(); }

      private:
        bool gravar() const;
        struct Uso { int64_t usou = 0, espera = 0; };
        std::map<std::string, Uso> ate_; // "uid comando"
        std::string arquivo_;
    };
}

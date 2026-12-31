// Texto do chat: comparar sem ligar para maiúscula e acento, e separar as palavras que o jogador digitou.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace comandos
{
    // "Horário" -> "horario". Só as letras latinas com acento; o resto fica como está
    std::string simples(const std::string& utf8);
    std::string aparar(const std::string& s);
    // Quebras de linha e outros controles viram espaço (para o log)
    std::string uma_linha(const std::string& s);

    struct Palavra
    {
        std::string texto;   // sem as aspas
        size_t inicio = 0;   // onde começa no original, aspas inclusive
        size_t fim = 0;
    };
    // Aspas juntam: dar "Asa Branca" 10 -> [dar] [Asa Branca] [10]. Aspas que não fecham valem como texto comum
    std::vector<Palavra> separar(const std::string& s);
    std::vector<std::string> lista(const std::string& s); // "vip, admin" -> [vip] [admin]

    std::string tempo(int64_t segundos); // 45 s, 3 min, 2 h 10 min, 1 dia

    // --- O tempo nos arquivos: número colado na unidade, da maior para a menor ("30s", "24h", "7d", "1d 12h"), ou "sempre" ---

    constexpr int64_t TEMPO_MAX = 366 * 86400;
    bool ler_tempo(const std::string& s, int64_t& segundos); // false = outra grafia, ou passa de TEMPO_MAX
    std::string tempo_escrito(int64_t segundos);             // 129600 -> "1d 12h"; 0 -> "sempre"
    // Como se escreve: "7 dias" -> "7d". Vazio = não entendi
    std::string tempo_certo(const std::string& escrito);
}

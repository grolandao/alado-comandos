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
}

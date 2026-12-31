// O que é um comando, como ele sai do JSON e como o que o jogador digitou vira os dados de uma ação. Sem jogo: testado à parte.
#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace comandos
{
    using Json = nlohmann::json;

    struct Parametro
    {
        enum Tipo { texto, inteiro, numero, jogador } tipo = texto;
        std::string nome;
        bool opcional = false; // tem padrão
        bool resto = false;    // leva tudo até o fim da mensagem
        std::string padrao;
    };

    struct Passo
    {
        std::string acao;
        Json dados = Json::object();
        bool automatico = false; // "dados" não foi escrito: cada parâmetro do comando vai com o próprio nome
    };

    struct Comando
    {
        std::string nome, ajuda;
        std::vector<std::string> apelidos;
        std::vector<std::string> quem; // "todos", grupos ou uids
        std::vector<Parametro> parametros;
        std::vector<Passo> passos;
        std::optional<std::string> resposta; // sem ela, vale a da ação ou textos.certo
        std::optional<std::string> janela_titulo, janela_texto;
        int64_t espera_s = 0;
        bool escondido = false; // fora do !ajuda
        bool ativo = true;
        bool interno = false;     // !ajuda e !uid
        bool da_config = false;   // marcado antes de ler: só o arquivo do dono recebe aviso de chave antiga
        Json definicao;           // como veio, para reconhecer o mesmo pedido repetido
    };

    // Lê "nome:tipo=padrão" ou "nome..."; vazio = certo, senão o motivo
    std::string ler_parametro(const std::string& s, Parametro& p);
    // Nome de comando ou apelido, já em minúsculas e sem acento. Vazio = não serve
    std::string nome_certo(const std::string& s);
    // true = a entrada do config.json cria um comando; false = só ajusta um que já existe
    bool define(const Json& j);
    // Cria pelo JSON. Vazio = certo, senão o motivo. Opção desconhecida vira aviso
    std::string ler(const std::string& nome, const Json& j, Comando& c, std::vector<std::string>& avisos);
    // Só ajuda, apelidos, quem, espera, escondido e ativo. O que vem antes de um erro na espera fica valendo
    std::string ajustar(Comando& c, const Json& j, std::vector<std::string>& avisos);

    std::string uso(const Comando& c, const std::string& prefixo); // !dar <jogador> <item> [quantidade]

    // --- O que o jogador digitou --------------------------------------------------------------------------

    struct Digitado { std::string nome, resto; };
    // Vazio = não é comando: sem o prefixo, ou sem uma letra logo depois dele ("!!!" é só conversa)
    std::optional<Digitado> ler_chat(const std::string& texto, const std::string& prefixo);

    struct Pessoa { std::string uid, nome; };
    struct Contexto
    {
        Pessoa eu;
        std::map<std::string, Json> valores;       // parâmetro -> valor (jogador = uid)
        std::map<std::string, std::string> nomes;  // parâmetro do tipo jogador -> nome
        Json resposta;                             // os dados da última ação
    };
    struct Recusa
    {
        std::string texto;     // qual dos "textos" mostrar: uso, numero, ninguem, varios
        std::string parametro;
        std::string nomes;     // varios: quem são
    };
    // Preenche ctx.valores. online só é chamada se houver parâmetro do tipo jogador
    std::optional<Recusa> ler_argumentos(const Comando& c, const std::string& resto, const std::function<std::vector<Pessoa>()>& online, Contexto& ctx);

    // --- {marcadores} ---------------------------------------------------------------------------------------

    std::string como_texto(const Json& v);
    // Texto que é só um marcador mantém o tipo do valor: "{quantidade}" vira 10, e não "10"
    Json preencher(const Json& modelo, const Contexto& ctx);
    std::string preencher_texto(const std::string& modelo, const Contexto& ctx);
    // Para os "textos": troca {chave}; o que não conhece fica
    std::string trocar(const std::string& modelo, const std::map<std::string, std::string>& valores);
}

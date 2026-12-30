// As regras, sem core e sem jogo: texto, parâmetros, marcadores e esperas.
#include <cstdio>
#include <fstream>
#include <iostream>

#include "../AladoComandos/src/comando.hpp"
#include "../AladoComandos/src/esperas.hpp"
#include "../AladoComandos/src/texto.hpp"

using namespace comandos;
static int certas = 0, erradas = 0;
#define CONFERE(x) ((x) ? void(++certas) : void((++erradas, std::cout << "ERRO linha " << __LINE__ << ": " #x "\n")))
template <typename A, typename B>
void igual(const A& a, const B& b, int linha)
{
    if (a == b) ++certas;
    else ++erradas, std::cout << "ERRO linha " << linha << ": veio [" << a << "], era [" << b << "]\n";
}
#define IGUAL(a, b) igual(a, b, __LINE__)

static Comando fazer(const char* j, std::string* erro = nullptr, std::vector<std::string>* avisos = nullptr)
{
    Comando c;
    std::vector<std::string> a;
    const std::string e = ler("Teste", Json::parse(j), c, avisos ? *avisos : a);
    if (erro) *erro = e;
    else if (!e.empty()) ++erradas, std::cout << "ERRO: " << j << " -> " << e << "\n";
    return c;
}
static std::string erro_de(const char* j)
{
    std::string e;
    fazer(j, &e);
    return e;
}

int main()
{
    // --- texto ---
    IGUAL(simples("HORÁRIO Ação Cørvø Ñandú çÇ"), std::string("horario acao corvo nandu cc"));
    IGUAL(simples("日本 × ÷ 🦅"), std::string("日本 × ÷ 🦅"));
    IGUAL(simples("abc\xC3"), std::string("abc\xC3")); // UTF-8 cortado
    IGUAL(uma_linha("a\nb\tc"), std::string("a b c"));
    const auto p = separar("  \"Asa Branca\"  PalSphere 10 \"sem fim");
    IGUAL(p.size(), 5u);
    IGUAL(p[0].texto, std::string("Asa Branca"));
    IGUAL(p[2].texto, std::string("10"));
    IGUAL(p[3].texto, std::string("\"sem"));
    IGUAL(separar("\"\"")[0].texto, std::string(""));
    IGUAL(separar("   ").size(), 0u);
    IGUAL(lista(" vip, admin,,").size(), 2u);
    IGUAL(tempo(0), std::string("1 s"));
    IGUAL(tempo(59), std::string("59 s"));
    IGUAL(tempo(61), std::string("2 min"));
    IGUAL(tempo(3600), std::string("1 h"));
    IGUAL(tempo(7800), std::string("2 h 10 min"));
    IGUAL(tempo(86400), std::string("1 dia"));
    IGUAL(tempo(86400 * 2 + 3600), std::string("2 dias 1 h"));

    // --- o que é comando ---
    CONFERE(!ler_chat("oi", "!"));
    CONFERE(!ler_chat("!", "!"));
    CONFERE(!ler_chat("!!!", "!"));
    CONFERE(!ler_chat("! oi", "!"));
    CONFERE(!ler_chat("!2", "!"));
    CONFERE(!ler_chat("", "!"));
    CONFERE(!ler_chat("!" + std::string(2000, 'a'), "!"));
    IGUAL(ler_chat("  !HORÁRIO  agora mesmo ", "!")->nome, std::string("horario"));
    IGUAL(ler_chat("!dar  a  b ", "!")->resto, std::string("a  b"));
    IGUAL(ler_chat("##kit", "##")->nome, std::string("kit"));
    IGUAL(nome_certo("Mapa-Ação_2"), std::string("mapa-acao_2"));
    CONFERE(nome_certo("dois nomes").empty());
    CONFERE(nome_certo("2x").empty());
    CONFERE(nome_certo("").empty());

    // --- parâmetros ---
    Parametro a;
    CONFERE(ler_parametro("quantidade:inteiro=1", a).empty() && a.tipo == Parametro::inteiro && a.opcional && a.padrao == "1");
    a = {};
    CONFERE(ler_parametro("texto...", a).empty() && a.resto && a.nome == "texto" && !a.opcional);
    a = {};
    CONFERE(ler_parametro("nome...=", a).empty() && a.resto && a.opcional && a.padrao.empty());
    for (const char* ruim : {"", "Nome", "a b", "a:outro", "n:inteiro=x", "n:inteiro=", "n:inteiro...", "eu", "resposta", "j:jogador=fulano", "ação"})
    {
        a = {};
        if (ler_parametro(ruim, a).empty()) ++erradas, std::cout << "ERRO: aceitou o parâmetro [" << ruim << "]\n";
        else ++certas;
    }

    // --- definição ---
    const Comando dar = fazer(R"({"acao":"item.dar","quem":["VIP","admin"],"parametros":["jogador:jogador","item","quantidade:inteiro=1"],"resposta":"{resposta.entregue} {item} para {jogador.nome}"})");
    IGUAL(uso(dar, "!"), std::string("!teste <jogador> <item> [quantidade]"));
    IGUAL(dar.quem[0], std::string("vip"));
    IGUAL(dar.passos[0].dados.dump(), std::string(R"({"item":"{item}","jogador":"{jogador}","quantidade":"{quantidade}"})"));
    IGUAL(fazer(R"({"acao":"item.dar"})").quem[0], std::string("admin")); // esqueceu quem: não abre para todos
    IGUAL(fazer(R"({"resposta":"oi"})").quem[0], std::string("todos"));
    IGUAL(fazer(R"({"janela":"oi"})").janela_texto.value(), std::string("oi"));
    CONFERE(fazer(R"({"parametros":["a","quem:jogador"],"resposta":"x"})").parametros[1].resto);
    CONFERE(!define(Json::parse(R"({"quem":"todos","ativo":false})")));
    CONFERE(define(Json::parse(R"({"resposta":"x"})")));
    for (const char* ruim : {R"([])", R"({"acao":1})", R"({"acao":"a.b","acoes":[]})", R"({"acoes":[]})", R"({"acoes":[{"dados":{}}]})", R"({"dados":{}, "resposta":"x"})", R"({"acao":"a.b","dados":[]})",
                             R"({"acao":"a.b","dados":{"x":"{nada}"}})", R"({"acao":"a.b","dados":{"x":["{resposta}"]}})", R"({"resposta":"{resposta.x}"})", R"({"resposta":1})", R"({"janela":{"titulo":"x"}})",
                             R"({"parametros":["a","a"],"resposta":"x"})", R"({"parametros":["a=1","b"],"resposta":"x"})", R"({"parametros":["a...","b"],"resposta":"x"})", R"({"parametros":"a","resposta":"x"})",
                             R"({"parametros":["a"],"resposta":"{a.nome}"})", R"({"resposta":"x","espera_s":-1})", R"({"resposta":"x","espera_s":"1"})", R"({"resposta":"x","quem":[]})", R"({"resposta":"x","quem":3})",
                             R"({"resposta":"x","ativo":"sim"})"})
        if (erro_de(ruim).empty()) ++erradas, std::cout << "ERRO: aceitou " << ruim << "\n";
        else ++certas;
    std::vector<std::string> avisos;
    fazer(R"({"resposta":"x","quen":"admin","apelidos":["ok","não serve"]})", nullptr, &avisos);
    IGUAL(avisos.size(), 2u);
    CONFERE(erro_de(R"({"resposta":"um { solto e {isto não} também"})").empty());

    // --- argumentos ---
    const std::vector<Pessoa> gente = {{"A0000000000000000000000000000001", "Asa Branca [ADM]"}, {"A0000000000000000000000000000002", "Cørvø"}, {"A0000000000000000000000000000003", "Corvo Preto"}, {"A0000000000000000000000000000004", "Ana"}, {"A0000000000000000000000000000005", "Ana"}};
    int buscas = 0;
    const auto online = [&] { ++buscas; return gente; };
    const auto ler_a = [&](const Comando& c, const std::string& t, Contexto& x) {
        x = {};
        x.eu = {"E0000000000000000000000000000009", "Eu Mesmo"};
        const auto r = ler_argumentos(c, t, online, x);
        return r ? r->texto : std::string("certo");
    };
    Contexto x;
    IGUAL(ler_a(dar, "asa PalSphere 10", x), std::string("certo"));
    IGUAL(x.valores["jogador"].get<std::string>(), gente[0].uid);
    CONFERE(x.valores["quantidade"].is_number_integer() && x.valores["quantidade"] == 10);
    IGUAL(ler_a(dar, "\"asa branca [adm]\" PalSphere", x), std::string("certo"));
    CONFERE(x.valores["quantidade"] == 1);
    IGUAL(ler_a(dar, "corvo X", x), std::string("certo")); // o nome igual ganha de quem só contém
    IGUAL(x.nomes["jogador"], std::string("Cørvø"));
    IGUAL(ler_a(dar, "ana X", x), std::string("varios"));
    IGUAL(ler_a(dar, "zé X", x), std::string("ninguem"));
    IGUAL(ler_a(dar, "\"\" X", x), std::string("ninguem"));
    IGUAL(ler_a(dar, "a0000000000000000000000000000002 X", x), std::string("certo"));
    buscas = 0;
    IGUAL(ler_a(dar, "EU X", x), std::string("certo"));
    IGUAL(buscas, 0);
    IGUAL(x.valores["jogador"].get<std::string>(), x.eu.uid);
    IGUAL(ler_a(dar, "asa", x), std::string("uso"));
    IGUAL(ler_a(dar, "", x), std::string("uso"));
    IGUAL(ler_a(dar, "Asa Branca PalSphere 10", x), std::string("numero"));
    IGUAL(ler_a(dar, "asa PalSphere 10 20", x), std::string("uso"));
    for (const char* n : {"1.5", "abc", "10x", "99999999999999999999", "0x10", "--1", "+", ""})
        IGUAL(ler_a(dar, std::string("asa X \"") + n + "\"", x), std::string("numero"));
    IGUAL(ler_a(dar, "asa X -5", x), std::string("certo")); // quem recusa é a ação, pelo mínimo dela
    const Comando fala = fazer(R"({"parametros":["quem:jogador","texto..."],"resposta":"{texto}"})");
    IGUAL(ler_a(fala, "asa  oi,  \"tudo\" bem? ", x), std::string("certo"));
    IGUAL(x.valores["texto"].get<std::string>(), std::string("oi,  \"tudo\" bem?"));
    IGUAL(ler_a(fazer(R"({"parametros":["quem:jogador"],"resposta":"x"})"), "asa branca", x), std::string("certo"));
    IGUAL(ler_a(fazer(R"({"parametros":["n:numero"],"resposta":"x"})"), "1,5", x), std::string("certo"));
    CONFERE(x.valores["n"] == 1.5);
    for (const char* n : {"nan", "inf", "1e5", "1,2,3"}) IGUAL(ler_a(fazer(R"({"parametros":["n:numero"],"resposta":"x"})"), n, x), std::string("numero"));

    // --- marcadores ---
    x = {};
    x.eu = {"UID", "{item}"}; // nome com chaves não vira marcador
    x.valores = {{"item", "{eu}"}, {"n", 10}};
    x.nomes = {{"j", "Fulano"}};
    x.resposta = Json::parse(R"({"pals":[{"nome":"Lamball","nivel":3},{"nome":"Cattiva"}],"certo":true,"n":2.5,"d":4.0,"nada":null})");
    IGUAL(preencher_texto("{eu.nome} {item} {n} {j.nome}", x), std::string("{item} {eu} 10 Fulano"));
    IGUAL(preencher_texto("{resposta.pals} {resposta.pals[].nome} {resposta.pals.1.nome} {resposta.pals.9.nome}|{resposta.nada}|{resposta.x.y}", x), std::string("2 Lamball, Cattiva Cattiva ||"));
    IGUAL(preencher_texto("{resposta.certo} {resposta.n} {resposta.d}", x), std::string("sim 2,50 4"));
    IGUAL(preencher(Json::parse(R"({"a":"{n}","b":"{n} x","c":[{"d":"{resposta.pals.0.nivel}"}],"e":5,"f":"{resposta.nada}"})"), x).dump(), std::string(R"({"a":10,"b":"10 x","c":[{"d":3}],"e":5,"f":null})"));
    IGUAL(trocar("{a} {b} {", {{"a", "{b}"}}), std::string("{b} {b} {"));
    x.resposta = Json::parse(R"([{"nome":"A"},{"nome":"B"}])");
    IGUAL(preencher_texto("{resposta}: {resposta[].nome}", x), std::string("2: A, B"));

    // --- esperas ---
    const std::string arq = "/tmp/esperas-teste.json";
    std::remove(arq.c_str());
    {
        Esperas e;
        CONFERE(e.carregar(arq).empty());
        CONFERE(e.falta("U", "kit", 3600, 1000) == 0);
        CONFERE(e.usou("U", "kit", 3600, 1000));
        CONFERE(e.usou("U", "curto", 10, 1000));
        IGUAL(e.falta("U", "kit", 3600, 1000), 3600);
        IGUAL(e.falta("U", "kit", 3600, 4599), 1);
        IGUAL(e.falta("U", "kit", 3600, 4600), 0);
        IGUAL(e.falta("OUTRO", "kit", 3600, 1000), 0);
        IGUAL(e.falta("U", "kit", 3600, -90000), 3600); // relógio voltou: nunca passa da espera
        IGUAL(e.falta("U", "kit", 60, 1100), 0);        // diminuiu no config.json
        IGUAL(e.falta("U", "kit", 0, 1000), 0);
    }
    {
        Esperas e; // reiniciou
        CONFERE(e.carregar(arq).empty());
        IGUAL(e.falta("U", "kit", 3600, 2000), 2600);
        IGUAL(e.falta("U", "curto", 10, 1001), 0); // curta não vai para o disco
        e.usou("V", "kit", 3600, 99999);
        IGUAL(e.quantas(), 1u); // as vencidas saem
    }
    std::ofstream(arq) << "{estragado";
    Esperas e;
    CONFERE(!e.carregar(arq).empty());
    CONFERE(e.usou("U", "kit", 3600, 1));
    CONFERE(e.carregar("/pasta/que/nao/existe.json").empty() && !e.usou("U", "kit", 3600, 1));

    std::cout << "puro: " << certas << " conferências, " << erradas << " erros\n";
    return erradas ? 1 : 0;
}

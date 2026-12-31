// As regras, sem core e sem jogo: texto, parâmetros, marcadores e esperas.
#include <cstdio>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>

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

static std::string conteudo(const std::string& arquivo)
{
    std::ifstream f(arquivo);
    std::stringstream s;
    s << f.rdbuf();
    if (s.str().empty()) ++erradas, std::cout << "ERRO: não li " << arquivo << "\n";
    return s.str();
}

int main(int, char** v)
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

    // --- o tempo nos arquivos ---
    int64_t s = 0;
    const auto segundos = [&](const char* t) { return ler_tempo(t, s) ? s : -99; };
    IGUAL(segundos("30s"), 30);
    IGUAL(segundos("10min"), 600);
    IGUAL(segundos("90min"), 5400);
    IGUAL(segundos("24h"), 86400);
    IGUAL(segundos("7d"), 604800);
    IGUAL(segundos("366d"), TEMPO_MAX);
    IGUAL(segundos("1d 12h"), 129600);
    IGUAL(segundos("1d 1h 1min 1s"), 90061);
    IGUAL(segundos("sempre"), 0);
    for (const char* ruim : {"", " ", "30", "0", "0s", "030s", "-5s", "+5s", "1.5h", "1,5h", "30 s", " 30s", "30s ", "30S", "24H", "1m", "7 dias", "1dia", "12h 1d", "1d  12h", "1d12h", "1h 1h", "1d ", "uma_vez", "uma vez", "nunca", "367d", "9999999999s", "99999999999999999999d", "s", "d"})
        IGUAL(segundos(ruim), -99);
    for (const auto& [errado, certo] : std::initializer_list<std::pair<const char*, const char*>>{
             {"7 dias", "7d"}, {"30 s", "30s"}, {"30S", "30s"}, {"24 horas", "1d"}, {"1 dia e 12 horas", "1d 12h"}, {"12h 1d", "1d 12h"}, {"1d12h", "1d 12h"}, {"90m", "1h 30min"}, {"2 semanas", "14d"}, {"1 mês", "30d"},
             {"Sempre", "sempre"}, {"sem espera", "sempre"}, {"0s", "sempre"}, {"", ""}, {"30", ""}, {"uma_vez", ""}, {"1.5h", ""}, {"-5s", ""}, {"horas", ""}, {"400 dias", ""}, {"99999999999999999999d", ""}, {"todo dia", ""}})
    {
        IGUAL(tempo_certo(errado), std::string(certo));
        if (*certo) CONFERE(segundos(certo) != -99); // o que ele manda copiar sempre vale
    }
    for (const int64_t n : {int64_t(1), int64_t(59), int64_t(61), int64_t(3600), int64_t(86400), int64_t(90061), TEMPO_MAX, int64_t(0)}) IGUAL(segundos(tempo_escrito(n).c_str()), n);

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

    // --- a espera de um comando: a chave nova, a da 1.0.0 e as duas ---
    const auto le = [&](const char* j, bool no_arquivo) { // erro, ou os segundos e os avisos
        Comando c;
        c.da_config = no_arquivo;
        std::vector<std::string> a;
        if (const std::string e = ler("x", Json::parse(j), c, a); !e.empty()) return e;
        std::string r = std::to_string(c.espera_s);
        for (const auto& t : a) r += "|" + t;
        return r;
    };
    const std::string JUNTAS = "|\"espera\" e \"espera_s\" juntas: vale \"espera\": \"1h\"; apague a \"espera_s\"", SERVEM = " não serve; use \"30s\", \"10min\", \"24h\", \"7d\", \"1d 12h\" (até \"366d\") ou \"sempre\"";
    for (const bool no_arquivo : {true, false})
    {
        IGUAL(le(R"({"resposta":"x"})", no_arquivo), std::string("0"));
        IGUAL(le(R"({"resposta":"x","espera":"30s"})", no_arquivo), std::string("30"));
        IGUAL(le(R"({"resposta":"x","espera":"sempre"})", no_arquivo), std::string("0"));
        IGUAL(le(R"({"resposta":"x","espera":"1h","espera_s":5})", no_arquivo), "3600" + JUNTAS);
        IGUAL(le(R"({"resposta":"x","espera":"1h","espera_s":"errada"})", no_arquivo), "3600" + JUNTAS);
        IGUAL(le(R"({"resposta":"x","espera":"7 dias"})", no_arquivo), std::string("\"espera\": \"7 dias\" se escreve \"7d\""));
        IGUAL(le(R"({"resposta":"x","espera":"7 dias","espera_s":5})", no_arquivo), std::string("\"espera\": \"7 dias\" se escreve \"7d\""));
        IGUAL(le(R"({"resposta":"x","espera":86400})", no_arquivo), std::string("\"espera\": 86400 está sem a unidade; em segundos, se escreve \"1d\""));
        IGUAL(le(R"({"resposta":"x","espera":"30"})", no_arquivo), std::string("\"espera\": \"30\" está sem a unidade; em segundos, se escreve \"30s\""));
        for (const char* ruim : {"\"uma_vez\"", "\"400d\"", "\"\"", "1.5", "-1", "true", "null", "[\"1h\"]", "99999999999"})
            IGUAL(le((R"({"resposta":"x","espera":)" + std::string(ruim) + "}").c_str(), no_arquivo), "\"espera\": " + std::string(ruim) + SERVEM);
    }
    IGUAL(le(R"({"resposta":"x","espera_s":86400})", true), std::string("86400|\"espera_s\": 86400 ainda vale, mas agora se escreve \"espera\": \"1d\""));
    IGUAL(le(R"({"resposta":"x","espera_s":5400})", true), std::string("5400|\"espera_s\": 5400 ainda vale, mas agora se escreve \"espera\": \"1h 30min\""));
    IGUAL(le(R"({"resposta":"x","espera_s":0})", true), std::string("0|\"espera_s\": 0 ainda vale, mas agora se escreve \"espera\": \"sempre\""));
    IGUAL(le(R"({"resposta":"x","espera_s":86400})", false), std::string("86400")); // de outro módulo: sem aviso
    CONFERE(le(R"({"resposta":"x","espera_s":31622401})", true).find("de 0 a 31622400") != std::string::npos);
    {
        Comando de_outro = fazer(R"({"resposta":"x","espera_s":60})");
        std::vector<std::string> a;
        CONFERE(!ajustar(de_outro, Json::parse(R"({"quem":"vip","espera":"7 dias"})"), a).empty());
        CONFERE(de_outro.quem[0] == "vip" && de_outro.espera_s == 60); // a espera errada não abre o comando para todos
        CONFERE(ajustar(de_outro, Json::parse(R"({"espera":"sempre"})"), a).empty() && a.empty() && de_outro.espera_s == 0);
        CONFERE(ajustar(de_outro, Json::parse(R"({"espera_s":30})"), a).empty() && a.size() == 1 && de_outro.espera_s == 30);
    }

    // --- os comandos escritos no config.json (os comentados também), no README, nos guias e nos exemplos ---
    const std::string repo = v[1];
    int escritos = 0;
    const auto conferir_comandos = [&](const std::string& onde, const Json& comandos) {
        for (const auto& [n, j] : comandos.items())
        {
            if (n == "grupos" || n == "comandos" || !j.is_object()) continue;
            Comando c;
            c.da_config = true;
            std::vector<std::string> a;
            const std::string e = define(j) ? ler(n, j, c, a) : ajustar(c, j, a);
            if (e.empty() && a.empty()) ++certas, ++escritos;
            else ++erradas, std::cout << "ERRO: " << onde << ", " << n << ": " << e << (a.empty() ? "" : a[0]) << "\n";
        }
    };
    const std::string fabrica = conteudo(repo + "/AladoComandos/config.json");
    conferir_comandos("config.json", Json::parse(fabrica, nullptr, true, true)["comandos"]);
    const Json sem_comentario = Json::parse(std::regex_replace(fabrica, std::regex("\n    // *(?=[\"{])"), "\n"), nullptr, true, true)["comandos"];
    CONFERE(sem_comentario.contains("discord") && sem_comentario.contains("regras") && sem_comentario["diario"]["espera"] == "24h");
    conferir_comandos("config.json sem o //", sem_comentario);
    int blocos = 0;
    for (const char* arquivo : {"/README.md", "/docs/configuracao.md", "/docs/modulos.md"})
    {
        const std::string t = conteudo(repo + arquivo);
        for (size_t i = 0; (i = t.find("```json\n", i)) != std::string::npos; ++blocos)
        {
            const size_t a = i + 8, f = t.find("```", a);
            const std::string b = aparar(t.substr(a, f - a));
            const Json j = Json::parse(b[0] == '{' ? b : "{" + b + "}", nullptr, false, true);
            if (j.is_discarded()) ++erradas, std::cout << "ERRO: " << arquivo << ": JSON errado: " << b << "\n";
            else conferir_comandos(arquivo, j);
            i = f + 3;
        }
    }
    IGUAL(blocos, 8);
    CONFERE(escritos >= 25);
    for (const char* arquivo : {"/docs/modulos.md", "/exemplos/AladoSaudacao/src/main.cpp", "/exemplos/OlaComando/Scripts/main.lua"})
    {
        const std::string t = conteudo(repo + arquivo);
        std::smatch m;
        CONFERE(std::regex_search(t, m, std::regex("(\"espera\", |espera = )\"([^\"]+)\"")) && segundos(m[2].str().c_str()) > 0);
    }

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

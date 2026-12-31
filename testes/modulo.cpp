// Carrega o modulo.so compilado num core de mentira e digita no chat. O registro de ações é o de verdade, do alado-core: os
// parâmetros são conferidos como no servidor. O jogo em si (dar o item, teleportar) é que é falso.
#include <chrono>
#include <cstdarg>
#include <cstring>
#include <deque>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>

#include <dlfcn.h>
#include <sys/stat.h>

#include "alado/alado.h"
#include "puro/acoes.hpp"

using alado::Json;
static int certas = 0, erradas = 0;
#define CONFERE(x) ((x) ? void(++certas) : void((++erradas, std::cout << "ERRO linha " << __LINE__ << ": " #x "\n")))
template <typename A, typename B>
void igual(const A& a, const B& b, int linha)
{
    if (a == b) ++certas;
    else ++erradas, std::cout << "ERRO linha " << linha << ": veio [" << a << "], era [" << b << "]\n";
}
#define IGUAL(a, b) igual(std::string(a), std::string(b), __LINE__)

struct AladoModulo { std::string config, pasta; };

static const std::string ADM = "A0000000000000000000000000000001", ANA = "B0000000000000000000000000000002", BIA = "C0000000000000000000000000000003";

struct Mundo
{
    AladoModulo m;
    alado::Acoes acoes;
    std::vector<std::pair<int, std::string>> log;
    std::vector<std::pair<std::string, Json>> registros, eventos;
    std::vector<std::pair<std::string, std::string>> avisos, janelas; // uid, texto
    std::vector<std::pair<std::string, Json>> feitas;                 // ação, dados
    std::vector<std::pair<AladoTempoFn, void*>> tarefas;
    std::vector<std::tuple<std::string, AladoEventoFn, void*>> ouvintes;
    AladoGanchoFn chat = nullptr;
    void* chat_meu = nullptr;
    int ordem = 0;
    std::map<std::string, std::string> online = {{ADM, "Asa Branca [ADM]"}, {ANA, "Ana"}, {BIA, "Bia Lima"}};
    bool inventario_cheio = false;
    int falhar_na = -1; // a enésima item.dar falha
    int dadas = 0;
};
static Mundo* w = nullptr;

static int32_t chamar(const std::string& nome, const Json& d, Json* corpo = nullptr)
{
    const alado::Resposta r = w->acoes.executar(nome, d, {alado::Origem::modulo, "comandos", {}}, 0);
    if (corpo) *corpo = r.corpo;
    return r.codigo;
}

struct Digitou { std::string uid, texto; };

static const AladoApi API = {
    ALADO_CONTRATO, sizeof(AladoApi),
    [](AladoModulo*, int32_t n, const char* t) { w->log.push_back({n, t}); },
    [](AladoModulo*, const char* tipo, const char* d) -> int32_t { w->registros.push_back({tipo, Json::parse(d)}); return 1; },
    [](AladoModulo* m) -> const char* { return m->config.c_str(); },
    [](AladoModulo* m) -> const char* { return m->pasta.c_str(); },
    [](AladoModulo*, const char* nome, const char* def, AladoAcaoFn f, void* meu) -> int32_t {
        const std::string e = w->acoes.criar(nome, "comandos", def, true, [f, meu](const Json& d, const alado::Origem&) {
            alado::Resposta r;
            f(d.dump().c_str(), "", [](void* p, int32_t c, const char* j) { static_cast<alado::Resposta*>(p)->codigo = c, static_cast<alado::Resposta*>(p)->corpo = Json::parse(j); }, &r, meu);
            return r;
        });
        if (!e.empty()) std::cout << "ação recusada: " << e << "\n";
        return e.empty();
    },
    [](AladoModulo*, const char* nome, const char* d, AladoDevolver receber, void* para) -> int32_t {
        Json c;
        const int32_t r = chamar(nome, Json::parse(d), &c);
        if (receber) receber(para, r, c.dump().c_str());
        return r;
    },
    [](AladoModulo*, const char* n, AladoEventoFn f, void* meu) -> int32_t { w->ouvintes.push_back({n, f, meu}); return 1; },
    [](AladoModulo*, const char* n, const char* d) -> int32_t { w->eventos.push_back({n, Json::parse(d)}); return 1; },
    [](AladoModulo*, const char*, uint32_t, const void*) -> int32_t { return 1; },
    [](AladoModulo*, const char*, uint32_t) -> const void* { return nullptr; },
    [](AladoModulo*, uint32_t, AladoTempoFn, void*) -> int32_t { return 1; },
    [](AladoModulo*, uint32_t, AladoTempoFn f, void* meu) -> int32_t { w->tarefas.push_back({f, meu}); return 1; },
    [](AladoModulo*, int32_t) {},
    [](AladoModulo*, const char* f, int32_t fase, int32_t ordem, AladoGanchoFn g, void* meu) -> int32_t {
        if (std::string(f) != "/Script/Pal.PalPlayerController:EnterChat_Receive" || fase != ALADO_PERMISSAO) return 0;
        w->chat = g, w->chat_meu = meu, w->ordem = ordem;
        return 1;
    },
    [](const AladoChamada*, const char*, int32_t*) -> void* { return nullptr; },
    [](const AladoChamada* c, const char* nome, char* destino, int32_t cabe) -> int32_t {
        if (std::string(nome) != "Message") return -1;
        const std::string& t = static_cast<Digitou*>(c->parametros)->texto;
        if (destino && cabe > 0) std::snprintf(destino, static_cast<size_t>(cabe), "%s", t.c_str());
        return static_cast<int32_t>(t.size());
    },
    [](void* o, char d[33]) -> int32_t { std::snprintf(d, 33, "%s", static_cast<Digitou*>(o)->uid.c_str()); return d[0] != 0; },
    [](const char*, int32_t) -> void* { return nullptr; },
};

static void acoes_do_core()
{
    using alado::Origem;
    using alado::Resposta;
    auto& a = w->acoes;
    a.tipo("jogador", [](Json& v, Resposta& r) {
        if (v.is_string() && w->online.count(v)) return true;
        r = Resposta::falha(409, "jogador_offline", "o jogador não está no servidor");
        return false;
    });
    a.tipo("item", [](Json& v, Resposta& r) {
        if (v == "PalSphere" || v == "Baked_Berries") return true;
        r = Resposta::falha(404, "item_desconhecido", "não existe o item");
        return false;
    });
    const auto criar = [&](const char* n, const char* def, std::function<Resposta(const Json&)> f) {
        const std::string e = a.criar(n, "core", def, true, [n = std::string(n), f](const Json& d, const Origem&) { w->feitas.push_back({n, d}); return f(d); });
        if (!e.empty()) ++erradas, std::cout << "ERRO: " << e << "\n";
    };
    const auto certo = [](const Json&) { return Resposta::certo(Json::object()); };
    criar("jogador.listar", R"({"leitura":true})", [](const Json&) {
        Json l = Json::array();
        for (const auto& [u, n] : w->online) l.push_back({{"uid", u}, {"nome", n}});
        return Resposta::certo(l);
    });
    criar("jogador.ver", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json& d) { return Resposta::certo({{"uid", d["jogador"]}, {"nome", w->online[d["jogador"]]}}); });
    criar("mundo.horario", R"({"leitura":true})", [](const Json&) { return Resposta::certo({{"dia", 7}, {"hora", 13}, {"minuto", 5}, {"noite", false}}); });
    criar("item.dar", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"item":{"tipo":"item","obrigatorio":true},"quantidade":{"tipo":"inteiro","min":1,"max":9999,"padrao":1},"avisar":{"tipo":"booleano","padrao":true}}})", [](const Json& d) {
        if (w->inventario_cheio || w->dadas++ == w->falhar_na) return Resposta::falha(422, "sem_efeito", "o inventário pode estar cheio");
        return Resposta::certo({{"entregue", d["quantidade"]}});
    });
    criar("jogador.teleportar", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"ate":{"tipo":"jogador"},"x":{"tipo":"numero"}}})", certo);
    criar("mensagem.anunciar", R"({"parametros":{"texto":{"tipo":"texto","obrigatorio":true},"onde":{"tipo":"texto","padrao":"tela"}}})", certo);
    criar("mundo.mudar_horario", R"({"parametros":{"hora":{"tipo":"inteiro","min":0,"max":23,"obrigatorio":true}}})", certo);
    criar("teste.quebra", R"({})", [](const Json&) -> Resposta { return Resposta::falha(500, "erro_interno", "segredo interno"); });
    criar("teste.saldo", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json&) { return Resposta::certo({{"mensagem", "Você tem 5 moedas"}}); });
    a.criar("mensagem.avisar", "core", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"texto":{"tipo":"texto","min":1,"obrigatorio":true}}})", true, [](const Json& d, const Origem&) { w->avisos.push_back({d["jogador"], d["texto"]}); return Resposta::certo(); });
    a.criar("mensagem.janela", "core", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"texto":{"tipo":"texto","obrigatorio":true},"titulo":{"tipo":"texto","padrao":""}}})", true, [](const Json& d, const Origem&) {
        w->janelas.push_back({d["jogador"], d["titulo"].get<std::string>() + "|" + d["texto"].get<std::string>()});
        return Resposta::certo();
    });
}

static AladoIniciarFn iniciar_modulo = nullptr;
static std::string PASTA;

static void evento(const std::string& n, const Json& d)
{
    for (const auto& [nome, f, meu] : w->ouvintes)
        if (nome == n) f(n.c_str(), d.dump().c_str(), meu);
}
static void rodar_tarefas()
{
    auto t = std::move(w->tarefas);
    w->tarefas.clear();
    for (const auto& [f, meu] : t) f(meu);
}

// Digita e devolve o que apareceu para o jogador. "(chat)" = a mensagem foi para o chat normal
static std::string digita(const std::string& uid, const std::string& texto)
{
    w->avisos.clear(), w->janelas.clear(), w->feitas.clear(), w->registros.clear(), w->eventos.clear();
    Digitou d{uid, texto};
    AladoChamada c{&d, &d, nullptr, 0};
    w->chat(&c, w->chat_meu);
    if (!c.cancelada) return "(chat)";
    rodar_tarefas();
    std::string r;
    for (const auto& [u, t] : w->janelas) r += "[" + t + "]";
    for (const auto& [u, t] : w->avisos) r += u == uid ? t : "(outro) " + t;
    return r;
}
static bool no_log(const std::string& t)
{
    for (const auto& [n, x] : w->log) if (x.find(t) != std::string::npos) return true;
    return false;
}
static bool fez(const std::string& acao, const std::string& dados = "")
{
    for (const auto& [n, d] : w->feitas) if (n == acao && (dados.empty() || Json::parse(dados) == d)) return true;
    return false;
}

// O módulo é um só por processo ("static m"): cada mundo carrega uma cópia do .so
static bool ligar(Json config, const std::string& so, const std::function<void()>& antes_de_pronto = {})
{
    static int n = 0;
    delete w;
    w = new Mundo;
    acoes_do_core();
    w->m = {config.dump(), PASTA};
    const std::string copia = "/tmp/modulo-" + std::to_string(++n) + ".so";
    std::ofstream(copia, std::ios::binary) << std::ifstream(so, std::ios::binary).rdbuf();
    void* l = dlopen(copia.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!l) return std::cout << dlerror() << "\n", false;
    iniciar_modulo = reinterpret_cast<AladoIniciarFn>(dlsym(l, "alado_modulo_iniciar"));
    if (iniciar_modulo(&API, &w->m) != 1) return false;
    if (antes_de_pronto) antes_de_pronto();
    evento("core.pronto", {{"versao", "1.0.0"}});
    return true;
}

int main(int, char** v)
{
    const std::string so = v[1];
    std::ifstream f(v[2]);
    const Json fabrica = Json::parse(f, nullptr, true, true);
    PASTA = "/tmp/pasta";
    mkdir(PASTA.c_str(), 0755);

    // --- 1. Configuração de fábrica, com um admin ---
    Json cfg = fabrica;
    cfg["grupos"]["admin"] = {ADM};
    cfg["intervalo_ms"] = 0;
    CONFERE(ligar(cfg, so));
    CONFERE(w->ordem == 100);
    for (const auto& [n, t] : w->log) if (n <= ALADO_AVISO) ++erradas, std::cout << "ERRO: aviso na configuração de fábrica: " << t << "\n";
    CONFERE(no_log("8 comandos prontos"));
    CONFERE(!fez("item.dar") && !fez("jogador.teleportar") && !fez("mensagem.anunciar")); // conferir a ação não pode rodar a ação
    IGUAL(digita(ANA, "oi gente"), "(chat)");
    IGUAL(digita(ANA, "!!!"), "(chat)");
    IGUAL(digita(ANA, "!uid"), "Seu uid: " + ANA);
    IGUAL(digita(ANA, "!UID"), "Seu uid: " + ANA);
    IGUAL(digita(ANA, "!nada"), "Esse comando não existe. Veja !ajuda");
    IGUAL(digita(ANA, "!online"), "3 no servidor: Asa Branca [ADM], Ana, Bia Lima");
    IGUAL(digita(ANA, "!hora"), "Dia 7, 13 h");
    CONFERE(w->registros.size() == 1 && w->registros[0].first == "comandos" && w->registros[0].second["nome"] == "Ana" && w->registros[0].second["resultado"] == "certo");
    CONFERE(w->eventos.size() == 1 && w->eventos[0].first == "comandos.usado" && w->eventos[0].second["comando"] == "hora" && w->eventos[0].second["certo"] == true);
    IGUAL(digita(ANA, "!dar ana PalSphere 99"), "Você não pode usar este comando.");
    CONFERE(!fez("item.dar"));
    CONFERE(w->registros.size() == 1 && w->registros[0].second["resultado"] == "sem_permissao");
    IGUAL(digita(ADM, "!dar bia PalSphere 10"), "10 PalSphere para Bia Lima");
    CONFERE(fez("item.dar", R"({"jogador":")" + BIA + R"(","item":"PalSphere","quantidade":10,"avisar":true})"));
    IGUAL(digita(ADM, "!dar \"bia lima\" PalSphere"), "1 PalSphere para Bia Lima");
    IGUAL(digita(ADM, "!dar bia Inventado"), "Não deu: não existe o item.");
    IGUAL(digita(ADM, "!dar bia PalSphere -5"), "Não deu: quantidade: o mínimo é 1.");
    IGUAL(digita(ADM, "!dar bia PalSphere muitas"), "quantidade tem de ser um número. Use: !dar <jogador> <item> [quantidade]");
    IGUAL(digita(ADM, "!dar"), "Use: !dar <jogador> <item> [quantidade]");
    IGUAL(digita(ADM, "!dar zeca PalSphere"), "Não achei esse jogador no servidor.");
    IGUAL(digita(ADM, "!dar a PalSphere"), "Mais de um jogador: Asa Branca [ADM], Ana, Bia Lima. Escreva o nome inteiro.");
    IGUAL(digita(ADM, "!ir bia lima"), "Feito.");
    CONFERE(fez("jogador.teleportar", R"({"jogador":")" + ADM + R"(","ate":")" + BIA + "\"}"));
    IGUAL(digita(ADM, "!trazer ana"), "Feito.");
    CONFERE(fez("jogador.teleportar", R"({"jogador":")" + ANA + R"(","ate":")" + ADM + "\"}"));
    IGUAL(digita(ADM, "!anunciar Evento às 20h, na \"arena\"!"), "Feito.");
    CONFERE(fez("mensagem.anunciar", R"({"texto":"Evento às 20h, na \"arena\"!","onde":"tela"})"));
    const std::string ajuda = digita(ANA, "!ajuda");
    CONFERE(ajuda.find("!hora: que horas") != std::string::npos && ajuda.find("!dar") == std::string::npos && ajuda.find("Sobre um comando: !ajuda nome") != std::string::npos);
    CONFERE(digita(ADM, "!comandos").find("!dar <jogador> <item> [quantidade]: dá um item") != std::string::npos);
    IGUAL(digita(ANA, "!ajuda dar"), "Esse comando não existe. Veja !ajuda"); // não conta que existe
    CONFERE(digita(ADM, "!ajuda !dar").find("[!dar|!dar <jogador>") == 0);
    Json c;
    CONFERE(chamar("comandos.grupos", {{"jogador", ADM}}, &c) == 200 && c["dados"]["grupos"] == Json({"admin"}));
    CONFERE(chamar("comandos.listar", Json::object(), &c) == 200 && c["dados"].size() == 8);
    CONFERE(!w->acoes.achar("comandos.criar")->api && w->acoes.achar("comandos.listar")->api);
    w->online.erase(ANA); // saiu entre digitar e rodar
    IGUAL(digita(ANA, "!hora"), "");

    // --- 2. Comandos do dono, espera, apelido, falhas ---
    cfg = Json::parse(R"({"grupos":{"admin":[")" + ADM + R"("],"VIP":[")" + "c0000000-0000-0000-0000-000000000003" + R"("]},"intervalo_ms":0,"prefixo":"!","comandos":{
        "Kit":{"quem":"todos","espera_s":3600,"apelidos":["presente"],"resposta":"Kit entregue!","acoes":[{"acao":"item.dar","dados":{"item":"PalSphere","quantidade":10}},{"acao":"item.dar","dados":{"item":"Baked_Berries"}}]},
        "festa":{"quem":"vip","acao":"mundo.mudar_horario","dados":{"hora":0}},
        "saldo":{"quem":"todos","acao":"teste.saldo"},
        "quebra":{"quem":"todos","acao":"teste.quebra","espera_s":100},
        "regras":{"janela":{"titulo":"Regras","texto":"Oi {eu.nome}"}},
        "perigo":{"acao":"item.dar","dados":{"item":"PalSphere"}},
        "sumida":{"quem":"todos","acao":"nao.existe"},
        "torta":{"quem":"todos","acao":"item.dar","dados":{"itens":"PalSphere"}},
        "errada":{"acao":"item.dar","dados":{"item":"{nada}"}},
        "velho":{"ativo":false,"resposta":"x"},
        "loja":{"quem":"vip","espera_s":0,"ajuda":"minha ajuda"},
        "ninguemcria":{"ativo":false},
        "ajuda":{"apelidos":["presente"]}},"textos":{"certo":"","inventado":"x"}})");
    std::remove((PASTA + "/esperas.json").c_str());
    const auto loja = [] {
        Json r;
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"loja","quem":"todos","acao":"teste.saldo"})"), &r) == 200 && r["dados"]["uso"] == "!loja");
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"loja","quem":"todos","acao":"teste.saldo"})")) == 200); // o mesmo de novo
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"loja","acao":"mundo.horario"})")) == 409);
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"regras","resposta":"x"})")) == 409);
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"uid","resposta":"x"})")) == 409);
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"a b","resposta":"x"})")) == 400);
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"dança","quem":"todos","parametros":["estilo=livre"]})")) == 200); // só evento
    };
    CONFERE(ligar(cfg, so, loja));
    for (const char* t : {"!perigo: sem \"quem\"", "!sumida ficou de fora: a ação nao.existe não existe", "!torta ficou de fora: a ação item.dar não tem o parâmetro itens", "!errada ficou de fora", "!ninguemcria: o config.json só ajusta", "textos.inventado", "o apelido presente já é de !kit"})
        if (!no_log(t)) ++erradas, std::cout << "ERRO: faltou no log: " << t << "\n"; else ++certas;
    CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"tarde","acao":"nao.existe"})")) == 400);
    IGUAL(digita(ANA, "!sumida"), "Esse comando não existe. Veja !ajuda");
    IGUAL(digita(ANA, "!velho"), "Esse comando não existe. Veja !ajuda");
    IGUAL(digita(ANA, "!perigo"), "Você não pode usar este comando.");
    w->inventario_cheio = true;
    IGUAL(digita(ANA, "!kit"), "Não deu: o inventário pode estar cheio.");
    CONFERE(w->eventos.size() == 1 && w->eventos[0].second["certo"] == false && w->registros[0].second["acao"] == "item.dar");
    w->inventario_cheio = false; // nada saiu: a espera não contou
    IGUAL(digita(ANA, "!presente"), "Kit entregue!");
    CONFERE(w->feitas.size() >= 2 && fez("item.dar", R"({"jogador":")" + ANA + R"(","item":"PalSphere","quantidade":10,"avisar":true})")); // jogador entrou sozinho
    IGUAL(digita(ANA, "!KIT"), "Espere 1 h para usar !kit de novo.");
    CONFERE(!fez("item.dar"));
    w->falhar_na = w->dadas + 1; // a primeira entrega, a segunda falha
    IGUAL(digita(BIA, "!kit"), "Não deu: o inventário pode estar cheio.");
    IGUAL(digita(BIA, "!kit"), "Espere 1 h para usar !kit de novo."); // já recebeu parte
    IGUAL(digita(ADM, "!kit"), "Kit entregue!");
    IGUAL(digita(ADM, "!kit"), "Kit entregue!"); // admin não espera
    IGUAL(digita(ANA, "!festa"), "Você não pode usar este comando.");
    IGUAL(digita(BIA, "!festa"), ""); // "certo" vazio = calado
    CONFERE(fez("mundo.mudar_horario", R"({"hora":0})"));
    IGUAL(digita(ANA, "!saldo"), "Você tem 5 moedas");
    IGUAL(digita(ANA, "!quebra"), "Este comando está com problema. Avise a administração.");
    IGUAL(digita(ANA, "!quebra"), "Este comando está com problema. Avise a administração.");
    IGUAL(digita(ANA, "!regras"), "[Regras|Oi Ana]");
    IGUAL(digita(ANA, "!loja"), "Você não pode usar este comando."); // o ajuste do config.json vale mais que o módulo
    IGUAL(digita(BIA, "!loja"), "Você tem 5 moedas");
    CONFERE(digita(BIA, "!ajuda loja").find("minha ajuda") != std::string::npos);
    IGUAL(digita(ANA, "!danca"), "");
    CONFERE(w->eventos[0].second["comando"] == "danca" && w->eventos[0].second["valores"]["estilo"] == "livre");

    // --- 3. Reiniciou: a espera longa continua; descanso entre comandos; prefixo; deixar passar ---
    cfg["intervalo_ms"] = 60000, cfg["desconhecido"] = "deixar", cfg["prefixo"] = ".", cfg["registro"] = false;
    CONFERE(ligar(cfg, so));
    IGUAL(digita(ANA, "!kit"), "(chat)");
    IGUAL(digita(ANA, ".kit"), "Espere 1 h para usar .kit de novo.");
    CONFERE(w->registros.empty());
    IGUAL(digita(ANA, ".saldo"), "Devagar: um comando de cada vez.");
    IGUAL(digita(ANA, ".nada"), "(chat)");
    evento("jogador.saiu", {{"uid", ANA}});
    IGUAL(digita(ANA, ".saldo"), "Você tem 5 moedas");
    IGUAL(digita(ADM, ".saldo"), "Você tem 5 moedas");
    IGUAL(digita(ADM, ".saldo"), "Você tem 5 moedas");

    // --- 3b. Quem vem da 1.0.0: o mesmo config.json, com "espera_s", e as esperas já gravadas ---
    CONFERE(no_log("config.json: .kit: \"espera_s\": 3600 ainda vale, mas agora se escreve \"espera\": \"1h\""));
    CONFERE(no_log("config.json: .quebra: \"espera_s\": 100 ainda vale, mas agora se escreve \"espera\": \"1min 40s\""));
    const auto agora = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    std::ofstream(PASTA + "/esperas.json") << Json{{ANA + " kit", {agora - 600, 3600}}, {BIA + " kit", {agora - 3700, 3600}}}.dump(0) << "\n"; // como a 1.0.0 grava
    cfg["intervalo_ms"] = 0, cfg["prefixo"] = "!", cfg["desconhecido"] = "avisar", cfg["textos"].erase("certo");
    CONFERE(ligar(cfg, so));
    IGUAL(digita(ANA, "!kit"), "Espere 50 min para usar !kit de novo.");
    IGUAL(digita(BIA, "!kit"), "Kit entregue!");
    // Trocou para a chave nova: quem já usou continua contando de quando usou. Um comando errado não leva os admins nem os outros
    cfg["comandos"]["Kit"].erase("espera_s"), cfg["comandos"]["Kit"]["espera"] = "1h";
    cfg["comandos"]["quebra"] = {{"resposta", "x"}, {"espera", "7 dias"}};
    cfg["comandos"]["numero"] = {{"resposta", "x"}, {"espera", 30}};
    cfg["comandos"]["duas"] = {{"quem", "todos"}, {"acao", "teste.saldo"}, {"espera", "2min"}, {"espera_s", 5}};
    cfg["comandos"]["loja"] = {{"quem", "vip"}, {"espera", "1 hora"}};
    cfg["comandos"]["bau"] = {{"espera", "sempre"}};
    const auto de_modulos = [] {
        Json r;
        // Como os módulos já publicados pedem: em segundos, sem aviso
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"antigo","quem":"todos","acao":"teste.saldo","espera_s":30})")) == 200);
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"antigo","quem":"todos","acao":"teste.saldo","espera_s":30})")) == 200);
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"semespera","quem":"todos","acao":"teste.saldo","espera_s":0})")) == 200);
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"novo","quem":"todos","acao":"teste.saldo","espera":"30s"})")) == 200);
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"loja","quem":"todos","acao":"teste.saldo","espera_s":60})")) == 200);
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"bau","quem":"todos","acao":"teste.saldo","espera_s":60})")) == 200);
        CONFERE(!no_log("antigo: ") && !no_log("semespera: ") && !no_log("novo: ") && !no_log("bau: "));
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"ambas","quem":"todos","acao":"teste.saldo","espera":"1h","espera_s":60})")) == 200 && no_log("!ambas: \"espera\" e \"espera_s\" juntas"));
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"ruim","quem":"todos","acao":"teste.saldo","espera":"30 segundos"})"), &r) == 400 && r["erro"] == "comando_invalido" && r["mensagem"] == "!ruim: \"espera\": \"30 segundos\" se escreve \"30s\"");
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"ruim","acao":"teste.saldo","espera_s":-1})")) == 400);
        CONFERE(chamar("comandos.criar", Json::parse(R"({"nome":"ruim","acao":"teste.saldo","espera_s":31622401})")) == 400);
    };
    CONFERE(ligar(cfg, so, de_modulos));
    for (const char* t : {"config.json: !quebra ficou de fora: \"espera\": \"7 dias\" se escreve \"7d\"", "config.json: !numero ficou de fora: \"espera\": 30 está sem a unidade; em segundos, se escreve \"30s\"",
                          "config.json: !duas: \"espera\" e \"espera_s\" juntas: vale \"espera\": \"2min\"", "config.json: !loja: \"espera\": \"1 hora\" se escreve \"1h\""})
        if (!no_log(t)) ++erradas, std::cout << "ERRO: faltou no log: " << t << "\n"; else ++certas;
    CONFERE(!no_log("ainda vale") && !no_log("ninguém é admin"));
    IGUAL(digita(ANA, "!kit"), "Espere 50 min para usar !kit de novo.");
    IGUAL(digita(ANA, "!quebra"), "Esse comando não existe. Veja !ajuda");
    IGUAL(digita(ADM, "!perigo"), "Feito.");
    IGUAL(digita(ANA, "!loja"), "Você não pode usar este comando."); // a espera errada não solta o "quem"
    for (const char* n : {"antigo", "novo"})
    {
        IGUAL(digita(ANA, "!" + std::string(n)), "Você tem 5 moedas");
        IGUAL(digita(ANA, "!" + std::string(n)), "Espere 30 s para usar !" + std::string(n) + " de novo.");
    }
    for (int i = 0; i < 2; ++i) IGUAL(digita(ANA, "!bau"), "Você tem 5 moedas"), IGUAL(digita(ANA, "!semespera"), "Você tem 5 moedas");
    IGUAL(digita(ANA, "!duas"), "Você tem 5 moedas");
    IGUAL(digita(ANA, "!duas"), "Espere 2 min para usar !duas de novo.");
    CONFERE(chamar("comandos.listar", Json::object(), &c) == 200);
    for (const auto& x : c["dados"]) // a resposta para a API não muda
        if (x["nome"] == "antigo" || x["nome"] == "novo") CONFERE(x["espera_s"] == 30 && !x.contains("espera"));

    // --- 4. Ajuda com muitas páginas ---
    cfg = {{"intervalo_ms", 0}, {"comandos", Json::object()}};
    for (int i = 10; i < 60; ++i) cfg["comandos"]["c" + std::to_string(i)] = {{"resposta", "x"}, {"ajuda", std::string(60, 'a')}};
    cfg["comandos"]["segredo"] = {{"resposta", "x"}, {"escondido", true}};
    CONFERE(ligar(cfg, so));
    CONFERE(no_log("ninguém é admin"));
    std::string tudo;
    int paginas = 0;
    for (int i = 1; i <= 9; ++i)
    {
        const std::string t = digita(ANA, "!ajuda " + std::to_string(i));
        if (t.find("Página " + std::to_string(i) + " de") == std::string::npos) break;
        ++paginas, tudo += t;
        CONFERE(t.size() < 1000);
    }
    CONFERE(paginas == 5);
    CONFERE(tudo.find("!c10") != std::string::npos && tudo.find("!c59") != std::string::npos && tudo.find("!uid") != std::string::npos && tudo.find("segredo") == std::string::npos);
    IGUAL(digita(ANA, "!segredo"), "x");
    CONFERE(digita(ANA, "!ajuda 99").find("Página 5 de 5") != std::string::npos);

    // --- 5. Configuração toda errada: liga assim mesmo, com os padrões ---
    CONFERE(ligar(Json::parse(R"({"prefixo":"abc","grupos":{"admin":["xyz",3],"todos":[],"x":1},"intervalo_ms":-1,"desconhecido":"x","registro":"sim","comandos":[1],"textos":3,"outra":1})"), so));
    IGUAL(digita(ANA, "!uid"), "Seu uid: " + ANA);
    CONFERE(ligar(Json::object(), so));
    IGUAL(digita(ANA, "!uid"), "Seu uid: " + ANA);

    // Os textos do config.json de fábrica são os mesmos do código
    CONFERE(ligar(fabrica, so));
    const std::string de_fabrica = digita(ANA, "!ajuda x") + digita(ANA, "!ajuda");
    CONFERE(ligar([&] { Json j = fabrica; j.erase("textos"); return j; }(), so));
    IGUAL(digita(ANA, "!ajuda x") + digita(ANA, "!ajuda"), de_fabrica);

    std::cout << "módulo: " << certas << " conferências, " << erradas << " erros\n";
    return erradas ? 1 : 0;
}

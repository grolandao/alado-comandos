// AladoComandos: comandos no chat do Palworld. O jogador digita "!nome ..."; o módulo confere quem pode, a espera e o que foi
// digitado, chama as ações do alado-core e responde só para ele. Os comandos vêm do config.json e dos outros módulos, pela ação
// comandos.criar. Aqui fica só a ligação com o core: as regras estão em comando.cpp, esperas.cpp e texto.cpp.
#include <algorithm>
#include <chrono>
#include <map>

#include <alado/alado.hpp>

#include "comando.hpp"
#include "esperas.hpp"
#include "texto.hpp"

using alado::Json;
using alado::Resposta;
using namespace comandos;

namespace
{
    constexpr const char* CHAT = "/Script/Pal.PalPlayerController:EnterChat_Receive";
    constexpr size_t PAGINA = 850; // a janela do core vai até 1000 caracteres com o título

    // Os mesmos do config.json. Texto vazio no config.json = não dizer nada
    const std::map<std::string, std::string> TEXTOS = {
        {"certo", "Feito."},
        {"falhou", "Não deu: {motivo}."},
        {"defeito", "Este comando está com problema. Avise a administração."},
        {"desconhecido", "Esse comando não existe. Veja {prefixo}ajuda"},
        {"sem_permissao", "Você não pode usar este comando."},
        {"espere", "Espere {tempo} para usar {prefixo}{comando} de novo."},
        {"devagar", "Devagar: um comando de cada vez."},
        {"uso", "Use: {uso}"},
        {"numero", "{parametro} tem de ser um número. Use: {uso}"},
        {"ninguem", "Não achei esse jogador no servidor."},
        {"varios", "Mais de um jogador: {nomes}. Escreva o nome inteiro."},
        {"uid", "Seu uid: {uid}"},
        {"ajuda_titulo", "Comandos"},
        {"ajuda_rodape", "Página {pagina} de {paginas}. Mais: {prefixo}ajuda {proxima}"},
        {"ajuda_detalhe", "Sobre um comando: {prefixo}ajuda nome"},
    };

    int64_t agora_s() { return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }
    double agora_ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
}

struct Comandos : alado::Modulo
{
    std::string prefixo = "!";
    int64_t intervalo_ms = 1000;
    bool avisar_desconhecido = true, registro = true;
    bool pronto = false;
    std::map<std::string, std::string> textos = TEXTOS;
    std::map<std::string, std::vector<std::string>> grupos = {{"admin", {}}}; // grupo -> uids
    std::map<std::string, Comando> todos;
    std::map<std::string, std::string> apelidos; // apelido -> comando
    std::map<std::string, Json> ajustes;         // do config.json, para comandos que outro módulo cria
    std::map<std::string, double> ultimo;        // uid -> quando digitou o último
    Esperas esperas;

    void iniciar() override
    {
        ler_config();
        if (const std::string e = esperas.carregar(pasta() + "/esperas.json"); !e.empty()) aviso("esperas.json: " + e);

        acao("comandos.criar", R"({"descricao":"cria um comando no chat; para módulos e mods Lua","api":false,"parametros":{
            "nome":{"tipo":"texto","obrigatorio":true,"max":32},
            "ajuda":{"tipo":"texto","max":300},
            "quem":{"tipo":"texto","max":300},
            "apelidos":{"tipo":"lista"},
            "parametros":{"tipo":"lista"},
            "acao":{"tipo":"texto","max":64},
            "dados":{"tipo":"objeto"},
            "acoes":{"tipo":"lista"},
            "resposta":{"tipo":"texto"},
            "janela":{"tipo":"objeto"},
            "espera":{"tipo":"texto"},
            "espera_s":{"tipo":"inteiro","min":0},
            "escondido":{"tipo":"booleano"}}})", [this](const Json& d) { return criar(d); });
        acao("comandos.listar", R"({"descricao":"os comandos do servidor: nome, uso, ajuda, apelidos, quem pode e a espera","leitura":true})", [this](const Json&) {
            Json l = Json::array();
            for (const auto& [n, c] : todos)
                if (c.ativo) l.push_back({{"nome", n}, {"uso", uso(c, prefixo)}, {"ajuda", c.ajuda}, {"apelidos", c.apelidos}, {"quem", c.quem}, {"espera_s", c.espera_s}, {"escondido", c.escondido}});
            return alado::certo(l);
        });
        acao("comandos.grupos", R"({"descricao":"em que grupos o jogador está","leitura":true,"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [this](const Json& d) {
            Json l = Json::array();
            for (const auto& [g, uids] : grupos)
                if (std::find(uids.begin(), uids.end(), d["jogador"].get<std::string>()) != uids.end()) l.push_back(g);
            return alado::certo({{"jogador", d["jogador"]}, {"grupos", l}});
        });

        // Ordem alta: o módulo que trata o chat por conta própria vê a mensagem antes
        if (!gancho(CHAT, ALADO_PERMISSAO, [this](alado::Chamada& c) { no_chat(c); }, 100)) erro("sem o chat: nenhum comando vai funcionar");
        ouvir("core.pronto", [this](const std::string&, const Json&) { conferir_tudo(); });
        ouvir("jogador.saiu", [this](const std::string&, const Json& e) { ultimo.erase(e.value("uid", "")); });
    }

    // --- Configuração ---------------------------------------------------------------------------------------

    void ler_config()
    {
        for (const auto& [k, v] : config.items())
            if (k != "prefixo" && k != "grupos" && k != "intervalo_ms" && k != "desconhecido" && k != "registro" && k != "comandos" && k != "textos") aviso("config.json: opção \"" + k + "\" não existe; ignorei");
        const auto serve = [&](const char* k, bool certo, const char* o_que) {
            if (config.contains(k) && !certo) aviso("config.json: " + std::string(k) + " " + o_que + "; fica o padrão");
            return config.contains(k) && certo;
        };
        if (serve("prefixo", config.contains("prefixo") && config["prefixo"].is_string() && prefixo_serve(config["prefixo"]), "são de 1 a 3 sinais, sem letra, número nem espaço")) prefixo = config["prefixo"];
        if (serve("intervalo_ms", config.contains("intervalo_ms") && config["intervalo_ms"].is_number_integer() && config["intervalo_ms"] >= 0 && config["intervalo_ms"] <= 60000, "vai de 0 a 60000")) intervalo_ms = config["intervalo_ms"];
        if (serve("registro", config.contains("registro") && config["registro"].is_boolean(), "é true ou false")) registro = config["registro"];
        if (serve("desconhecido", config.contains("desconhecido") && (config["desconhecido"] == "avisar" || config["desconhecido"] == "deixar"), "é \"avisar\" ou \"deixar\"")) avisar_desconhecido = config["desconhecido"] == "avisar";
        if (serve("textos", config.contains("textos") && config["textos"].is_object(), "tem de ser um objeto { }"))
            for (const auto& [k, v] : config["textos"].items())
            {
                if (TEXTOS.count(k) && v.is_string()) textos[k] = v;
                else aviso("config.json: textos." + k + " não existe ou não é texto; ignorei");
            }
        if (serve("grupos", config.contains("grupos") && config["grupos"].is_object(), "tem de ser um objeto { }"))
            for (const auto& [k, v] : config["grupos"].items()) ler_grupo(simples(k), v);
        if (grupos["admin"].empty()) aviso("ninguém é admin: digite " + prefixo + "uid no jogo e ponha o seu em \"grupos\", \"admin\", no config.json");

        if (serve("comandos", config.contains("comandos") && config["comandos"].is_object(), "tem de ser um objeto { }"))
            for (const auto& [n, j] : config["comandos"].items())
            {
                const std::string nome = nome_certo(n);
                if (nome.empty() || !j.is_object()) { aviso("config.json: comando \"" + n + "\" de fora: use letras, números, _ e - no nome, e { } no valor"); continue; }
                if (!define(j)) { ajustes[nome] = j; continue; }
                Comando c;
                c.da_config = true;
                std::vector<std::string> avisos;
                const std::string e = ler(nome, j, c, avisos);
                for (const auto& a : avisos) aviso("config.json: " + prefixo + nome + ": " + a);
                if (!e.empty()) { erro("config.json: " + prefixo + nome + " ficou de fora: " + e); continue; }
                if (!j.contains("quem") && !c.passos.empty()) aviso(prefixo + nome + ": sem \"quem\"; fica só para admin");
                por(std::move(c));
            }
        interno("ajuda", "a lista de comandos", "comando...=");
        interno("uid", "mostra o seu uid", "");
    }

    static bool prefixo_serve(const std::string& p)
    {
        return !p.empty() && p.size() <= 3 && std::all_of(p.begin(), p.end(), [](char c) { return c > 32 && c < 127 && !std::isalnum(static_cast<unsigned char>(c)) && c != '"' && c != '{' && c != '}'; });
    }

    void ler_grupo(const std::string& nome, const Json& v)
    {
        if (nome.empty() || nome == "todos" || !v.is_array()) return aviso("config.json: grupos." + nome + " não serve: é uma lista de uids, e \"todos\" já existe");
        auto& g = grupos[nome];
        for (const auto& x : v)
        {
            std::string u = x.is_string() ? x.get<std::string>() : "";
            u.erase(std::remove(u.begin(), u.end(), '-'), u.end());
            for (char& c : u) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
            if (u.size() == 32 && u.find_first_not_of("0123456789ABCDEF") == std::string::npos) g.push_back(u);
            else aviso("config.json: grupos." + nome + ": " + x.dump() + " não é um uid (32 letras e números); ignorei");
        }
    }

    void interno(const char* nome, const char* ajuda, const char* parametro)
    {
        if (todos.count(nome)) return; // o config.json fez o dele
        Comando c;
        c.nome = nome, c.ajuda = ajuda, c.quem = {"todos"}, c.interno = true;
        if (Parametro p; *parametro && ler_parametro(parametro, p).empty()) c.parametros.push_back(p);
        por(std::move(c));
    }

    // --- O cadastro -------------------------------------------------------------------------------------------

    void por(Comando c)
    {
        const std::string nome = c.nome;
        if (const auto a = ajustes.find(nome); a != ajustes.end())
        {
            std::vector<std::string> avisos;
            const std::string e = ajustar(c, a->second, avisos);
            for (const auto& x : avisos) aviso("config.json: " + prefixo + nome + ": " + x);
            if (!e.empty()) aviso("config.json: " + prefixo + nome + ": " + e);
        }
        for (auto& q : c.quem)
        {
            if (q.size() == 32) for (char& x : q) x = static_cast<char>(std::toupper(static_cast<unsigned char>(x)));
            else if (q != "todos" && !grupos.count(q)) aviso(prefixo + nome + ": o grupo \"" + q + "\" não existe no config.json");
        }
        for (const auto& a : c.apelidos)
            if (!apelidos.emplace(a, nome).second && apelidos[a] != nome) aviso(prefixo + nome + ": o apelido " + a + " já é de " + prefixo + apelidos[a]);
        todos[nome] = std::move(c);
    }

    Comando* achar(const std::string& nome)
    {
        auto i = todos.find(nome);
        if (i == todos.end())
            if (const auto a = apelidos.find(nome); a != apelidos.end()) i = todos.find(a->second);
        return i == todos.end() || !i->second.ativo ? nullptr : &i->second;
    }

    Resposta criar(const Json& d)
    {
        Json j = d;
        const std::string nome = d["nome"];
        j.erase("nome");
        Comando c;
        std::vector<std::string> avisos;
        const std::string e = ler(nome, j, c, avisos);
        if (!e.empty()) return alado::falha(400, "comando_invalido", prefixo + nome + ": " + e);
        if (const auto i = todos.find(c.nome); i != todos.end())
        {
            if (!i->second.da_config && !i->second.interno && i->second.definicao == j) return alado::certo({{"nome", c.nome}, {"uso", uso(i->second, prefixo)}});
            const std::string de = i->second.da_config ? "do config.json" : i->second.interno ? "deste módulo" : "de outro módulo";
            aviso(prefixo + c.nome + ": pedido recusado, o nome já é de um comando " + de);
            return alado::falha(409, "comando_repetido", "já existe o comando " + prefixo + c.nome + ", " + de);
        }
        for (const auto& a : avisos) aviso(prefixo + c.nome + ": " + a);
        if (pronto)
            if (const std::string x = conferir(c); !x.empty()) return alado::falha(400, "comando_invalido", prefixo + c.nome + ": " + x);
        const std::string n = c.nome;
        por(std::move(c));
        detalhe("criado por outro módulo: " + uso(todos[n], prefixo));
        return alado::certo({{"nome", n}, {"uso", uso(todos[n], prefixo)}});
    }

    // A ação existe? Tem estes parâmetros? O core confere os nomes, em ordem, antes de rodar qualquer coisa. O "~" vem depois de
    // todas as letras e nenhuma ação tem: se a reclamação é dele, o resto está certo, e a ação nunca chega a rodar.
    std::string conferir(Comando& c)
    {
        for (Passo& p : c.passos)
        {
            const auto reclama = [&](Json dados) {
                dados["~"] = nullptr;
                const Resposta r = chamar(p.acao, dados);
                return r.codigo == 404 ? std::string("404") : r.corpo.value("parametro", "~");
            };
            Json nomes = Json::object();
            for (const auto& [k, v] : p.dados.items()) nomes[k] = nullptr;
            const std::string r = reclama(nomes);
            if (r == "404") return "a ação " + p.acao + " não existe, ou está desligada";
            if (r != "~") return "a ação " + p.acao + " não tem o parâmetro " + r;
            if (!p.dados.contains("jogador") && reclama({{"jogador", nullptr}}) == "~") p.dados["jogador"] = "{eu}"; // quem digitou
        }
        return {};
    }

    void conferir_tudo()
    {
        for (auto i = todos.begin(); i != todos.end();)
        {
            const std::string e = conferir(i->second);
            if (e.empty()) { ++i; continue; }
            erro(prefixo + i->first + " ficou de fora: " + e);
            const std::string nome = i->first;
            std::erase_if(apelidos, [&](const auto& a) { return a.second == nome; });
            i = todos.erase(i);
        }
        for (const auto& [n, j] : ajustes)
            if (!todos.count(n)) aviso(prefixo + n + ": o config.json só ajusta este comando, e ninguém o criou");
        pronto = true;
        info(std::to_string(std::count_if(todos.begin(), todos.end(), [](const auto& c) { return c.second.ativo; })) + " comandos prontos, com o prefixo " + prefixo);
    }

    // --- Quem pode ----------------------------------------------------------------------------------------------

    bool esta(const std::string& uid, const std::string& grupo) const
    {
        const auto g = grupos.find(grupo);
        return g != grupos.end() && std::find(g->second.begin(), g->second.end(), uid) != g->second.end();
    }
    bool admin(const std::string& uid) const { return esta(uid, "admin"); }
    bool pode(const std::string& uid, const Comando& c) const
    {
        return admin(uid) || std::any_of(c.quem.begin(), c.quem.end(), [&](const std::string& q) { return q == "todos" || q == uid || esta(uid, q); });
    }

    // --- O chat ---------------------------------------------------------------------------------------------------

    void no_chat(alado::Chamada& ch)
    {
        const auto d = ler_chat(ch.texto("Message"), prefixo);
        if (!d) return;
        const Comando* c = achar(d->nome);
        if (!c && !avisar_desconhecido) return;
        ch.cancelar(); // o comando não aparece no chat dos outros
        const std::string uid = ch.uid();
        if (uid.empty()) return;
        const double agora = agora_ms();
        if (const auto u = ultimo.find(uid); u != ultimo.end() && agora - u->second < static_cast<double>(intervalo_ms) && !admin(uid)) return dizer(uid, "devagar");
        ultimo[uid] = agora;
        if (!c) return dizer(uid, "desconhecido");
        // No próximo quadro: a ação não roda no meio da função do chat
        depois(1, [this, uid, nome = c->nome, resto = d->resto] { usar(uid, nome, resto); });
    }

    std::vector<Pessoa> online() const
    {
        std::vector<Pessoa> r;
        const Json l = chamar("jogador.listar").dados();
        if (l.is_array())
            for (const auto& j : l) r.push_back({j.value("uid", ""), j.value("nome", "")});
        return r;
    }

    void usar(const std::string& uid, const std::string& nome, const std::string& resto)
    {
        const Comando* achado = achar(nome);
        if (!achado) return;
        const Comando c = *achado; // cópia: uma ação pode criar comando
        Contexto ctx;
        ctx.eu.uid = uid;
        const Json eu = chamar("jogador.ver", {{"jogador", uid}}).dados();
        if (!eu.is_object()) return; // saiu
        ctx.eu.nome = eu.value("nome", "");
        const auto fim = [&](const std::string& resultado, const Json& mais = Json::object()) {
            info(ctx.eu.nome + " (" + uid + ") " + prefixo + c.nome + (resto.empty() ? "" : " " + uma_linha(resto)) + ": " + resultado);
            Json r{{"uid", uid}, {"nome", ctx.eu.nome}, {"comando", c.nome}, {"texto", resto}, {"resultado", resultado}};
            r.update(mais);
            if (registro) registrar("comandos", r);
            return r;
        };

        if (!pode(uid, c)) return fim("sem_permissao"), dizer(uid, "sem_permissao");
        const std::string como = uso(c, prefixo);
        if (const auto r = ler_argumentos(c, resto, [this] { return online(); }, ctx))
            return fim(r->texto), dizer(uid, r->texto, {{"uso", como}, {"parametro", r->parametro}, {"nomes", r->nomes}});
        const bool livre = admin(uid); // admin não espera
        if (const int64_t f = livre ? 0 : esperas.falta(uid, c.nome, c.espera_s, agora_s()))
            return fim("espere", {{"falta_s", f}}), dizer(uid, "espere", {{"tempo", tempo(f)}, {"comando", c.nome}});
        if (c.interno) return fim("certo"), c.nome == "uid" ? dizer(uid, "uid", {{"uid", uid}}) : mostrar_ajuda(uid, ctx.valores["comando"]);

        bool fez = false;
        const auto marcar = [&] {
            if (!livre && c.espera_s > 0 && !esperas.usou(uid, c.nome, c.espera_s, agora_s())) aviso("não consegui gravar esperas.json: as esperas não vão sobreviver ao reinício");
        };
        for (const Passo& p : c.passos)
        {
            const Resposta r = chamar(p.acao, preencher(p.dados, ctx));
            detalhe(p.acao + " " + std::to_string(r.codigo));
            if (r.ok())
            {
                fez = true;
                ctx.resposta = r.dados();
                continue;
            }
            if (fez) marcar(); // já entregou alguma coisa: repetir não pode sair de graça
            const std::string motivo = r.corpo.value("mensagem", r.erro());
            const bool defeito = r.codigo == 404 && r.erro() == "acao_desconhecida";
            const Json reg = fim("falhou", {{"acao", p.acao}, {"codigo", r.codigo}, {"motivo", motivo}});
            avisar_uso(reg, ctx, false);
            if (defeito || r.codigo >= 500) erro(prefixo + c.nome + ": " + p.acao + " respondeu " + std::to_string(r.codigo) + ": " + motivo);
            return defeito || r.codigo == 500 ? dizer(uid, "defeito") : dizer(uid, "falhou", {{"motivo", motivo}});
        }
        marcar();
        avisar_uso(fim("certo"), ctx, true);

        if (c.janela_texto) chamar("mensagem.janela", {{"jogador", uid}, {"titulo", preencher_texto(*c.janela_titulo, ctx)}, {"texto", preencher_texto(*c.janela_texto, ctx)}});
        if (c.resposta) falar(uid, preencher_texto(*c.resposta, ctx));
        else if (!c.janela_texto && !c.passos.empty())
        {
            // Sem resposta escrita: a "mensagem" que a ação devolveu, ou o "Feito."
            const Json m = ctx.resposta.is_object() && ctx.resposta.contains("mensagem") ? ctx.resposta["mensagem"] : Json();
            m.is_string() ? falar(uid, m) : dizer(uid, "certo");
        }
    }

    void avisar_uso(Json r, const Contexto& ctx, bool certo)
    {
        r["certo"] = certo;
        r["valores"] = ctx.valores;
        emitir("comandos.usado", r);
    }

    void mostrar_ajuda(const std::string& uid, const Json& pedido)
    {
        std::string qual = pedido.is_string() ? pedido.get<std::string>() : "";
        if (qual.rfind(prefixo, 0) == 0) qual = qual.substr(prefixo.size());
        const bool pagina = !qual.empty() && qual.size() < 4 && qual.find_first_not_of("0123456789") == std::string::npos;
        if (!qual.empty() && !pagina)
        {
            const Comando* c = achar(simples(qual));
            if (!c || !pode(uid, *c)) return dizer(uid, "desconhecido");
            std::string t = uso(*c, prefixo) + (c->ajuda.empty() ? "" : "\n" + c->ajuda);
            for (size_t i = 0; i < c->apelidos.size(); ++i) t += (i ? ", " : "\n\nTambém: ") + prefixo + c->apelidos[i];
            if (c->espera_s > 0) t += "\n\nEspera entre dois usos: " + tempo(c->espera_s);
            chamar("mensagem.janela", {{"jogador", uid}, {"titulo", prefixo + c->nome}, {"texto", t}});
            return;
        }
        std::vector<std::string> paginas = {""};
        for (const auto& [n, c] : todos)
        {
            if (!c.ativo || c.escondido || !pode(uid, c)) continue;
            const std::string linha = uso(c, prefixo) + (c.ajuda.empty() ? "" : ": " + c.ajuda) + "\n";
            if (!paginas.back().empty() && paginas.back().size() + linha.size() > PAGINA) paginas.push_back("");
            paginas.back() += linha;
        }
        const size_t n = std::clamp<size_t>(pagina ? std::stoul(qual) : 1, 1, paginas.size());
        const std::map<std::string, std::string> v = {{"prefixo", prefixo}, {"pagina", std::to_string(n)}, {"paginas", std::to_string(paginas.size())}, {"proxima", std::to_string(n % paginas.size() + 1)}};
        const std::string pe = paginas.size() > 1 ? textos["ajuda_rodape"] : textos["ajuda_detalhe"];
        chamar("mensagem.janela", {{"jogador", uid}, {"titulo", trocar(textos["ajuda_titulo"], v)}, {"texto", paginas[n - 1] + (pe.empty() ? "" : "\n" + trocar(pe, v))}});
    }

    void falar(const std::string& uid, const std::string& t) const
    {
        if (!t.empty()) chamar("mensagem.avisar", {{"jogador", uid}, {"texto", t}});
    }
    void dizer(const std::string& uid, const std::string& qual, std::map<std::string, std::string> v = {}) const
    {
        v["prefixo"] = prefixo;
        falar(uid, trocar(textos.at(qual), v));
    }
};

ALADO_MODULO(Comandos, "comandos", "1.1.0", "", "")

#include "comando.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <set>

#include "texto.hpp"

namespace comandos
{
    namespace
    {
        bool identificador(const std::string& s) // nome de parâmetro
        {
            return !s.empty() && s.size() <= 32 && s[0] >= 'a' && s[0] <= 'z' &&
                   std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
        }

        // Chama f(marcador) para cada {marcador} e literal(texto) para o que está entre eles
        void percorrer(const std::string& s, const std::function<void(const std::string&)>& literal, const std::function<void(const std::string&)>& f)
        {
            size_t i = 0;
            while (i < s.size())
            {
                const size_t a = s.find('{', i);
                if (a == std::string::npos) break;
                const size_t b = s.find('}', a);
                if (b == std::string::npos) break;
                const std::string m = s.substr(a + 1, b - a - 1);
                const bool serve = !m.empty() && m[0] >= 'a' && m[0] <= 'z' && m.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.[]") == std::string::npos;
                if (!serve) // uma chave solta no texto é só uma chave
                {
                    literal(s.substr(i, a + 1 - i));
                    i = a + 1;
                    continue;
                }
                literal(s.substr(i, a - i));
                f(m);
                i = b + 1;
            }
            literal(s.substr(i));
        }

        // Existe o marcador? Vazio = sim
        std::string conferir(const std::string& s, const Comando& c, bool tem_resposta)
        {
            std::string erro;
            percorrer(s, [](const std::string&) {}, [&](const std::string& m) {
                if (!erro.empty() || m == "eu" || m == "eu.nome") return;
                if (m == "resposta" || m.rfind("resposta.", 0) == 0 || m.rfind("resposta[", 0) == 0)
                {
                    if (!tem_resposta) erro = "{" + m + "}: ainda não houve ação para ter resposta";
                    return;
                }
                const std::string nome = m.substr(0, m.find('.'));
                for (const auto& p : c.parametros)
                    if (p.nome == nome && (m == nome || (p.tipo == Parametro::jogador && m == nome + ".nome"))) return;
                erro = "{" + m + "} não existe: use os parâmetros do comando, {eu}, {eu.nome} ou {resposta...}";
            });
            return erro;
        }
        std::string conferir(const Json& j, const Comando& c, bool tem_resposta)
        {
            if (j.is_string()) return conferir(j.get_ref<const std::string&>(), c, tem_resposta);
            if (j.is_structured())
                for (const auto& v : j)
                    if (const std::string e = conferir(v, c, tem_resposta); !e.empty()) return e;
            return {};
        }

        // "vip, admin" ou ["vip", "admin"]
        bool textos(const Json& j, std::vector<std::string>& r)
        {
            r.clear();
            if (j.is_string()) return r = lista(j), true;
            if (!j.is_array()) return false;
            for (const auto& v : j)
            {
                if (!v.is_string()) return false;
                r.push_back(aparar(v));
            }
            return true;
        }

        // "espera": "24h". A "espera_s": 86400, da 1.0.0, continua valendo; no arquivo do dono, com aviso
        std::string ler_espera(Comando& c, const Json& j, bool no_arquivo, std::vector<std::string>& avisos)
        {
            if (j.contains("espera"))
            {
                const Json& e = j["espera"];
                int64_t s = 0;
                if (!e.is_string() || !ler_tempo(e, s))
                {
                    const std::string t = e.is_string() ? aparar(e) : e.is_number_integer() ? e.dump() : "", como = "\"espera\": " + e.dump();
                    if (!t.empty() && t.size() < 9 && t.find_first_not_of("0123456789") == std::string::npos && std::stoll(t) <= TEMPO_MAX)
                        return como + " está sem a unidade; em segundos, se escreve \"" + tempo_escrito(std::stoll(t)) + "\"";
                    const std::string certo = tempo_certo(t);
                    return como + (certo.empty() ? " não serve; use \"30s\", \"10min\", \"24h\", \"7d\", \"1d 12h\" (até \"366d\") ou \"sempre\"" : " se escreve \"" + certo + "\"");
                }
                if (j.contains("espera_s")) avisos.push_back("\"espera\" e \"espera_s\" juntas: vale \"espera\": " + e.dump() + "; apague a \"espera_s\"");
                c.espera_s = s;
            }
            else if (j.contains("espera_s"))
            {
                const Json& e = j["espera_s"];
                if (!e.is_number_integer() || e < 0 || e > TEMPO_MAX) return "espera_s é um número de segundos, de 0 a " + std::to_string(TEMPO_MAX) + ". Prefira a chave nova, por exemplo \"espera\": \"24h\"";
                c.espera_s = e;
                if (no_arquivo) avisos.push_back("\"espera_s\": " + e.dump() + " ainda vale, mas agora se escreve \"espera\": \"" + tempo_escrito(c.espera_s) + "\"");
            }
            return {};
        }

        std::string comuns(Comando& c, const Json& j, bool no_arquivo, std::vector<std::string>& avisos)
        {
            const auto falta = [&](const char* k, bool serve, const char* o_que) { return j.contains(k) && !serve ? std::string(k) + " tem de ser " + o_que : std::string(); };
            for (const std::string& e : {falta("ajuda", j.contains("ajuda") && j["ajuda"].is_string(), "um texto"),
                                         falta("escondido", j.contains("escondido") && j["escondido"].is_boolean(), "true ou false"),
                                         falta("ativo", j.contains("ativo") && j["ativo"].is_boolean(), "true ou false")})
                if (!e.empty()) return e;
            if (j.contains("quem"))
            {
                if (!textos(j["quem"], c.quem) || c.quem.empty()) return "quem é \"todos\", o nome de um grupo ou uma lista";
                for (auto& q : c.quem) if (q.size() != 32) q = simples(q);
            }
            if (j.contains("apelidos"))
            {
                std::vector<std::string> l;
                if (!textos(j["apelidos"], l)) return "apelidos é uma lista de nomes";
                c.apelidos.clear();
                for (const auto& a : l)
                    if (const std::string n = nome_certo(a); !n.empty()) c.apelidos.push_back(n);
                    else avisos.push_back("apelido \"" + a + "\" não serve: use letras, números, _ e -");
            }
            if (j.contains("ajuda")) c.ajuda = j["ajuda"];
            if (j.contains("escondido")) c.escondido = j["escondido"];
            if (j.contains("ativo")) c.ativo = j["ativo"];
            return ler_espera(c, j, no_arquivo, avisos); // por último: num ajuste, um erro aqui não pode desfazer o "quem"
        }

        const std::set<std::string> COMUNS = {"ajuda", "apelidos", "quem", "espera", "espera_s", "escondido", "ativo"};
        const std::set<std::string> DEFINEM = {"acao", "acoes", "resposta", "janela"};

        // O caminho dentro da resposta: "pals[].nome" junta com vírgula; uma lista sozinha vale quantos itens tem
        Json seguir(const Json& v, const std::string& caminho)
        {
            if (caminho.empty()) return v;
            if (caminho.rfind("[]", 0) == 0)
            {
                std::string r;
                if (v.is_array())
                    for (const auto& x : v)
                        if (const std::string t = como_texto(seguir(x, caminho.substr(2))); !t.empty()) r += (r.empty() ? "" : ", ") + t;
                return r;
            }
            const size_t i = caminho[0] == '.' ? 1 : 0, f = std::min(caminho.find_first_of(".[", i), caminho.size());
            const std::string k = caminho.substr(i, f - i);
            if (v.is_object() && v.contains(k)) return seguir(v[k], caminho.substr(f));
            if (v.is_array() && !k.empty() && k.size() < 6 && k.find_first_not_of("0123456789") == std::string::npos && std::stoul(k) < v.size()) return seguir(v[std::stoul(k)], caminho.substr(f));
            return nullptr;
        }

        Json valor(const std::string& m, const Contexto& ctx)
        {
            if (m == "eu") return ctx.eu.uid;
            if (m == "eu.nome") return ctx.eu.nome;
            if (m.rfind("resposta", 0) == 0 && (m.size() == 8 || m[8] == '.' || m[8] == '[')) return seguir(ctx.resposta, m.substr(8));
            const size_t ponto = m.find('.');
            if (ponto != std::string::npos)
            {
                const auto n = ctx.nomes.find(m.substr(0, ponto));
                return n == ctx.nomes.end() ? Json() : Json(n->second);
            }
            const auto i = ctx.valores.find(m);
            return i == ctx.valores.end() ? Json() : i->second;
        }

        // Texto digitado -> valor do tipo certo
        std::optional<Json> converter(const std::string& t, Parametro::Tipo tipo)
        {
            const char *a = t.data(), *b = a + t.size();
            if (a != b && *a == '+') ++a;
            if (tipo == Parametro::inteiro)
            {
                int64_t n = 0;
                const auto r = std::from_chars(a, b, n);
                return r.ec == std::errc() && r.ptr == b && a != b ? std::optional<Json>(n) : std::nullopt;
            }
            std::string s(a, b);
            std::replace(s.begin(), s.end(), ',', '.');
            double n = 0;
            const auto r = std::from_chars(s.data(), s.data() + s.size(), n, std::chars_format::fixed);
            return r.ec == std::errc() && r.ptr == s.data() + s.size() && std::isfinite(n) ? std::optional<Json>(n) : std::nullopt;
        }

        std::optional<Recusa> achar_jogador(const std::string& t, const Parametro& p, const std::vector<Pessoa>& online, Contexto& ctx)
        {
            const std::string b = simples(t);
            const auto certo = [&](const Pessoa& q) { ctx.valores[p.nome] = q.uid, ctx.nomes[p.nome] = q.nome; };
            if (b == "eu") return certo(ctx.eu), std::nullopt;
            std::vector<const Pessoa*> iguais, contem;
            for (const auto& q : online)
            {
                const std::string n = simples(q.nome);
                if (n == b || simples(q.uid) == b) iguais.push_back(&q);
                else if (!b.empty() && n.find(b) != std::string::npos) contem.push_back(&q);
            }
            const auto& achados = iguais.empty() ? contem : iguais;
            if (achados.size() == 1) return certo(*achados[0]), std::nullopt;
            if (achados.empty()) return Recusa{"ninguem", p.nome, ""};
            std::string nomes;
            for (size_t i = 0; i < achados.size() && i < 5; ++i) nomes += (i ? ", " : "") + achados[i]->nome;
            return Recusa{"varios", p.nome, nomes + (achados.size() > 5 ? "..." : "")};
        }
    }

    std::string nome_certo(const std::string& s)
    {
        const std::string n = simples(aparar(s));
        const bool serve = !n.empty() && n.size() <= 32 && n[0] >= 'a' && n[0] <= 'z' &&
                           std::all_of(n.begin(), n.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; });
        return serve ? n : "";
    }

    std::string ler_parametro(const std::string& escrito, Parametro& p)
    {
        std::string s = aparar(escrito);
        if (const size_t i = s.find('='); i != std::string::npos) p.opcional = true, p.padrao = aparar(s.substr(i + 1)), s = aparar(s.substr(0, i));
        if (s.size() > 3 && s.compare(s.size() - 3, 3, "...") == 0) p.resto = true, s = s.substr(0, s.size() - 3);
        std::string tipo = "texto";
        if (const size_t i = s.find(':'); i != std::string::npos) tipo = s.substr(i + 1), s = s.substr(0, i);
        p.nome = s;
        if (!identificador(s)) return "parâmetro \"" + escrito + "\": o nome é em minúsculas, sem espaço nem acento";
        if (s == "eu" || s == "resposta") return "parâmetro \"" + escrito + "\": eu e resposta são nomes reservados";
        if (tipo == "texto") p.tipo = Parametro::texto;
        else if (tipo == "inteiro") p.tipo = Parametro::inteiro;
        else if (tipo == "numero") p.tipo = Parametro::numero;
        else if (tipo == "jogador") p.tipo = Parametro::jogador;
        else return "parâmetro \"" + escrito + "\": o tipo é texto, inteiro, numero ou jogador";
        if (p.resto && (p.tipo == Parametro::inteiro || p.tipo == Parametro::numero)) return "parâmetro \"" + escrito + "\": só texto e jogador podem levar o resto da mensagem";
        if (p.opcional && (p.tipo == Parametro::inteiro || p.tipo == Parametro::numero) && !converter(p.padrao, p.tipo)) return "parâmetro \"" + escrito + "\": o padrão não é um número";
        if (p.opcional && p.tipo == Parametro::jogador && p.padrao != "eu") return "parâmetro \"" + escrito + "\": o padrão de um jogador só pode ser eu";
        return {};
    }

    bool define(const Json& j)
    {
        return std::any_of(DEFINEM.begin(), DEFINEM.end(), [&](const std::string& k) { return j.contains(k); });
    }

    std::string ajustar(Comando& c, const Json& j, std::vector<std::string>& avisos)
    {
        for (const auto& [k, v] : j.items())
            if (!COMUNS.count(k)) avisos.push_back("opção \"" + k + "\" não existe aqui; ignorei");
        return comuns(c, j, true, avisos);
    }

    std::string ler(const std::string& nome, const Json& j, Comando& c, std::vector<std::string>& avisos)
    {
        c.nome = nome_certo(nome);
        if (c.nome.empty()) return "o nome usa letras, números, _ e -, e começa com letra";
        if (!j.is_object()) return "tem de ser um objeto { }";
        c.definicao = j;
        for (const auto& [k, v] : j.items())
            if (!COMUNS.count(k) && !DEFINEM.count(k) && k != "dados" && k != "parametros") avisos.push_back("opção \"" + k + "\" não existe; ignorei");

        if (j.contains("parametros"))
        {
            if (!j["parametros"].is_array()) return "parametros é uma lista, por exemplo [\"jogador:jogador\", \"quantidade:inteiro=1\"]";
            for (const auto& p : j["parametros"])
            {
                Parametro novo;
                if (!p.is_string()) return "cada parâmetro é um texto, por exemplo \"quantidade:inteiro=1\"";
                if (const std::string e = ler_parametro(p, novo); !e.empty()) return e;
                for (const auto& q : c.parametros)
                    if (q.nome == novo.nome) return "o parâmetro " + novo.nome + " aparece duas vezes";
                if (!c.parametros.empty() && c.parametros.back().resto) return "o parâmetro " + c.parametros.back().nome + " leva o resto da mensagem: tem de ser o último";
                if (!c.parametros.empty() && c.parametros.back().opcional && !novo.opcional) return "o parâmetro " + novo.nome + " é obrigatório e vem depois de um opcional";
                c.parametros.push_back(novo);
            }
            if (!c.parametros.empty() && c.parametros.back().tipo == Parametro::jogador) c.parametros.back().resto = true; // "!ir Asa Branca", sem aspas
        }

        Json passos = Json::array();
        if (j.contains("acao") && j.contains("acoes")) return "use acao ou acoes, não os dois";
        if (j.contains("acao")) passos.push_back({{"acao", j["acao"]}}), j.contains("dados") ? void(passos[0]["dados"] = j["dados"]) : void();
        else if (j.contains("dados")) return "dados precisa de uma acao";
        if (j.contains("acoes"))
        {
            if (!j["acoes"].is_array() || j["acoes"].empty() || j["acoes"].size() > 20) return "acoes é uma lista de 1 a 20 itens { \"acao\": ..., \"dados\": { } }";
            passos = j["acoes"];
        }
        for (const auto& x : passos)
        {
            if (!x.is_object() || !x.contains("acao") || !x["acao"].is_string() || x["acao"].get_ref<const std::string&>().empty()) return "falta o nome da acao, por exemplo \"item.dar\"";
            Passo p;
            p.acao = x["acao"];
            p.automatico = !x.contains("dados");
            if (!p.automatico)
            {
                if (!x["dados"].is_object()) return p.acao + ": dados tem de ser um objeto { }";
                p.dados = x["dados"];
                if (const std::string e = conferir(p.dados, c, !c.passos.empty()); !e.empty()) return p.acao + ": " + e;
            }
            else
                for (const auto& q : c.parametros) p.dados[q.nome] = "{" + q.nome + "}";
            for (const auto& [k, v] : x.items())
                if (k != "acao" && k != "dados") avisos.push_back(p.acao + ": opção \"" + k + "\" não existe; ignorei");
            c.passos.push_back(std::move(p));
        }

        const bool houve = !c.passos.empty();
        if (j.contains("resposta"))
        {
            if (!j["resposta"].is_string()) return "resposta tem de ser um texto";
            c.resposta = j["resposta"].get<std::string>();
            if (const std::string e = conferir(*c.resposta, c, houve); !e.empty()) return "resposta: " + e;
        }
        if (j.contains("janela"))
        {
            const Json& w = j["janela"];
            if (w.is_string()) c.janela_texto = w.get<std::string>(), c.janela_titulo = "";
            else if (w.is_object() && w.contains("texto") && w["texto"].is_string() && (!w.contains("titulo") || w["titulo"].is_string()))
                c.janela_texto = w["texto"].get<std::string>(), c.janela_titulo = w.value("titulo", "");
            else return "janela é um texto ou { \"titulo\": \"...\", \"texto\": \"...\" }";
            for (const auto& t : {*c.janela_texto, *c.janela_titulo})
                if (const std::string e = conferir(t, c, houve); !e.empty()) return "janela: " + e;
        }
        c.quem = {houve ? "admin" : "todos"}; // esquecer "quem" num comando que faz algo não pode abrir para todos
        return comuns(c, j, c.da_config, avisos);
    }

    std::string uso(const Comando& c, const std::string& prefixo)
    {
        std::string r = prefixo + c.nome;
        for (const auto& p : c.parametros) r += p.opcional ? " [" + p.nome + "]" : " <" + p.nome + ">";
        return r;
    }

    std::optional<Digitado> ler_chat(const std::string& texto, const std::string& prefixo)
    {
        const std::string t = aparar(texto);
        if (prefixo.empty() || t.size() > 1000 || t.rfind(prefixo, 0) != 0) return {};
        const size_t f = std::min(t.find_first_of(" \t\r\n", prefixo.size()), t.size());
        const std::string nome = simples(t.substr(prefixo.size(), f - prefixo.size()));
        if (nome.empty() || nome[0] < 'a' || nome[0] > 'z') return {};
        return Digitado{nome, aparar(t.substr(f))};
    }

    std::optional<Recusa> ler_argumentos(const Comando& c, const std::string& resto, const std::function<std::vector<Pessoa>()>& online, Contexto& ctx)
    {
        const std::vector<Palavra> palavras = separar(resto);
        size_t i = 0;
        for (const auto& p : c.parametros)
        {
            std::string t = p.padrao;
            if (i < palavras.size())
            {
                const bool uma = i + 1 == palavras.size();
                t = p.resto && !uma ? aparar(resto.substr(palavras[i].inicio)) : palavras[i].texto;
                i = p.resto ? palavras.size() : i + 1;
            }
            else if (!p.opcional) return Recusa{"uso", p.nome, ""};
            if (p.tipo == Parametro::texto)
            {
                if (t.empty() && !p.opcional) return Recusa{"uso", p.nome, ""};
                ctx.valores[p.nome] = t;
            }
            else if (p.tipo == Parametro::jogador)
            {
                if (auto r = achar_jogador(t, p, simples(t) == "eu" ? std::vector<Pessoa>{} : online(), ctx)) return r;
            }
            else
            {
                const auto v = converter(t, p.tipo);
                if (!v) return Recusa{"numero", p.nome, ""};
                ctx.valores[p.nome] = *v;
            }
        }
        if (i < palavras.size()) return Recusa{"uso", "", ""};
        return {};
    }

    std::string como_texto(const Json& v)
    {
        if (v.is_null()) return "";
        if (v.is_string()) return v;
        if (v.is_boolean()) return v.get<bool>() ? "sim" : "não";
        if (v.is_structured()) return std::to_string(v.size());
        if (v.is_number_float())
        {
            const double n = v;
            if (std::fabs(n) < 1e15 && n == std::floor(n)) return std::to_string(static_cast<int64_t>(n));
            char b[64];
            std::snprintf(b, sizeof b, "%.2f", n);
            std::string s = b;
            for (char& x : s) if (x == '.') x = ','; // no jogo, em português
            return s;
        }
        return v.dump();
    }

    std::string preencher_texto(const std::string& modelo, const Contexto& ctx)
    {
        std::string r;
        percorrer(modelo, [&](const std::string& t) { r += t; }, [&](const std::string& m) { r += como_texto(valor(m, ctx)); });
        return r;
    }

    Json preencher(const Json& modelo, const Contexto& ctx)
    {
        if (modelo.is_string())
        {
            const std::string& s = modelo.get_ref<const std::string&>();
            int marcadores = 0;
            bool sobra = false;
            std::string unico;
            percorrer(s, [&](const std::string& t) { sobra = sobra || !t.empty(); }, [&](const std::string& m) { ++marcadores, unico = m; });
            return marcadores == 1 && !sobra ? valor(unico, ctx) : Json(preencher_texto(s, ctx));
        }
        if (!modelo.is_structured()) return modelo;
        Json r = modelo;
        for (auto& v : r) v = preencher(v, ctx);
        return r;
    }

    std::string trocar(const std::string& modelo, const std::map<std::string, std::string>& valores)
    {
        std::string r;
        percorrer(modelo, [&](const std::string& t) { r += t; }, [&](const std::string& m) {
            const auto i = valores.find(m);
            r += i == valores.end() ? "{" + m + "}" : i->second;
        });
        return r;
    }
}

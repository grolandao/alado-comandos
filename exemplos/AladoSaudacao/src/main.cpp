// saudacao: um módulo em C++ com comando próprio. Ele cria uma ação e pede o comando que a chama; permissão, espera, leitura do
// que foi digitado, resposta e ajuda ficam com o AladoComandos.
#include <alado/alado.hpp>

struct Saudacao : alado::Modulo
{
    void iniciar() override
    {
        acao("saudacao.dar", R"({"descricao":"manda um olá a um jogador","parametros":{
            "de":{"tipo":"jogador","obrigatorio":true},"para":{"tipo":"jogador","obrigatorio":true}}})", [this](const alado::Json& d) {
            const std::string de = chamar("jogador.ver", {{"jogador", d["de"]}}).dados().value("nome", "Alguém");
            const alado::Resposta r = chamar("mensagem.avisar", {{"jogador", d["para"]}, {"texto", de + " mandou um olá!"}});
            if (!r.ok()) return r;
            return alado::certo({{"mensagem", "Olá enviado"}}); // sem "resposta" no comando, é isto que o jogador vê
        });

        // !ola <para>
        chamar("comandos.criar", {{"nome", "ola"}, {"ajuda", "manda um olá a alguém"}, {"quem", "todos"}, {"espera", "30s"},
                                  {"parametros", {"para:jogador"}}, {"acao", "saudacao.dar"}, {"dados", {{"de", "{eu}"}, {"para", "{para}"}}}});
    }
};

ALADO_MODULO(Saudacao, "saudacao", "1.0.0", "comandos", "") // precisa do módulo "comandos": liga depois dele

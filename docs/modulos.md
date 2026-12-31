# Comandos de outros módulos

O seu módulo não precisa ler o chat. Ele cria uma [ação](https://github.com/grolandao/alado-core/blob/main/docs/criar-modulo.md) e pede o
comando que a chama. Permissão, espera, parâmetros, resposta, `!ajuda` e registro ficam com o `alado-comandos`.

## Em C++

```cpp
struct Moedas : alado::Modulo {
    void iniciar() override {
        acao("moedas.ver", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [this](const alado::Json& d) {
            return alado::certo({{"mensagem", "Você tem " + std::to_string(saldo(d["jogador"])) + " moedas"}});
        });
        chamar("comandos.criar", {{"nome", "moedas"}, {"ajuda", "quantas moedas você tem"}, {"quem", "todos"}, {"acao", "moedas.ver"}});
    }
};
ALADO_MODULO(Moedas, "moedas", "1.0.0", "comandos", "")   // precisa de "comandos"
```

- `"comandos"` em **precisa**: o módulo só liga se o `alado-comandos` estiver ligado. Em **usa**: liga depois dele, se houver; sem ele, o
  `chamar` responde 404 e o seu módulo continua.
- Para o jogador ver um texto seu, devolva `"mensagem"` nos dados. Numa falha, ele vê a mensagem do `alado::falha`.
- O jogador de quem digitou entra no parâmetro `jogador`, se a sua ação tiver um.

## Em Lua

Um mod Lua não cria ação: ele cria o comando **sem** `acao` e faz o trabalho ao ouvir `comandos.usado`. Exemplo inteiro em
[`exemplos/OlaComando`](../exemplos/OlaComando). O evento chega ao Lua em até 0,2 s.

## Ações

| Ação | O que faz | API |
|---|---|---|
| `comandos.criar` | cria um comando | não |
| `comandos.listar` | nome, uso, ajuda, apelidos, quem pode e espera de cada um | sim |
| `comandos.grupos` | em que grupos um jogador online está; serve para o seu módulo saber quem é admin ou VIP | sim |

`comandos.criar` recebe `nome` e as mesmas opções do [`config.json`](configuracao.md#um-comando), com duas diferenças: `quem` é um texto
(`"vip, moderador"`) e `janela` é sempre `{ "titulo", "texto" }`.

| Resposta | Quer dizer |
|---|---|
| 200 | criado; `uso` traz `!nome <parametro>`. Pedir o mesmo de novo também responde 200 |
| 400 `comando_invalido` | a definição está errada; o motivo vem na mensagem |
| 409 `comando_repetido` | o nome já é de outro. O `config.json` do dono do servidor vale mais que qualquer módulo |

O comando não sai pela API porque ele roda qualquer ação do servidor, mesmo as que aquele usuário da API não pode chamar. Pelo mesmo
motivo, se você limita as ações do Lua em `lua.permissoes`, no core, deixe `comandos.criar` de fora.

A espera é um texto, como no `config.json`: `{"espera", "30s"}` em C++, `espera = "30s"` em Lua. Ela existe desde a 1.1.0. `espera_s`, em
segundos, continua valendo, sem aviso: use-a se o seu módulo também precisa funcionar com o alado-comandos 1.0.0, que recusa `espera`. Se
vierem as duas, vale `espera`. Em `comandos.listar`, a espera sai sempre em segundos, em `espera_s`.

## Evento `comandos.usado`

Depois de cada comando que passou pela permissão, pela espera e pelos parâmetros, menos `!ajuda` e `!uid`:

| Campo | |
|---|---|
| `uid`, `nome` | quem digitou |
| `comando` | o nome, sem o prefixo e sem acento |
| `texto` | o que veio depois do nome, como foi digitado |
| `valores` | os parâmetros já convertidos; um jogador vira o uid |
| `certo` | se as ações deram certo. Se não, vêm também `acao`, `codigo` e `motivo` |

O comando não aparece no evento `chat.mensagem` do core: a mensagem é barrada antes.

## Junto de um módulo que lê o chat sozinho

O `alado-comandos` olha o chat por último na fase dele (ordem 100). Um módulo que trata a mensagem e cancela a chamada ganha dele. Um que só
olha, ou um mod Lua com gancho próprio no chat, não recebe os comandos que não existem: nesse caso use `"desconhecido": "deixar"`.

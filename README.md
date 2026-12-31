# alado-comandos

Comandos no chat para o servidor dedicado de **Palworld no Linux**: o jogador digita `!regras`, `!diario`, `!online`, e o servidor
responde só para ele. Você cria os comandos **escrevendo no `config.json`**, sem programar, e os outros módulos criam os deles.

> **English:** Chat commands for the **Palworld dedicated server (Linux)**, a module for
> [alado-core](https://github.com/grolandao/alado-core). Server owners define commands in a JSON file (each one runs core actions such as
> giving items, teleporting or announcing), with groups, per-player cooldowns that survive restarts, typed parameters and an automatic
> `!ajuda` (help) window. Other C++ modules and Lua mods can register their own commands. Documentation is in Portuguese; coding agents
> can start at [`AGENTS.md`](AGENTS.md).

**Conteúdo:** [O que faz](#o-que-faz) · [Instalar](#instalar) · [Quem é admin](#quem-é-admin) · [Criar um comando](#criar-um-comando) ·
[Para quem programa](#para-quem-programa) · [Compilar](#compilar) · [O que foi testado](#o-que-foi-testado) · [Licença](#licença)

## O que faz

```mermaid
flowchart LR
  chat["jogador digita<br/>!dar Ana PalSphere 10"] --> c["AladoComandos<br/>quem pode, espera, parâmetros"]
  c -->|"item.dar"| core["AladoCore"]
  core --> jogo["Palworld"]
  c -->|"10 PalSphere para Ana"| chat
  cfg["config.json"] --> c
  mod["outros módulos<br/>e mods Lua"] -->|"comandos.criar"| c
```

- **Comandos pela configuração**: um texto, uma janela na tela ou qualquer ação do servidor, uma ou várias em sequência.
- **Quem pode**: todos, um grupo seu (`admin`, `vip`...) ou uids. Comando que faz algo e não diz quem pode fica só para admin.
- **Espera por jogador**: "uma vez por dia" continua valendo depois de reiniciar o servidor.
- **Parâmetros conferidos**: `!dar <jogador> <item> [quantidade]`. Basta um pedaço do nome do jogador, e acento e maiúscula não importam.
- **`!ajuda` automática**: uma janela só com o que aquele jogador pode usar.
- **O chat fica limpo**: o comando e a resposta não aparecem para os outros.
- **Registro** de quem usou o quê, em arquivo.

De fábrica vêm estes:

| Comando | Quem | O que faz |
|---|---|---|
| `!ajuda [comando]` | todos | a lista de comandos, ou os detalhes de um |
| `!uid` | todos | mostra o próprio uid |
| `!online` | todos | quem está no servidor |
| `!hora` | todos | o dia e a hora do jogo |
| `!dar <jogador> <item> [quantidade]` | admin | dá um item |
| `!ir <jogador>` | admin | teleporta você até alguém |
| `!trazer <jogador>` | admin | teleporta alguém até você |
| `!anunciar <texto>` | admin | mensagem na tela de todos |

No `config.json` há ainda exemplos prontos de `!discord`, `!regras` e `!diario`: é só tirar o `//` da frente.

## Instalar

Precisa do **Palworld 1.1.1** com o [alado-ue4ss](https://github.com/grolandao/alado-ue4ss) e o
[alado-core](https://github.com/grolandao/alado-core), os dois na 1.0.0.

1. Baixe o `AladoComandos-1.1.0.zip` da [página de Releases](https://github.com/grolandao/alado-comandos/releases) e extraia.
2. Com o servidor **parado**, copie a pasta `AladoComandos` para `Pal/Binaries/Linux/ue4ss/Mods/`, ao lado da `AladoCore`.
3. Ponha o nome na lista do `AladoCore/modulos.json`:
   ```json
   { "pasta": "..", "modulos": ["AladoComandos"] }
   ```
4. Ligue o servidor. O `UE4SS.log` mostra `[alado] comandos: 8 comandos prontos, com o prefixo !`.

Para atualizar, copie a pasta nova por cima, **menos** o `config.json`, que é seu. Vindo da 1.0.0, ele continua valendo; se tem `espera_s`, o
log mostra como fica no formato novo (`"espera": "24h"`).

## Quem é admin

O módulo **não** usa a senha de admin do jogo. Admin é quem está na lista:

1. Entre no jogo e digite `!uid`.
2. Copie o uid para `"admin"`, em `"grupos"`, no `AladoComandos/config.json`.
3. Reinicie o servidor.

```json
"grupos": { "admin": ["00000000000000000000000000000000"], "vip": [] }
```

Admin usa todos os comandos e não espera. Os outros grupos são seus: crie quantos quiser.

## Criar um comando

Em `"comandos"`, no `config.json`. Só texto:

```json
"discord": { "ajuda": "o convite do nosso Discord", "resposta": "discord.gg/seu-convite" }
```

Itens de graça, uma vez por dia:

```json
"diario": { "ajuda": "itens de graça, uma vez por dia", "quem": "todos", "espera": "24h", "resposta": "Itens entregues!",
            "acoes": [ { "acao": "item.dar", "dados": { "item": "PalSphere", "quantidade": 10 } },
                       { "acao": "item.dar", "dados": { "item": "Baked_Berries", "quantidade": 20 } } ] }
```

Com parâmetros:

```json
"premio": { "ajuda": "dá esferas a um jogador", "quem": "admin", "parametros": ["jogador:jogador", "quantidade:inteiro=5"],
            "acao": "item.dar", "dados": { "jogador": "{jogador}", "item": "PalSphere", "quantidade": "{quantidade}" },
            "resposta": "{quantidade} esferas para {jogador.nome}" }
```

A espera é o número colado na unidade: `"30s"`, `"10min"`, `"24h"`, `"7d"`, `"1d 12h"`.

As ações são as [do alado-core](https://github.com/grolandao/alado-core/blob/main/docs/acoes.md) e as dos seus módulos. O passo a passo,
com todas as opções e mais receitas, está em **[docs/configuracao.md](docs/configuracao.md)**.

Se um comando estiver errado (ação que não existe, parâmetro trocado), ele fica de fora com o motivo no log, e os outros funcionam.

## Para quem programa

Um módulo em C++ ou um mod em Lua pede o comando ao `alado-comandos` e recebe tudo já conferido:

```lua
local alado = require("alado")
alado.ouvir("core.pronto", function()
  alado.chamar("comandos.criar", { nome = "dado", ajuda = "sorteia um número", quem = "todos", parametros = { "lados:inteiro=6" } })
end)
alado.ouvir("comandos.usado", function(e)
  if e.dados.comando == "dado" then
    alado.chamar("mensagem.avisar", { jogador = e.dados.uid, texto = "Deu " .. math.random(math.max(1, e.dados.valores.lados)) })
  end
end)
```

Em C++, as ações, o evento e as regras estão em **[docs/modulos.md](docs/modulos.md)**. Exemplos completos:
[`exemplos/AladoSaudacao`](exemplos/AladoSaudacao) (C++) e [`exemplos/OlaComando`](exemplos/OlaComando) (Lua).

## Compilar

Precisa de Docker e dos três repositórios lado a lado:

```bash
git clone https://github.com/grolandao/alado-ue4ss
git clone https://github.com/grolandao/alado-core
git clone https://github.com/grolandao/alado-comandos
cd alado-comandos
scripts/compilar.sh                                                   # saida/AladoComandos/
scripts/testar.sh                                                     # os testes que não precisam do jogo
scripts/instalar.sh /caminho/do/PalServer saida/AladoComandos         # com o servidor parado
```

## O que foi testado

| | |
|---|---|
| Leitura da configuração, parâmetros, marcadores, esperas | testes automáticos (`scripts/testar.sh`) |
| O módulo compilado, com jogadores simulados digitando: permissão, espera, reinício, falhas, `!ajuda` | testes automáticos, com o registro de ações do alado-core |
| Ligar, conferir as ações, comandos de outro módulo e do Lua | num servidor Palworld 1.1.1 real, **sem jogador** |
| Comandos digitados no jogo: aviso, janela, itens, parâmetros, item que não existe, comando de módulo em C++ e de mod Lua | com **um jogador** conectado, admin, no mesmo servidor |
| `!ir` e `!trazer` com outro jogador; espera e falta de permissão com alguém que não é admin | só nos testes automáticos |
| Vários jogadores ao mesmo tempo, muitas horas no ar | **ainda não testados** |

## Licença

[MIT](LICENSE). Bibliotecas de terceiros em [CREDITOS.md](CREDITOS.md).

Projeto independente, sem relação com a Pocketpair, a Epic Games ou a Valve. Palworld é marca da Pocketpair, Inc.

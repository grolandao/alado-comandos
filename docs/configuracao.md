# Configuração

Tudo fica em `Mods/AladoComandos/config.json`. O arquivo é lido **quando o servidor liga** e aceita comentários (`//`). Um valor errado
nunca impede o servidor de subir: vale o padrão, ou o comando fica de fora, e o motivo aparece no `UE4SS.log` e em
`AladoCore/logs/comandos-<dia>.log`.

> Cuidado com a vírgula: cada comando termina com uma, menos o último da lista.

## Opções gerais

| Opção | Padrão | O que faz |
|---|---|---|
| `prefixo` | `"!"` | o que vem antes do nome: de 1 a 3 sinais. Evite `/`, que o próprio jogo usa |
| `grupos` | `{"admin": []}` | quem está em cada grupo, pelo uid (o jogador vê o dele com `!uid`) |
| `intervalo_ms` | `1000` | descanso entre dois comandos da mesma pessoa (0 a 60000) |
| `desconhecido` | `"avisar"` | `"avisar"` diz que o comando não existe; `"deixar"` manda a mensagem para o chat, como se não fosse comando |
| `registro` | `true` | grava cada uso em `AladoCore/logs/registros/comandos-<dia>.jsonl` |
| `comandos` | | os comandos (abaixo) |
| `textos` | | tudo o que o módulo diz; `""` = não dizer nada |

## Um comando

```json
"nome": { "ajuda": "...", "quem": "todos", "resposta": "..." }
```

O nome usa letras, números, `_` e `-`, e começa com letra. O jogador pode digitar com maiúscula ou acento: `!Horário` acha `horario`.

| Opção | O que faz |
|---|---|
| `resposta` | o aviso no canto da tela de quem digitou |
| `janela` | `{ "titulo": "...", "texto": "..." }`: abre uma janela no meio da tela. `\n` pula linha; até 1000 caracteres |
| `acao` + `dados` | uma ação do servidor e os parâmetros dela |
| `acoes` | várias, em ordem: `[ { "acao": "...", "dados": { } }, ... ]`. Se uma falha, as seguintes não rodam |
| `parametros` | o que o jogador digita depois do nome |
| `quem` | `"todos"`, um grupo, um uid ou uma lista: `["vip", "moderador"]` |
| `espera` | quanto o mesmo jogador espera para usar de novo: `"30s"`, `"24h"`, `"7d"` ([como escrever](#a-espera)) |
| `apelidos` | outros nomes: `["cmds", "help"]` |
| `ajuda` | o texto na lista do `!ajuda` |
| `escondido` | `true` = funciona, mas não aparece no `!ajuda` |
| `ativo` | `false` = desliga |

**Quem pode, se você não disser:** comando só de texto é de todos; comando com ação é **só de admin**.

### A espera

O número colado na unidade, sempre entre aspas:

| Escreva | Quer dizer |
|---|---|
| `"30s"`, `"10min"`, `"24h"`, `"7d"` | segundos, minutos, horas e dias. Só estas quatro unidades |
| `"1d 12h"`, `"1h 30min"` | juntando, da maior para a menor, com um espaço |
| `"30d"` | um mês. O máximo é `"366d"` |
| `"sempre"` | sem espera, que é o padrão. Serve também para tirar a espera do comando de outro módulo |

Outra grafia é erro: o comando fica de fora, e o log mostra o valor pronto para copiar:
`config.json: !diario ficou de fora: "espera": "7 dias" se escreve "7d"`.

**Vindo da 1.0.0:** `"espera_s"`, em segundos, continua valendo, e o log mostra como fica no formato novo:
`config.json: !diario: "espera_s": 86400 ainda vale, mas agora se escreve "espera": "1d"`. Com as duas no mesmo comando, vale `"espera"`.

A espera só conta quando alguma ação deu certo. Inventário cheio logo no primeiro item não gasta o `!diario`; se uma parte já foi
entregue, gasta. Esperas de 1 minuto ou mais ficam gravadas em `AladoComandos/esperas.json` e continuam depois de reiniciar. Apagar esse
arquivo, com o servidor parado, zera todas.

## Parâmetros

Cada um é um texto: `nome`, `nome:tipo` ou `nome:tipo=padrão`. Com padrão ele é opcional, e os opcionais vêm no fim.

| Tipo | Exemplo | O jogador digita |
|---|---|---|
| texto (se não disser) | `"item"` | uma palavra, ou várias entre aspas |
| `...` no fim | `"motivo..."` | tudo até o fim da mensagem; só no último |
| `inteiro` | `"quantidade:inteiro=1"` | `10` |
| `numero` | `"vezes:numero"` | `1,5` ou `1.5` |
| `jogador` | `"jogador:jogador"` | um pedaço do nome de quem está online, o uid, ou `eu` |

Nome de jogador com espaço vai entre aspas (`!dar "Asa Branca" PalSphere`), a não ser que o jogador seja o último parâmetro. Quase sempre
basta um pedaço: `!dar branca PalSphere`. Se servir para mais de um, o módulo mostra quais e não faz nada.

## Marcadores

Dentro de `dados`, `resposta` e `janela`:

| Marcador | Vira |
|---|---|
| `{eu}`, `{eu.nome}` | o uid e o nome de quem digitou |
| `{quantidade}` | o parâmetro com esse nome (um jogador vira o uid) |
| `{jogador.nome}` | o nome, num parâmetro do tipo jogador |
| `{resposta.campo}` | um dado que a última ação devolveu |
| `{resposta.pals}` | se o campo é uma lista: quantos são |
| `{resposta.pals[].nome}` | esse campo de todos, com vírgula |
| `{resposta.pals.0.nome}` | o do primeiro |

Nos `dados` você não precisa escrever o `jogador`: se a ação tem esse parâmetro e você não disse nada, vai quem digitou. Sem `dados`, cada
parâmetro do comando vai com o próprio nome. Por isso `!anunciar` é só `"parametros": ["texto..."], "acao": "mensagem.anunciar"`.

Sem `resposta` nem `janela`, o jogador vê a mensagem que a ação devolveu, ou o texto `certo` (`"Feito."`).

As ações e o que cada uma recebe: [lista do alado-core](https://github.com/grolandao/alado-core/blob/main/docs/acoes.md). O id de um item
sai da tabela `AladoCore/tabelas/itens.json`.

## Receitas

```json
"desmontar": { "ajuda": "desce da montaria", "quem": "todos", "acao": "jogador.desmontar" },

"pals": { "ajuda": "os Pals do seu time", "quem": "todos", "acao": "jogador.time", "resposta": "{resposta.pals[].nome}" },

"nivel": { "ajuda": "seu nível e seus pontos", "quem": "todos", "acao": "jogador.atributos",
           "resposta": "Nível {resposta.nivel}, {resposta.pontos_livres} pontos livres" },

"noite": { "ajuda": "faz anoitecer", "quem": "admin", "acao": "mundo.mudar_horario", "dados": { "hora": 23 } },

"festa": { "ajuda": "XP em dobro para todos", "quem": "admin", "parametros": ["minutos:inteiro=60"],
           "acoes": [ { "acao": "mundo.mudar_taxa", "dados": { "taxa": "xp", "multiplicador": 2, "minutos": "{minutos}" } },
                      { "acao": "mensagem.anunciar", "dados": { "texto": "XP em dobro por {minutos} minutos!" } } ] },

"arena": { "ajuda": "vai até a arena", "quem": "todos", "espera": "5min",
           "acao": "jogador.teleportar", "dados": { "x": 0, "y": 0, "z": 0 } },

"trocar": { "ajuda": "10 madeiras por 1 esfera", "quem": "todos",
            "acoes": [ { "acao": "item.cobrar", "dados": { "item": "Wood", "quantidade": 10 } },
                       { "acao": "item.dar", "dados": { "item": "PalSphere", "quantidade": 1 } } ] }
```

No `trocar`, cobrar vem **primeiro**: quem não tem a madeira não recebe nada. Se o inventário estiver cheio na segunda ação, a madeira já
foi; use em trocas pequenas.

O `arena` leva direto às coordenadas e gasta a espera assim que o jogo aceita. Se uma zona do `alado-zonas` não deixar a pessoa entrar ali, ela
volta e perde a espera. Para um lugar com regras, prefira um ponto do [alado-teleportes](https://github.com/grolandao/alado-teleportes): ele
pergunta à zona antes de levar e só gasta a espera de quem chegou.

## Mudar o comando de outro módulo

Uma entrada **sem** `acao`, `acoes`, `resposta` nem `janela` só ajusta um comando que já existe, seja do `alado-comandos` ou de outro módulo:

```json
"loja":  { "quem": "vip" },
"ola":   { "ativo": false },
"ajuda": { "apelidos": ["comandos", "help"] }
```

Num ajuste, um erro na `espera` só descarta a espera: o comando continua com a do módulo, e as outras opções valem.

Se você criar no `config.json` um comando com o mesmo nome do de um módulo, vale o seu, e o log avisa.

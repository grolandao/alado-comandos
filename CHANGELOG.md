# Changelog

Formato do [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/); versões no estilo
[SemVer](https://semver.org/lang/pt-BR/).

## [1.1.0] - 2026-12-30

### Mudou
- **A espera tem um formato só**, o mesmo dos outros módulos: `"espera": "24h"`, no lugar de `"espera_s": 86400`. É o número colado na unidade
  (`s`, `min`, `h` e `d`: `"30s"`, `"10min"`, `"7d"`, `"1d 12h"`) ou `"sempre"`, sem espera. Outra grafia é erro, e o erro mostra o valor certo:
  `"espera": "7 dias" se escreve "7d"`.
- A ação `comandos.criar`, dos módulos e mods Lua, também aceita `espera`.
- Os erros e avisos de um comando do `config.json` começam com o nome do arquivo.
- Ao ajustar o comando de outro módulo, uma espera errada não descarta mais as outras opções, como `quem`.
- O `!diario` do `config.json`, os exemplos e os guias seguem o formato novo.

### Quem vem da 1.0.0
- Troque só o `modulo.so`, com o servidor parado. O seu `config.json` continua valendo como está, com os admins, os grupos e os comandos.
- `espera_s` continua funcionando. No `config.json`, o log mostra a linha nova já convertida: `"espera_s": 86400 ainda vale, mas agora se
  escreve "espera": "1d"`. Com as duas no mesmo comando, vale `espera`, com aviso.
- Módulos que usam `espera_s` em `comandos.criar` não mudam nada e não geram aviso.
- Ninguém perde nem ganha espera: quem já usou um comando continua contando de quando usou.

## [1.0.0] - 2026-12-30

Primeira versão, para o **Palworld 1.1.1** com o `alado-ue4ss` 1.0.0 e o `alado-core` 1.0.0.

- Comandos criados no `config.json`: texto, janela ou ações do servidor, uma ou várias.
- Permissão por todos, grupo ou uid; admin por lista, sem usar a senha do jogo.
- Espera por jogador, que continua depois de reiniciar, e descanso entre dois comandos.
- Parâmetros com tipo (texto, inteiro, número, jogador), padrão e aspas.
- `!ajuda`, `!uid`, `!online`, `!hora`, `!dar`, `!ir`, `!trazer` e `!anunciar` de fábrica.
- Ações `comandos.criar`, `comandos.listar` e `comandos.grupos`, e o evento `comandos.usado`, para outros módulos e mods Lua.
- Ações e parâmetros de cada comando conferidos quando o servidor liga.
- Todos os textos podem ser mudados.

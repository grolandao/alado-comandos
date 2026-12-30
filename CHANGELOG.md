# Changelog

Formato do [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/); versões no estilo
[SemVer](https://semver.org/lang/pt-BR/).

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

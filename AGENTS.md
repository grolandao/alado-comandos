# AGENTS.md — alado-comandos

Machine-oriented context for coding agents. Human docs are in Portuguese. When this file and a source file disagree, the source file
wins: report the mismatch.

## 0. FACTS

```yaml
what: alado-core module (C++ .so) that turns chat messages ("!name args") into core actions
runs_on: {palworld: 1.1.1, alado_ue4ss: 1.0.0, alado_core: 1.0.0, contract: 1}
module_name: comandos          # used by other modules in "precisa"/"usa"
installed_at: Pal/Binaries/Linux/ue4ss/Mods/AladoComandos/{modulo.so,config.json}   # listed in AladoCore/modulos.json, not in mods.txt
writes: AladoComandos/esperas.json   # cooldowns >= 60 s
config: AladoComandos/config.json    # read once, at server start; JSON with comments
hook: /Script/Pal.PalPlayerController:EnterChat_Receive, phase ALADO_PERMISSAO, order 100
uses_unreal_api: false         # only the C contract of the core; builds in seconds
actions: [comandos.criar (api: false), comandos.listar, comandos.grupos]
events: [comandos.usado]
```

## 1. HARD RULES

1. A command with actions and no `quem` is admin-only. Never change that default to everyone.
2. `comandos.criar` stays `"api": false`: a command runs any action, so exposing it bypasses API permissions.
3. Admin means the uid list in `grupos.admin`. Do not use the game's admin password.
4. Placeholders are replaced in one pass. Never re-expand player text: a nickname or argument may contain `{eu}`.
5. Do not echo free text typed by a player in the module's own replies. Each distinct message text stays in the game's name pool until restart.
6. A cooldown is consumed when at least one action succeeded, even if a later one failed.
7. Command actions run on the next tick (`depois(1, ...)`), never inside the chat hook.
8. `config.json` must stay in sync with `TEXTOS` in `main.cpp`; `testes/modulo.cpp` checks part of it.
9. Durations in `config.json` are only `30s`, `10min`, `24h`, `7d`, `1d 12h` (units `s min h d`, largest first) or `sempre`; `tempo_certo` turns
   any other spelling into the value shown in the error. `espera_s` (seconds, 1.0.0) must keep working: with a warning in `config.json`,
   silently in `comandos.criar`. `espera` wins over `espera_s`. `comandos.listar` keeps returning `espera_s`.
10. Do not test on a live server. No IPs, passwords, tokens or player uids in the repository. No AI attribution anywhere. Commit/push only
   when asked. Say what was not tested with a connected player.

## 2. MAP

| Path | Contents |
|---|---|
| `AladoComandos/src/texto.*` | accent/case folding, quoted word split, human-readable durations, the duration format of the files |
| `AladoComandos/src/comando.*` | command definition from JSON, parameter specs, argument parsing, `{placeholders}`. No core, no game |
| `AladoComandos/src/esperas.*` | cooldowns and their file |
| `AladoComandos/src/main.cpp` | wiring: config, registry, permissions, chat hook, execution, help window |
| `testes/puro.cpp` | unit tests of the first three |
| `testes/modulo.cpp` | loads the built `modulo.so` into a fake core (real `Acoes` from alado-core) and types in the chat |
| `exemplos/` | `AladoSaudacao` (C++ module with a command), `OlaComando` (Lua) |

## 3. TASKS

| Task | Do |
|---|---|
| Build | `scripts/compilar.sh` (needs `../alado-core`, `../alado-ue4ss` and Docker) |
| Test | `scripts/testar.sh`; it tests the `.so` in `saida/`, so build first |
| New option for a command | `ler` or `comuns` in `comando.cpp`, the `COMUNS`/`DEFINEM` sets, the `comandos.criar` definition, `docs/configuracao.md`, a test |
| New message | `TEXTOS` in `main.cpp`, `config.json`, a test |

## 4. PITFALLS

- `conferir()` probes an action by calling it with a fake `"~"` parameter: the core rejects unknown parameters, in key order, before running
  anything. 404 = no such action; the reported parameter tells which name is wrong. `testes/modulo.cpp` asserts nothing runs.
- Commands from other modules are created before `core.pronto`; actions are only checked there, because the module may create its action later.
- The core validates types strictly: `"10"` is not an integer. A string that is a single placeholder keeps the JSON type of the value.
- The core's window holds 1000 characters including the title; `!ajuda` is split into pages.
- Lua mods cannot create actions: they create a command with no `acao` and listen to `comandos.usado`.
- Names win over aliases; the first alias registered wins over later ones.

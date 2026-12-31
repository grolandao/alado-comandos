#!/usr/bin/env bash
# testar.sh: os testes que não precisam do jogo. Usa Docker e o alado-core clonado ao lado (ou ALADO_CORE=/caminho).
#   puro    as regras: texto, parâmetros, marcadores, esperas, e os comandos escritos no config.json, nos exemplos e nos guias
#   modulo  o modulo.so compilado, num core de mentira, com jogadores digitando no chat
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
CORE="$(cd "${ALADO_CORE:-$RAIZ/../alado-core}" && pwd)"
[[ -f "$RAIZ/saida/AladoComandos/modulo.so" ]] || "$RAIZ/scripts/compilar.sh"
docker run --rm --user "$(id -u):$(id -g)" --volume "$RAIZ:/repo:ro" --volume "$CORE:/core:ro" gcc:14 bash -euc '
  export F="-std=c++20 -g -Wall -Wextra -fsanitize=address,undefined -I/core/AladoCore/include -I/core/AladoCore/terceiros -I/core/AladoCore/src"
  S=/repo/AladoComandos/src
  (g++ $F $S/comando.cpp $S/texto.cpp $S/esperas.cpp /repo/testes/puro.cpp -o /tmp/puro && /tmp/puro /repo) & a=$!
  # sem sanitizador: o modulo.so é o de verdade, com o runtime de C++ dentro dele
  (g++ ${F/-fsanitize=address,undefined/} /repo/testes/modulo.cpp /core/AladoCore/src/puro/{acoes,base}.cpp -o /tmp/modulo && /tmp/modulo /repo/saida/AladoComandos/modulo.so /repo/AladoComandos/config.json) & b=$!
  r=0; wait $a || r=1; wait $b || r=1; exit $r'

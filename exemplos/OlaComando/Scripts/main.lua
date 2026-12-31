-- OlaComando: um comando no chat feito em Lua. Copie a pasta OlaComando para Mods/: o enabled.txt dela já liga o mod.
-- "!dado" sorteia de 1 a 6; "!dado 20" sorteia de 1 a 20.
local alado = require("alado")

-- 1. Quando o core terminar de ligar, pede o comando. Sem "acao": quem faz o trabalho é este mod, ao ouvir o evento.
alado.ouvir("core.pronto", function()
  alado.chamar("comandos.criar", {
    nome = "dado", ajuda = "sorteia um número", quem = "todos",
    parametros = { "lados:inteiro=6" }, espera = "5s",
  }, function(r) print("[OlaComando] " .. (r.ok and r.dados.uso .. " criado" or r.mensagem) .. "\n") end)
end)

-- 2. O AladoComandos já conferiu quem pode, a espera e o número. Os valores chegam prontos em "valores".
alado.ouvir("comandos.usado", function(e)
  if e.dados.comando ~= "dado" then return end
  local lados = math.max(2, math.min(e.dados.valores.lados, 1000))
  alado.chamar("mensagem.avisar", { jogador = e.dados.uid, texto = "Deu " .. math.random(lados) .. " em " .. lados })
end)

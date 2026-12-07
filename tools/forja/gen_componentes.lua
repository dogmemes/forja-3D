-- lua5.4 tools/forja/gen_componentes.lua <salida.h> : convierte componentes/*.cs a Lua y los mete en un .h
local here = arg[0]:match("(.*/)") or "./"
package.path = here .. "../../editor/resources/forja/?.lua;" .. package.path
local ForjaLang = require("ForjaLang")
local NAMES = { "ForjaJugador", "ForjaVida", "ForjaEnemigo", "ForjaMoneda", "ForjaMeta", "ForjaPlataformaMovil", "ForjaCamaraSigue", "ForjaGirar" }
local out = { "// Generado por tools/forja/gen_componentes.lua desde tools/forja/componentes/*.cs. No lo edites.", "// SPDX-License-Identifier: MIT", "", "#pragma once", "", "struct ForjaComponentSource { const char* name; const char* lua; };", "", "inline const ForjaComponentSource kForjaComponents[] = {" }
for _, n in ipairs(NAMES) do
  local src = io.open(here .. "componentes/" .. n .. ".cs"):read("a")
  local lua, err = ForjaLang.compile(src, "cs", n)
  if not lua then io.stderr:write(("ERROR %s:%d: %s\n"):format(n, err.line, err.message)) os.exit(1) end
  -- un literal por línea (MSVC tiene límite por literal, no por la suma)
  local parts = {}
  for line in (lua .. "\n"):gmatch("(.-)\n") do
    parts[#parts + 1] = '    "' .. line:gsub("\\", "\\\\"):gsub('"', '\\"') .. '\\n"'
  end
  out[#out + 1] = '  {"' .. n .. '",\n' .. table.concat(parts, "\n") .. "},"
end
out[#out + 1] = "};"
io.open(arg[1], "w"):write(table.concat(out, "\n") .. "\n")
print("ok", #NAMES)

-- lua5.4 test_componentes.lua : convierte los componentes de Forja y los prueba en el motor falso
package.path = "../../editor/resources/forja/?.lua;./?.lua;" .. package.path
local mock = require("mock_engine")
mock.install()
local ForjaLang = require("ForjaLang")
local mods = {}
for _, n in ipairs({ "ForjaJugador", "ForjaVida", "ForjaEnemigo", "ForjaMoneda", "ForjaMeta", "ForjaPlataformaMovil", "ForjaCamaraSigue", "ForjaGirar" }) do
  local src = io.open("componentes/" .. n .. ".cs"):read("a")
  local lua, err = ForjaLang.compile(src, "cs", n)
  if not lua then print(("ERROR %s:%d: %s"):format(n, err.line, err.message)) os.exit(1) end
  local chunk, lerr = load(lua, "=" .. n .. ".lua")
  if not chunk then print("LUA ERROR " .. n .. ": " .. lerr) os.exit(1) end
  mods[n] = chunk(); mods[n].__fname = n
end
local gJ = mock.newGO("Jugador", "Player")
local gE = mock.newGO("Enemigo", "Untagged"); gE.position = mock.Vector3(3, 0, 0)
local gM = mock.newGO("Moneda", "Untagged")
local gP = mock.newGO("Plataforma", "Untagged")
local gC = mock.newGO("Camara", "MainCamera")
local gG = mock.newGO("Giro", "Untagged")
local gF = mock.newGO("Meta", "Untagged")
mock.attach(gJ, mods.ForjaJugador); mock.attach(gJ, mods.ForjaVida)
mock.attach(gE, mods.ForjaEnemigo); mock.attach(gM, mods.ForjaMoneda); mock.attach(gP, mods.ForjaPlataformaMovil)
mock.attach(gC, mods.ForjaCamaraSigue); mock.attach(gG, mods.ForjaGirar); mock.attach(gF, mods.ForjaMeta)
mock.keys.right = true; mock.step(30); mock.keys.right = nil
mock.collide(gE, gJ)
mock.collide(gM, gJ, "onTriggerEnter")
mock.collide(gF, gJ, "onTriggerEnter")
mock.step(30)
print(("jugador x=%.2f  enemigo x=%.2f  plataforma x=%.2f  cámara y=%.2f z=%.2f  giro=%g")
  :format(gJ.position.x, gE.position.x, gP.position.x, gC.position.y, gC.position.z, gG.rotation.ey or 0))
for _, l in ipairs(mock.logs) do print(l) end

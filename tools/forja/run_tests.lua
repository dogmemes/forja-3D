-- lua5.4 run_tests.lua : convierte los ejemplos y los corre en el motor falso
package.path = "../../editor/resources/forja/?.lua;./?.lua;" .. package.path
local mock = require("mock_engine")
mock.install()
local ForjaLang = require("ForjaLang")
local function compileFile(path, cls)
  local src = io.open(path):read("a")
  local lang = path:match("%.(%w+)$")
  local lua, err = ForjaLang.compile(src, lang, cls)
  if not lua then print(("ERROR %s:%d: %s"):format(path, err.line, err.message)) os.exit(1) end
  io.open("out_" .. cls .. ".lua", "w"):write(lua)
  local chunk, lerr = load(lua, "=" .. cls .. ".lua")
  if not chunk then print("LUA ERROR " .. cls .. ": " .. lerr) os.exit(1) end
  local mod = chunk(); mod.__fname = cls
  return mod
end
local Jugador = compileFile("samples/Jugador.cs", "Jugador")
local Enemigo = compileFile("samples/Enemigo.py", "Enemigo")
local Moneda = compileFile("samples/Moneda.java", "Moneda")
local Camara = compileFile("samples/Camara.cpp", "Camara")

local gJ = mock.newGO("Jugador", "Player"); gJ:getRigidbody2D()
local gE = mock.newGO("Slime", "enemigo"); gE.position = mock.Vector3(5, 0, 0); gE:getRigidbody2D()
local gM = mock.newGO("Moneda", "Untagged")
local gC = mock.newGO("Cámara", "MainCamera")
mock.prefabs.Moneda = { name = "Moneda", tag = "Untagged", template = { { module = Moneda } } }
mock.attach(gJ, Jugador); mock.attach(gE, Enemigo); mock.attach(gM, Moneda); mock.attach(gC, Camara)
mock.keys.right = true
mock.step(30)
mock.keys.right = nil
mock.down.space = true; mock.step(1)
mock.down.e = true; mock.step(1)
mock.collide(gJ, gE)
mock.collide(gE, gJ)
mock.collide(gM, gJ, "onTriggerEnter2D")
mock.step(40)
print(("jugador x=%.2f y=%.2f  slime x=%.2f  moneda rot=%g  cámara x=%.2f"):format(gJ.position.x, gJ.position.y, gE.position.x, gM.rotation.ez, gC.position.x))
for _, l in ipairs(mock.logs) do print(l) end

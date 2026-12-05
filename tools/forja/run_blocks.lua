package.path = "../../editor/resources/forja/?.lua;./?.lua;" .. package.path
local mock = require("mock_engine"); mock.install()
local ForjaLang = require("ForjaLang")
local src = io.open("samples/Heroe.bloques"):read("a")
local cs, e0 = ForjaLang.blocksToCSharp(src, "Heroe")
if not cs then print("ERR", e0.message) os.exit(1) end
print(cs)
local lua, err = ForjaLang.compile(src, "bloques", "Heroe")
if not lua then print("ERR " .. err.line .. ": " .. err.message) os.exit(1) end
io.open("out_Heroe.lua", "w"):write(lua)
local mod = load(lua, "=Heroe.lua")(); mod.__fname = "Heroe"
local g = mock.newGO("Heroe", "Player"); g:getRigidbody2D()
local coin = mock.newGO("Moneda", "Moneda")
mock.attach(g, mod)
mock.keys.right = true; mock.step(20); mock.keys.right = nil
mock.down.space = true; mock.step(1)
mock.collide(g, coin)
mock.step(40)
print(("x=%.2f vy=%.2f puntos=%s"):format(g.position.x, g.comps.Rigidbody2D.linearVelocity.y, tostring(require("Forja").Globals.Num("puntos"))))
for _, l in ipairs(mock.logs) do print(l) end

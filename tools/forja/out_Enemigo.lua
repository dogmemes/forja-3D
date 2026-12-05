-- Generado por Forja 3D desde Enemigo.py. No lo edites: cambia el archivo original.
local F = require("Forja")
local Input, Time, Debug, Mathf, Vector2, Vector3, Vector4, Quaternion, KeyCode, Random, GameObject, Physics, Physics2D, SceneManager, PlayerPrefs, Color, Application, ForceMode, ForceMode2D, Space, Screen, Camera, Math, String, Console, Coroutine =
      F.Input, F.Time, F.Debug, F.Mathf, F.Vector2, F.Vector3, F.Vector4, F.Quaternion, F.KeyCode, F.Random, F.GameObject, F.Physics, F.Physics2D, F.SceneManager, F.PlayerPrefs, F.Color, F.Application, F.ForceMode, F.ForceMode2D, F.Space, F.Screen, F.Camera, F.JMath, F.JString, F.Console, F.Coroutine
local ForjaGlobals, ForjaVM = F.Globals, F.VM

---@class Enemigo : ScriptInstance
local Enemigo = { properties = {
    { name = "velocidad", type = "float", default = 2.5 },
    { name = "vida", type = "int", default = 3 },
    { name = "nombre", type = "string", default = "Slime" },
} }

function Enemigo:init()
    F.setup(self)
    RegisterEngineEvent(self, "onUpdate")
end

function Enemigo:start()
    self.rb = F.GetComponent(self, "Rigidbody2D")
    self.puntos = (function()     local __r1 = F.List({})     for _, x in F.iter(F.range(5)) do         if F.truth(x > 1) then             __r1:append(F.mul(x, x))         end     end     return __r1 end)()
    self.datos = F.Dict({{"fuerza", 2}, {"magia", 5}})
    F.pyprint(("Soy " .. self.nombre .. " con " .. F.pystr(self.vida) .. " de vida y " .. F.pystr(F.len(self.datos)) .. " datos"))
    local total = 0
    for i = 1, 6 - 1 do
        do
            if (i % 2) == 0 then
                goto __continue2
            end
            total = total + i
        end
        ::__continue2::
    end
    F.pyprint("suma impares:", total, 7 / 2, F.floordiv(7, 2), (-7) % 3, F.pow(2, 10))
    local pares = (function()     local __r3 = F.Dict()     for _, __v in F.iter(F.call(self.datos, "items")) do         local k, v = F.unpack(__v)         F.index_set(__r3, k, F.mul(v, 2))     end     return __r3 end)()
    F.pyprint(self.puntos, pares, F.contains(self.datos, "magia"), F.call("a,b", "split", ","), F.call(", ", "join", F.List({"x", "y"})))
    local a
    local b
    a, b = 1, 2
    a, b = b, a
    F.pyprint(a, b, F.max(3, 9, 1), F.sorted(F.List({3, 1, 2}), nil, true), F.round(2.567, 2), math.abs(-4), F.pystr(10) .. "!", F.int("42") + 1)
    local texto = "  Hola Mundo  "
    F.pyprint(F.call(F.call(texto, "strip"), "upper"), F.call(texto, "count", "o"), F.slice(texto, 2, 6), F.index(F.List({1, 2, 3}), -1), F.pyformat("%d puntos y %.1f seg", F.List({10, 2.5})))
    do
        local __ok, __err = pcall(function()
            local x = F.index(F.List({1, 2}), 5)
        end)
        if not __ok then
            local e = F.exception(__err)
            F.pyprint("Error capturado")
        end
    end
    if not F.truth(F.List({})) then
        F.pyprint("vacía")
    end
    self:startCoroutine(function() return self:patrullar() end)
end

function Enemigo:patrullar()
    for i = 0, 2 - 1 do
        do
            F.yield(F.WaitForSeconds(0.5))
            F.pyprint("patrullo", i)
        end
    end
end

function Enemigo:onUpdate()
    F.set(F.tr(self), "position", F.add(F.get(F.tr(self), "position"), F.mul(F.mul(Vector3.left, self.velocidad), Time.deltaTime)))
end
Enemigo.update = Enemigo.onUpdate

function Enemigo:onCollisionEnter2D(choque)
    choque = F.wrap(choque)
    if F.truth(F.call(F.get(choque, "gameObject"), "CompareTag", "Player")) then
        self.vida = self.vida - 1
        F.pyprint(("golpe! vida=" .. F.pystr(self.vida)))
    end
end
Enemigo.on_collision_enter_2d = Enemigo.onCollisionEnter2D

return Enemigo

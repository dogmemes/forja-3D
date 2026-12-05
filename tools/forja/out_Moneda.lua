-- Generado por Forja 3D desde Moneda.java. No lo edites: cambia el archivo original.
local F = require("Forja")
local Input, Time, Debug, Mathf, Vector2, Vector3, Vector4, Quaternion, KeyCode, Random, GameObject, Physics, Physics2D, SceneManager, PlayerPrefs, Color, Application, ForceMode, ForceMode2D, Space, Screen, Camera, Math, String, Console, Coroutine =
      F.Input, F.Time, F.Debug, F.Mathf, F.Vector2, F.Vector3, F.Vector4, F.Quaternion, F.KeyCode, F.Random, F.GameObject, F.Physics, F.Physics2D, F.SceneManager, F.PlayerPrefs, F.Color, F.Application, F.ForceMode, F.ForceMode2D, F.Space, F.Screen, F.Camera, F.JMath, F.JString, F.Console, F.Coroutine
local ForjaGlobals, ForjaVM = F.Globals, F.VM

---@class Moneda : ScriptInstance
local Moneda = { properties = {
    { name = "valor", type = "int", default = 10 },
} }

function Moneda:init()
    F.setup(self)
    self.tiempo = 0
    self.historial = F.List({})
    self.conteo = F.Dict()
    RegisterEngineEvent(self, "onUpdate")
end

function Moneda:start()
    F.jprint("Moneda de " .. F.jstr(self.valor) .. " lista: " .. F.jstr(true))
    F.call(self.historial, "add", 1)
    F.call(self.historial, "add", 2)
    F.call(self.conteo, "put", "oro", 3)
    for _, x in F.iter(self.historial) do
        do
            F.jprint("x=" .. F.jstr(x))
        end
    end
    F.jprint("oro " .. F.jstr(F.call(self.conteo, "get", "oro")) .. " tamaño " .. F.jstr(F.call(self.historial, "size")) .. " " .. F.jstr(Math.max(2, 5)) .. " " .. F.jstr(String.valueOf(3.5)))
    local s = "Hola"
    F.jprint(F.jstr(F.call(s, "toUpperCase")) .. " " .. F.jstr(F.call(s, "length")) .. " " .. F.jstr(F.call(s, "charAt", 1)) .. " " .. F.jstr(F.call(s, "equals", "Hola")))
end
Moneda.Start = Moneda.start

function Moneda:onUpdate()
    self.tiempo = self.tiempo + Time.deltaTime
    F.call(F.tr(self), "Rotate", 0, 0, 90 * Time.deltaTime)
    if (self.tiempo > 0.25 and (self.tiempo - Time.deltaTime) <= 0.25) then
        F.jprint("giré " .. F.jstr(F.int((self.tiempo * 100)) / 100.0))
    end
end
Moneda.Update = Moneda.onUpdate

function Moneda:onTriggerEnter2D(otro)
    otro = F.wrap(otro)
    if F.call(otro, "CompareTag", "Player") then
        F.jprint("¡Moneda!")
        F.Destroy(F.go(self))
    end
end
Moneda.OnTriggerEnter2D = Moneda.onTriggerEnter2D

return Moneda

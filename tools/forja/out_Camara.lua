-- Generado por Forja 3D desde Camara.cpp. No lo edites: cambia el archivo original.
local F = require("Forja")
local Input, Time, Debug, Mathf, Vector2, Vector3, Vector4, Quaternion, KeyCode, Random, GameObject, Physics, Physics2D, SceneManager, PlayerPrefs, Color, Application, ForceMode, ForceMode2D, Space, Screen, Camera, Math, String, Console, Coroutine =
      F.Input, F.Time, F.Debug, F.Mathf, F.Vector2, F.Vector3, F.Vector4, F.Quaternion, F.KeyCode, F.Random, F.GameObject, F.Physics, F.Physics2D, F.SceneManager, F.PlayerPrefs, F.Color, F.Application, F.ForceMode, F.ForceMode2D, F.Space, F.Screen, F.Camera, F.JMath, F.JString, F.Console, F.Coroutine
local ForjaGlobals, ForjaVM = F.Globals, F.VM

---@class Camara : ScriptInstance
local Camara = { properties = {
    { name = "suavidad", type = "float", default = 5.0 },
    { name = "objetivo", type = "entity" },
    { name = "frames", type = "int", default = 0 },
} }

function Camara:init()
    F.setup(self)
    self.numeros = F.List({3, 1, 2})
    RegisterEngineEvent(self, "onPostUpdate")
end

function Camara:start()
    self.objetivo = GameObject.Find("Jugador")
    F.cout("Siguiendo a " .. F.cppstr(F.get(self.objetivo, "name")) .. " (" .. F.cppstr(F.call(self.numeros, "size")) .. " números)", true)
    for _, n in F.iter(self.numeros) do
        do
            F.cout("n=" .. F.cppstr(n), true)
        end
    end
    local s = "abc"
    s = s .. "def"
    F.cout(s .. " " .. F.cppstr(F.call(s, "length")) .. " " .. F.cppstr((5 > 3)) .. " " .. F.cppstr(F.idiv(7, 2)), true)
end
Camara.Start = Camara.start

function Camara:onPostUpdate()
    self.frames = self.frames + 1
    local destino = F.get(F.get(self.objetivo, "transform"), "position")
    F.set(F.tr(self), "position", Vector3.Lerp(F.get(F.tr(self), "position"), destino, self.suavidad * Time.deltaTime))
    if self.frames == 30 then
        F.cout("cámara en x>0: " .. F.cppstr((F.tern(F.get(F.get(F.tr(self), "position"), "x") > 0, function() return "sí" end, function() return "no" end))), true)
    end
end
Camara.LateUpdate = Camara.onPostUpdate

return Camara

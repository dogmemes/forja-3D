-- Generado por Forja 3D desde Cubo.bloques. No lo edites: cambia los bloques.
local F = require("Forja")
local Input, Time, Debug, Mathf, Vector2, Vector3, Vector4, Quaternion, KeyCode, Random, GameObject, Physics, Physics2D, SceneManager, PlayerPrefs, Color, Application, ForceMode, ForceMode2D, Space, Screen, Camera, Math, String, Console, Coroutine =
      F.Input, F.Time, F.Debug, F.Mathf, F.Vector2, F.Vector3, F.Vector4, F.Quaternion, F.KeyCode, F.Random, F.GameObject, F.Physics, F.Physics2D, F.SceneManager, F.PlayerPrefs, F.Color, F.Application, F.ForceMode, F.ForceMode2D, F.Space, F.Screen, F.Camera, F.JMath, F.JString, F.Console, F.Coroutine
local ForjaGlobals, ForjaVM = F.Globals, F.VM

---@class Cubo : ScriptInstance
local Cubo = { properties = {
} }

function Cubo:init()
    F.setup(self)
    RegisterEngineEvent(self, "onUpdate")
end

function Cubo:start()
    self:AlEmpezar1()
end
Cubo.Start = Cubo.start

function Cubo:onUpdate()
    self:CadaCuadro2()
end
Cubo.Update = Cubo.onUpdate

function Cubo:AlEmpezar1()
    Debug.Log("¡Hola desde los bloques de Forja!")
end

function Cubo:CadaCuadro2()
    F.call(F.tr(self), "Rotate", 0, 1, 0)
end

return Cubo

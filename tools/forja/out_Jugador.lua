-- Generado por Forja 3D desde Jugador.cs. No lo edites: cambia el archivo original.
local F = require("Forja")
local Input, Time, Debug, Mathf, Vector2, Vector3, Vector4, Quaternion, KeyCode, Random, GameObject, Physics, Physics2D, SceneManager, PlayerPrefs, Color, Application, ForceMode, ForceMode2D, Space, Screen, Camera, Math, String, Console, Coroutine =
      F.Input, F.Time, F.Debug, F.Mathf, F.Vector2, F.Vector3, F.Vector4, F.Quaternion, F.KeyCode, F.Random, F.GameObject, F.Physics, F.Physics2D, F.SceneManager, F.PlayerPrefs, F.Color, F.Application, F.ForceMode, F.ForceMode2D, F.Space, F.Screen, F.Camera, F.JMath, F.JString, F.Console, F.Coroutine
local ForjaGlobals, ForjaVM = F.Globals, F.VM

---@class Jugador : ScriptInstance
local Jugador = { properties = {
    { name = "velocidad", type = "float", default = 4, header = "Movimiento" },
    { name = "vidas", type = "int", default = 3 },
} }

do
    local S = F.statics.Jugador
    S.Estado = { Quieto = "Quieto", Corriendo = "Corriendo" }
    if S.jugadores == nil then S.jugadores = 0 end
end

function Jugador:init()
    F.setup(self)
    self.inventario = F.List({})
    self.stats = F.Dict()
    self.estado = "Quieto"
    RegisterEngineEvent(self, "onUpdate")
    self:__Awake()
end

function Jugador:__Awake()
    F.statics.Jugador.jugadores = F.statics.Jugador.jugadores + 1
end

function Jugador:start()
    self.rb = F.GetComponent(self, "Rigidbody2D")
    F.call(self.inventario, "Add", "espada")
    F.call(self.inventario, "Add", "escudo")
    F.index_set(self.stats, "fuerza", 2)
    F.call(self.stats, "Add", "magia", 5)
    Debug.Log(("Hola " .. F.str(F.go(self).name) .. ", tengo " .. F.str(self.vidas) .. " vidas, " .. F.str(F.len(self.inventario)) .. " cosas y fuerza " .. F.str(F.index(self.stats, "fuerza"))))
    local suma = 0
    do
        local i = 0
        while i < 5 do
            do
                if (math.fmod(i, 2)) == 0 then
                    goto __continue1
                end
                suma = suma + i
            end
            ::__continue1::
            i = i + 1
        end
    end
    Debug.Log("suma impares: " .. F.str(suma) .. " / " .. F.str(F.idiv(7, 2)) .. " / " .. F.str(7 / 2) .. " / " .. F.str((math.fmod(-7, 3))))
    for _, cosa in F.iter(self.inventario) do
        do
            Debug.Log("tengo " .. F.str(F.call(cosa, "ToUpper")))
        end
    end
    local texto = "  Hola Mundo  "
    Debug.Log(F.str(F.call(texto, "Trim")) .. "|" .. F.str(F.len(texto)) .. "|" .. F.str(F.call(texto, "Contains", "Mundo")) .. "|" .. (F.format(3.14159, "F2")))
    self:startCoroutine(function() return self:Parpadear(2) end)
    local mayores = F.List({5, 1, 8, 3})
    F.call(mayores, "Sort")
    Debug.Log("ordenados: " .. F.str(String.Join(",", mayores)) .. " max " .. F.str(Mathf.Max(3, 9)) .. " clamp " .. F.str(Mathf.Clamp(15, 0, 10)))
    local __s3 = self.vidas
    repeat
        if F.eq(__s3, 1) then
            Debug.Log("una")
            break
        elseif F.eq(__s3, 3) then
            Debug.Log("tres")
            break
        else
            Debug.Log("otra")
            break
        end
    until true
    do
        local __ok, __err = pcall(function()
            local arr = F.Array(2, 0)
            F.index_set(arr, 5, 1)
        end)
        if not __ok then
            local e = F.exception(__err)
            Debug.Log("Error capturado")
        end
    end
    Debug.Log("jugadores: " .. F.str(F.statics.Jugador.jugadores) .. " estado " .. F.str(self.estado))
end
Jugador.Start = Jugador.start

function Jugador:Parpadear(veces)
    do
        local i = 0
        while i < veces do
            do
                F.yield(F.WaitForSeconds(0.5))
                Debug.Log("parpadeo " .. F.str((i + 1)))
            end
            i = i + 1
        end
    end
end

function Jugador:onUpdate()
    local h = Input.GetAxis("Horizontal")
    F.call(F.tr(self), "Translate", (h * self.velocidad) * Time.deltaTime, 0, 0)
    if Input.GetKeyDown(KeyCode.Space) then
        F.set(self.rb, "velocity", Vector2(F.get(F.get(self.rb, "velocity"), "x"), 7))
    end
    if Input.GetKeyDown(KeyCode.E) then
        local b = F.Instantiate("Moneda", F.add(F.get(F.tr(self), "position"), F.mul(Vector3.right, 2)), Quaternion.identity)
        Debug.Log("creé " .. F.str(F.get(b, "name")))
    end
end
Jugador.Update = Jugador.onUpdate

function Jugador:onCollisionEnter2D(col)
    col = F.wrap(col)
    if F.call(F.get(col, "gameObject"), "CompareTag", "enemigo") then
        self.vidas = self.vidas - 1
        Debug.Log("¡Auch! me quedan " .. F.str(self.vidas))
        if self.vidas <= 0 then
            F.Destroy(F.go(self))
        end
    end
end
Jugador.OnCollisionEnter2D = Jugador.onCollisionEnter2D

function Jugador:Doble(x)
    do return x * 2 end
end

return Jugador

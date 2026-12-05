-- Generado por Forja 3D desde Heroe.bloques. No lo edites: cambia los bloques.
local F = require("Forja")
local Input, Time, Debug, Mathf, Vector2, Vector3, Vector4, Quaternion, KeyCode, Random, GameObject, Physics, Physics2D, SceneManager, PlayerPrefs, Color, Application, ForceMode, ForceMode2D, Space, Screen, Camera, Math, String, Console, Coroutine =
      F.Input, F.Time, F.Debug, F.Mathf, F.Vector2, F.Vector3, F.Vector4, F.Quaternion, F.KeyCode, F.Random, F.GameObject, F.Physics, F.Physics2D, F.SceneManager, F.PlayerPrefs, F.Color, F.Application, F.ForceMode, F.ForceMode2D, F.Space, F.Screen, F.Camera, F.JMath, F.JString, F.Console, F.Coroutine
local ForjaGlobals, ForjaVM = F.Globals, F.VM

---@class Heroe : ScriptInstance
local Heroe = { properties = {
} }

function Heroe:init()
    F.setup(self)
    RegisterEngineEvent(self, "onUpdate")
    self:__Awake()
end

function Heroe:__Awake()
    self.rb = F.GetComponent(self, "Rigidbody2D")
end

function Heroe:start()
    self:AlEmpezar1()
    self:startCoroutine(function() return self:Repetir(0.5, "Cada5") end)
end
Heroe.Start = Heroe.start

function Heroe:onUpdate()
    self:CadaCuadro2()
    if Input.GetKeyDown(KeyCode.Space) then
        self:AlPulsarEspacio3()
    end
end
Heroe.Update = Heroe.onUpdate

function Heroe:onCollisionEnter2D(choque)
    choque = F.wrap(choque)
    local otro = F.get(choque, "gameObject")
    if (F.eq(F.get(otro, "tag"), "Moneda") or F.eq(F.get(otro, "name"), "Moneda")) then
        self:AlTocar4(otro)
    end
end
Heroe.OnCollisionEnter2D = Heroe.onCollisionEnter2D

function Heroe:onTriggerEnter2D(col)
    col = F.wrap(col)
    local otro = F.get(col, "gameObject")
    if (F.eq(F.get(otro, "tag"), "Moneda") or F.eq(F.get(otro, "name"), "Moneda")) then
        self:AlTocar4(otro)
    end
end
Heroe.OnTriggerEnter2D = Heroe.onTriggerEnter2D

function Heroe:AlEmpezar1()
    Debug.Log("¡Empieza el juego!")
    ForjaGlobals.Set("puntos", 0)
    local vueltas = 0
    do
        local i1 = 0
        while i1 < 3 do
            do
                vueltas = vueltas + 1
            end
            i1 = i1 + 1
        end
    end
    Debug.Log(("vueltas: " .. F.str(vueltas)))
    if (vueltas > 2) then
        Debug.Log("más de 2")
    else
        Debug.Log("pocas")
    end
    self:Saludar(7)
    ForjaVM.Broadcast("empezar")
end

function Heroe:CadaCuadro2()
    do
        local h = Input.GetAxisRaw("Horizontal")
        F.set(self.rb, "velocity", Vector2(h * 5, F.get(F.get(self.rb, "velocity"), "y")))
    end
end

function Heroe:AlPulsarEspacio3()
    F.set(self.rb, "velocity", Vector2(F.get(F.get(self.rb, "velocity"), "x"), 6))
    Debug.Log("salto")
end

function Heroe:AlTocar4(otro)
    ForjaGlobals.Add("puntos", 1)
    F.Destroy(otro, 0)
    Debug.Log(("puntos: " .. F.str(ForjaGlobals.Num("puntos"))))
end

function Heroe:Cada5()
    F.yield(F.WaitForSeconds(0.1))
    Debug.Log("tic")
end

function Heroe:Saludar(valor, valor2, valor3)
    if valor == nil then valor = 0 end
    if valor2 == nil then valor2 = 0 end
    if valor3 == nil then valor3 = 0 end
    Debug.Log(("hola con " .. F.str(valor)))
end

function Heroe:AlRecibir_empezar(valor)
    Debug.Log("recibí empezar")
    do
        local p2 = F.get(F.tr(self), "position")
        F.set(p2, "x", F.add(F.get(p2, "x"), 1))
        F.set(F.tr(self), "position", p2)
    end
end

function Heroe:Repetir(s, metodo)
    while true do
        do
            F.yield(F.WaitForSeconds(s))
            self:startCoroutine(metodo)
        end
    end
end

return Heroe

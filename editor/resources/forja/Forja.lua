-- Forja 3D - Forja.lua: la parte "Unity" de los scripts escritos en C#, Python, Java o C++.
-- Los scripts que genera ForjaLang hacen  local F = require("Forja")  y usan estos nombres:
-- transform, gameObject, Input.GetKey, Time.deltaTime, Debug.Log, GetComponent<Rigidbody2D>(), Mathf...
-- Todo se traduce a la API Lua del motor (que ya tiene los nombres de Unity en minúscula).
-- Código propio de Forja 3D (licencia MIT, como el motor).

local F = {}
local unpack_ = table.unpack or unpack

local function lowerFirst(s) return (s:gsub("^%u", string.lower)) end
local function upperFirst(s) return (s:gsub("^%l", string.upper)) end

-- ============================================================ clases y estáticos
F.statics = setmetatable({}, { __index = function(t, k) local v = {}; rawset(t, k, v); return v end })
local classes = {}
function F.class(name) local c = classes[name]; if not c then c = {}; classes[name] = c end return c end

-- ============================================================ proxies: objetos del motor con nombres de Unity
local PROXY = {}
local function isProxy(x) return type(x) == "table" and rawget(x, PROXY) ~= nil end
local function unwrap(x) if isProxy(x) then return rawget(x, PROXY) end return x end
F.unwrap = unwrap

local function unwrapArgs(...)
  local n = select("#", ...)
  if n == 0 then return end
  local a = { ... }
  for i = 1, n do a[i] = unwrap(a[i]) end
  return unpack_(a, 1, n)
end

local function try(f, ...) local ok, v = pcall(f, ...); if ok then return v end return nil end
local function rawField(raw, k) return try(function() return raw[k] end) end

local wrap   -- adelante

-- Nombres de Unity que en el motor se llaman distinto, por tipo de objeto
local ALIASES = {
  any = { velocity = "linearVelocity", drag = "linearDamping", angularDrag = "angularDamping", localScale = "scale", localPosition = "position",
    localRotation = "rotation", isActiveAndEnabled = "activeInHierarchy", activeSelf = "activeSelf" },
}

local function wrapResult(v) if type(v) == "userdata" or (type(v) == "table" and rawget(v, "__engine") and rawget(v, "entity")) then return wrap(v) end return v end

local function genericIndex(p, k)
  local raw = rawget(p, PROXY)
  local kind = rawget(p, "__kind")
  local special = kind and F.kinds[kind] and F.kinds[kind][k]
  if special ~= nil then
    if type(special) == "function" then return special(p, raw) end
    return special
  end
  local common = F.kinds.common[k]
  if common then return common(p, raw) end
  local alias = ALIASES.any[k]
  local names = { alias, k, lowerFirst(k) }
  for _, nm in ipairs(names) do
    if nm then
      local v = rawField(raw, nm)
      if v ~= nil then
        if type(v) == "function" then return function(_, ...) return wrapResult(v(raw, unwrapArgs(...))) end end
        return wrapResult(v)
      end
    end
  end
  return nil
end

local function genericNewIndex(p, k, v)
  local raw = rawget(p, PROXY)
  local kind = rawget(p, "__kind")
  local setters = kind and F.setters[kind]
  if setters and setters[k] then return setters[k](p, raw, unwrap(v)) end
  if F.setters.common[k] then return F.setters.common[k](p, raw, unwrap(v)) end
  local alias = ALIASES.any[k]
  for _, nm in ipairs({ alias, k, lowerFirst(k) }) do
    if nm and pcall(function() raw[nm] = unwrap(v) end) then return end
  end
  error("No se puede cambiar '" .. tostring(k) .. "'", 2)
end

local proxyMeta = { __index = genericIndex, __newindex = genericNewIndex,
  __eq = function(a, b) return F.sameObject(a, b) end,
  __tostring = function(p) local raw = rawget(p, PROXY); local n = rawField(raw, "name"); return n and tostring(n) or tostring(raw) end }

local function makeProxy(raw, kind)
  return setmetatable({ [PROXY] = raw, __kind = kind }, proxyMeta)
end

function F.sameObject(a, b)
  local ra, rb = unwrap(a), unwrap(b)
  if ra == rb then return true end
  local ea, eb = rawField(ra, "entity"), rawField(rb, "entity")
  return ea ~= nil and ea == eb
end

-- de qué tipo es un objeto del motor (por sus métodos)
local function detectKind(raw)
  if rawField(raw, "applyLinearImpulseToCenter") then return "Rigidbody2D" end
  if rawField(raw, "applyImpulse") and rawField(raw, "createSphereCollider") then return "Rigidbody" end
  if rawField(raw, "relativeVelocity") ~= nil and rawField(raw, "contactCount") ~= nil then return "Collision" end
  if rawField(raw, "isTrigger") ~= nil and rawField(raw, "attachedRigidbody") ~= nil then return "Collider" end
  if rawField(raw, "getRigidbody2D") then return "GameObject" end
  return nil
end

wrap = function(x, kind)
  if x == nil or isProxy(x) then return x end
  local tx = type(x)
  if tx == "userdata" or (tx == "table" and rawget(x, "__engine")) then
    kind = kind or detectKind(x)
    if not kind and rawField(x, "entity") == nil then return x end   -- Vector3, Quaternion...: tal cual
    return makeProxy(x, kind or "Component")
  end
  return x
end
F.wrap = wrap

-- ------------------------------------------------------------ GameObject y Transform
local function goOf(raw)
  -- cualquier componente o script -> su GameObject del motor
  if type(raw) == "table" and raw.gameObject and not isProxy(raw) then return raw.gameObject end
  local g = rawField(raw, "gameObject"); if g then return g end
  if rawField(raw, "getRigidbody2D") then return raw end
  local sc, en = rawField(raw, "scene"), rawField(raw, "entity")
  if sc and en and GameObject then return GameObject(sc, en) end
  return raw
end

function F.goProxy(raw) if raw == nil then return nil end return makeProxy(goOf(unwrap(raw)), "GameObject") end
function F.trProxy(raw) if raw == nil then return nil end return makeProxy(goOf(unwrap(raw)), "Transform") end

F.instances = setmetatable({}, { __mode = "k" })
function F.setup(self)
  rawset(self, "__fgo", nil); rawset(self, "__ftr", nil)
  F.instances[self] = true
end
function F.go(self)
  local g = rawget(self, "__fgo")
  if not g then g = makeProxy(self.gameObject, "GameObject"); rawset(self, "__fgo", g) end
  return g
end
function F.tr(self)
  local t = rawget(self, "__ftr")
  if not t then t = makeProxy(self.gameObject, "Transform"); rawset(self, "__ftr", t) end
  return t
end

local function v3(x, y, z) return Vector3(x or 0, y or 0, z or 0) end
local function vecArgs(a, b, c)
  if type(a) == "number" then return a, b or 0, c or 0 end
  if a == nil then return 0, 0, 0 end
  return a.x or 0, a.y or 0, (rawField(a, "z") or 0)
end

local function compByName(go, name)
  if name == "Transform" then return makeProxy(go, "Transform") end
  if name == "GameObject" then return makeProxy(go, "GameObject") end
  if name == "Rigidbody2D" then local ok, c = pcall(function() return go:getComponent("Rigidbody2D") end); return ok and c and makeProxy(c, "Rigidbody2D") or nil end
  if name == "Rigidbody" then local ok, c = pcall(function() return go:getComponent("Rigidbody") end); return ok and c and makeProxy(c, "Rigidbody") or nil end
  local s = try(function() return go:getScript(name) end)
  if s then return s end
  local c = try(function() return go:getComponent(name) end)
  if c then return makeProxy(c, name) end
  return nil
end

local TR = {}
local function trGo(raw) return raw end
TR.position = function(p, raw) return try(function() return raw:getWorldPosition() end) or raw.position end
TR.localPosition = function(p, raw) return raw.position end
TR.rotation = function(p, raw) return try(function() return raw:getWorldRotation() end) or raw.rotation end
TR.localRotation = function(p, raw) return raw.rotation end
TR.eulerAngles = function(p, raw) local q = raw.rotation; return Vector3(q:getPitch(), q:getYaw(), q:getRoll()) end
TR.localEulerAngles = TR.eulerAngles
TR.localScale = function(p, raw) return raw.scale end
TR.lossyScale = function(p, raw) return try(function() return raw:getWorldScale() end) or raw.scale end
TR.forward = function(p, raw) return raw.rotation * Vector3(0, 0, 1) end
TR.right = function(p, raw) return raw.rotation * Vector3(1, 0, 0) end
TR.up = function(p, raw) return raw.rotation * Vector3(0, 1, 0) end
TR.parent = function(p, raw) local pa = raw.parent; return pa and makeProxy(pa, "Transform") or nil end
TR.childCount = function(p, raw) return raw.childCount end
TR.gameObject = function(p, raw) return makeProxy(raw, "GameObject") end
TR.transform = function(p, raw) return p end
TR.Translate = function(p, raw) return function(_, a, b, c, space)
  local x, y, z = vecArgs(unwrap(a), b, c)
  if type(a) ~= "number" then space = b end
  local pos = raw.position
  if space == "Self" or space == nil and false then
    local d = raw.rotation * Vector3(x, y, z); raw.position = pos + d
  else raw.position = Vector3(pos.x + x, pos.y + y, pos.z + z) end
end end
TR.Rotate = function(p, raw) return function(_, a, b, c)
  local x, y, z = vecArgs(unwrap(a), b, c)
  raw.rotation = raw.rotation * Quaternion(x, y, z)
end end
TR.LookAt = function(p, raw) return function(_, target)
  local t = unwrap(target)
  local tp = rawField(t, "getRigidbody2D") and (try(function() return t:getWorldPosition() end) or t.position) or t
  local fwd = (tp - raw.position):normalized()
  raw.rotation = Quaternion.lookRotation(fwd)
end end
TR.GetChild = function(p, raw) return function(_, i) local c = raw:getChild(i); return c and makeProxy(c, "Transform") or nil end end
TR.Find = function(p, raw) return function(_, path) local c = raw:findChild(path); return c and makeProxy(c, "Transform") or nil end end
TR.SetParent = function(p, raw) return function(_, parent, stays) raw:setParent(goOf(unwrap(parent)), stays ~= false) end end
TR.DetachChildren = function(p, raw) return function() for _, c in ipairs(raw:getChildren()) do c:setParent(nil) end end end

local TRset = {}
TRset.position = function(p, raw, v) raw.position = v end
TRset.localPosition = TRset.position
TRset.rotation = function(p, raw, v) raw.rotation = v end
TRset.localRotation = TRset.rotation
TRset.eulerAngles = function(p, raw, v) raw:setRotation(v.x, v.y, v.z) end
TRset.localEulerAngles = TRset.eulerAngles
TRset.localScale = function(p, raw, v) if type(v) == "number" then raw:setScale(v) else raw.scale = v end end
TRset.parent = function(p, raw, v) raw.parent = v and goOf(v) or nil end

local GO = {}
GO.transform = function(p, raw) return makeProxy(raw, "Transform") end
GO.gameObject = function(p, raw) return p end
GO.activeSelf = function(p, raw) return raw.activeSelf end
GO.activeInHierarchy = function(p, raw) return raw.activeInHierarchy end
GO.SetActive = function(p, raw) return function(_, b) raw:setActive(b and true or false) end end
GO.CompareTag = function(p, raw) return function(_, t) return try(function() return raw:compareTag(t) end) or raw.tag == t end end
GO.GetComponent = function(p, raw) return function(_, name) return compByName(raw, name) end end
GO.AddComponent = function(p, raw) return function(_, name) return F.AddComponent(raw, name) end end
GO.GetComponentInChildren = function(p, raw) return function(_, name) return try(function() return raw:getScriptInChildren(name) end) or compByName(raw, name) end end
GO.GetComponentInParent = function(p, raw) return function(_, name) return try(function() return raw:getScriptInParent(name) end) or compByName(raw, name) end end
GO.SendMessage = function(p, raw) return function(_, method, ...) F.SendMessage(raw, method, ...) end end

-- los métodos y propiedades de Transform también valen en gameObject (y al revés), como atajos
local common = {}
common.gameObject = function(p, raw) return makeProxy(goOf(raw), "GameObject") end
common.transform = function(p, raw) return makeProxy(goOf(raw), "Transform") end
common.CompareTag = function(p, raw) return function(_, t) local g = goOf(raw); return try(function() return g:compareTag(t) end) or rawField(g, "tag") == t end end
common.GetComponent = function(p, raw) return function(_, name) return compByName(goOf(raw), name) end end
common.name = function(p, raw) return rawField(goOf(raw), "name") end
common.tag = function(p, raw) return rawField(goOf(raw), "tag") end

-- Rigidbody2D
local RB2 = {}
RB2.velocity = function(p, raw) return raw.linearVelocity end
RB2.linearVelocity = RB2.velocity
RB2.AddForce = function(p, raw) return function(_, f, mode)
  if mode == "Impulse" then raw:applyLinearImpulseToCenter(f, true) else raw:applyForceToCenter(f, true) end
end end
RB2.AddForceAtPosition = function(p, raw) return function(_, f, at, mode)
  if mode == "Impulse" then raw:applyLinearImpulse(f, at, true) else raw:applyForce(f, at, true) end
end end
RB2.AddTorque = function(p, raw) return function(_, t, mode) if mode == "Impulse" then raw:applyAngularImpulse(t, true) else raw:applyTorque(t, true) end end end
RB2.MovePosition = function(p, raw) return function(_, v) raw:movePosition(v) end end
RB2.MoveRotation = function(p, raw) return function(_, a) raw:moveRotation(a) end end
RB2.rotation = function(p, raw) return raw.angle end
RB2.isKinematic = function(p, raw) return raw.type == BodyType.KINEMATIC end
RB2.simulated = function(p, raw) return raw.enabled end
RB2.mass = function(p, raw) return raw:getMass() end
local RB2set = {
  velocity = function(p, raw, v) raw.linearVelocity = v end,
  linearVelocity = function(p, raw, v) raw.linearVelocity = v end,
  rotation = function(p, raw, v) raw.angle = v end,
  isKinematic = function(p, raw, v) raw.type = v and BodyType.KINEMATIC or BodyType.DYNAMIC end,
  simulated = function(p, raw, v) raw.enabled = v end,
  drag = function(p, raw, v) raw.linearDamping = v end,
}

-- Rigidbody (3D)
local RB3 = {}
RB3.velocity = function(p, raw) return raw.linearVelocity end
RB3.linearVelocity = RB3.velocity
RB3.AddForce = function(p, raw) return function(_, a, b, c, d)
  local f, mode = a, b
  if type(a) == "number" then f = Vector3(a, b, c); mode = d end
  if mode == "Impulse" then raw:applyImpulse(f)
  elseif mode == "VelocityChange" then raw.linearVelocity = raw.linearVelocity + f
  elseif mode == "Acceleration" then raw:applyForce(f * raw.mass)
  else raw:applyForce(f) end
end end
RB3.AddTorque = function(p, raw) return function(_, t, mode) if mode == "Impulse" then raw:applyAngularImpulse(t) else raw:applyTorque(t) end end end
RB3.MovePosition = function(p, raw) return function(_, v) raw:movePosition(v) end end
RB3.MoveRotation = function(p, raw) return function(_, q) raw:moveRotation(q) end end
RB3.useGravity = function(p, raw) return (raw.gravityFactor or 1) ~= 0 end
local RB3set = {
  velocity = function(p, raw, v) raw.linearVelocity = v end,
  linearVelocity = function(p, raw, v) raw.linearVelocity = v end,
  useGravity = function(p, raw, v) raw.gravityFactor = v and 1 or 0 end,
  drag = function(p, raw, v) raw.linearDamping = v end,
}

-- Collision / Collision2D / Collider
local COL = {}
COL.gameObject = function(p, raw) local g = rawField(raw, "gameObject"); return g and makeProxy(g, "GameObject") or nil end
COL.transform = function(p, raw) local g = rawField(raw, "gameObject"); return g and makeProxy(g, "Transform") or nil end
COL.rigidbody = function(p, raw) local r = rawField(raw, "rigidbody"); return r and wrap(r) or nil end
COL.attachedRigidbody = COL.rigidbody
COL.collider = function(p, raw) local c = rawField(raw, "collider"); return c and makeProxy(c, "Collider") or nil end
COL.CompareTag = function(p, raw) return function(_, t)
  local g = rawField(raw, "gameObject")
  if g then return try(function() return g:compareTag(t) end) or rawField(g, "tag") == t end
  return try(function() return raw:compareTag(t) end) or false
end end
COL.tag = function(p, raw) local g = rawField(raw, "gameObject"); return g and rawField(g, "tag") or rawField(raw, "tag") end
COL.name = function(p, raw) local g = rawField(raw, "gameObject"); return g and rawField(g, "name") end
COL.GetComponent = function(p, raw) return function(_, name) local g = rawField(raw, "gameObject"); return g and compByName(g, name) end end
COL.contacts = function(p, raw) return F.List(raw.contacts or {}) end

F.kinds = { Transform = TR, GameObject = GO, Rigidbody2D = RB2, Rigidbody = RB3, Collision = COL, Collider = COL, Component = {}, common = common }
F.setters = { Transform = TRset, GameObject = TRset, Rigidbody2D = RB2set, Rigidbody = RB3set, common = {} }
-- un gameObject también entiende position/rotation (atajo) y un transform entiende SetActive
for k, v in pairs(TR) do if GO[k] == nil then GO[k] = v end end
for k, v in pairs(GO) do if TR[k] == nil then TR[k] = v end end
GO.transform = function(p, raw) return makeProxy(raw, "Transform") end
TR.gameObject = function(p, raw) return makeProxy(raw, "GameObject") end

-- ------------------------------------------------------------ GetComponent y compañía
local function ownerGo(o)
  o = unwrap(o)
  if type(o) == "table" and o.gameObject then return o.gameObject end
  return goOf(o)
end
function F.GetComponent(o, name) return compByName(ownerGo(o), name) end
function F.GetComponentInChildren(o, name) local g = ownerGo(o); return try(function() return g:getScriptInChildren(name) end) or compByName(g, name) end
function F.GetComponentInParent(o, name) local g = ownerGo(o); return try(function() return g:getScriptInParent(name) end) or compByName(g, name) end
function F.AddComponent(o, name)
  local g = ownerGo(o)
  if name == "Rigidbody2D" then return makeProxy(g:getRigidbody2D(), "Rigidbody2D") end
  if name == "Rigidbody" then return makeProxy(g:getRigidbody(), "Rigidbody") end
  return compByName(g, name)
end
function F.SendMessage(o, method, ...)
  local g = ownerGo(o)
  local ok, list = pcall(function() return g:getScripts() end)
  if ok and list then for _, s in ipairs(list) do local f = s[method]; if type(f) == "function" then f(s, ...) end end end
end

-- ============================================================ objetos: crear, destruir, buscar
function F.Instantiate(original, a, b, c)
  original = unwrap(original)
  local r
  if a == nil then r = GameObject.instantiate(original)
  elseif b == nil then r = GameObject.instantiate(original, unwrap(a))
  else r = GameObject.instantiate(original, unwrap(a), unwrap(b) or Quaternion.IDENTITY, c and unwrap(c) or nil) end
  if type(r) == "userdata" then return makeProxy(r, "GameObject") end
  return r
end
function F.Destroy(o, t)
  if o == nil then return end
  local raw = unwrap(o)
  if rawget(o, "__kind") == "Transform" then raw = goOf(raw) end
  GameObject.destroy(raw, t)
end
function F.DontDestroyOnLoad(o) local g = ownerGo(o); if GameObject.dontDestroyOnLoad then GameObject.dontDestroyOnLoad(g) elseif DontDestroyOnLoad then DontDestroyOnLoad(g) end end
function F.FindObjectOfType(name) local r = GameObject.findObjectOfType(name); return wrap(r) end
function F.FindObjectsOfType(name) local out = F.List({}); for _, r in ipairs(GameObject.findObjectsOfType(name) or {}) do out:Add(wrap(r)) end return out end

-- ============================================================ estáticos de Unity
local function staticProxy(raw, extras)
  return setmetatable({}, {
    __index = function(t, k)
      local e = extras and extras[k]
      if e ~= nil then return e end
      if raw == nil then return nil end
      for _, nm in ipairs({ k, lowerFirst(k) }) do
        local v = rawField(raw, nm)
        if v ~= nil then
          if type(v) == "function" then return function(...) return wrapResult(v(unwrapArgs(...))) end end
          return v
        end
      end
      return nil
    end,
    __newindex = function(t, k, v) if raw then raw[lowerFirst(k)] = v end end,
    __call = extras and extras.__call,
  })
end

-- Input + KeyCode
local KEYNAMES = { Space = "SPACE", Return = "ENTER", Enter = "ENTER", Escape = "ESCAPE", Tab = "TAB", Backspace = "BACKSPACE", Delete = "DELETE",
  LeftArrow = "LEFT", RightArrow = "RIGHT", UpArrow = "UP", DownArrow = "DOWN", LeftShift = "LEFT_SHIFT", RightShift = "RIGHT_SHIFT",
  LeftControl = "LEFT_CONTROL", RightControl = "RIGHT_CONTROL", LeftAlt = "LEFT_ALT", RightAlt = "RIGHT_ALT", Insert = "INSERT", Home = "HOME", End = "END",
  PageUp = "PAGE_UP", PageDown = "PAGE_DOWN", Comma = "COMMA", Period = "PERIOD", Minus = "MINUS", Equals = "EQUAL", Slash = "SLASH" }
local MOUSEKEYS = { Mouse0 = "mouse_left", Mouse1 = "mouse_right", Mouse2 = "mouse_middle" }
F.KeyCode = setmetatable({}, { __index = function(_, k)
  if MOUSEKEYS[k] then return MOUSEKEYS[k] end
  local name = KEYNAMES[k]
  if not name then
    if k:match("^%u$") then name = k
    elseif k:match("^Alpha%d$") then name = k:sub(6)
    elseif k:match("^Keypad%d$") then name = "KP_" .. k:sub(7)
    elseif k:match("^F%d+$") then name = k
    else name = k:upper() end
  end
  return Input and Input["KEY_" .. name] or k
end })
local function key(k)
  if type(k) == "string" then
    -- "Space", "LeftArrow" (Java/C++/Python suelen escribir el nombre) -> KeyCode
    if #k > 1 and k:match("^%u") then local v = F.KeyCode[k]; if v ~= nil then return v end end
    return k:lower()
  end
  return k
end
local IN = {
  GetKey = function(k) local kk = key(k); if type(kk) == "string" and kk:find("^mouse_") then return Input.getKey(kk) end return Input.getKey(kk) end,
  GetKeyDown = function(k) return Input.getKeyDown(key(k)) end,
  GetKeyUp = function(k) return Input.getKeyUp(key(k)) end,
  GetAxis = function(n) return Input.getAxis(n) end,
  GetAxisRaw = function(n) return Input.getAxisRaw(n) end,
  GetButton = function(n) return Input.getButton(n) end,
  GetButtonDown = function(n) return Input.getButtonDown(n) end,
  GetButtonUp = function(n) return Input.getButtonUp(n) end,
  GetMouseButton = function(b) return Input.getMouseButton(b) end,
  GetMouseButtonDown = function(b) return Input.getMouseButtonDown(b) end,
  GetMouseButtonUp = function(b) return Input.getMouseButtonUp(b) end,
}
F.Input = setmetatable({}, { __index = function(_, k)
  if IN[k] then return IN[k] end
  if k == "mousePosition" then local m = Input.getMousePosition(); return Vector3(m.x, m.y, 0) end
  if k == "anyKey" then return Input.anyKey end
  if k == "anyKeyDown" then return Input.anyKeyDown end
  if k == "touchCount" then return Input.touchCount end
  local v = rawField(Input, lowerFirst(k)) or rawField(Input, k)
  if type(v) == "function" then return function(...) return v(...) end end
  return v
end })

F.Time = setmetatable({}, { __index = function(_, k)
  if Time then local v = rawField(Time, k); if v ~= nil then return v end end
  if k == "deltaTime" then return Engine.deltatime end
  if k == "time" then return Engine.gameTime end
  return nil
end, __newindex = function(_, k, v) Time[k] = v end })

local function joinArgs(...)
  local n = select("#", ...); local parts = {}
  for i = 1, n do parts[i] = F.str((select(i, ...))) end
  return table.concat(parts, " ")
end
F.Debug = {
  Log = function(...) Log.print(joinArgs(...)) end,
  LogWarning = function(...) Log.warn(joinArgs(...)) end,
  LogError = function(...) Log.error(joinArgs(...)) end,
  LogFormat = function(fmt, ...) Log.print(F.csformat(fmt, ...)) end,
  DrawLine = function() end, DrawRay = function() end, Break = function() end,
}
function F.print(...) Log.print(joinArgs(...)) end
function F.pyprint(...)
  local n = select("#", ...); local parts = {}
  for i = 1, n do parts[i] = F.pystr((select(i, ...))) end
  Log.print(table.concat(parts, " "))
end
function F.jprint(v) Log.print((F.jbuf or "") .. (v == nil and "" or F.jstr(v))); F.jbuf = nil end
function F.jwrite(v) F.jbuf = (F.jbuf or "") .. F.jstr(v) end
local coutBuf = ""
function F.cout(s, nl) coutBuf = coutBuf .. s; if nl then Log.print(coutBuf); coutBuf = "" end end
function F.printf(fmt, ...) local s = string.format((fmt:gsub("%%l", "%%")), ...); for line in (coutBuf .. s):gmatch("([^\n]*)\n") do Log.print(line) end; coutBuf = (coutBuf .. s):match("[^\n]*$") end
F.Console = { WriteLine = function(...) F.print(...) end, Write = function(...) F.cout(joinArgs(...), false) end }

-- Mathf
local M = {}
M.PI = math.pi; M.Infinity = math.huge; M.NegativeInfinity = -math.huge; M.Epsilon = 1.4e-45
M.Deg2Rad = math.pi / 180; M.Rad2Deg = 180 / math.pi
M.Abs = math.abs; M.Sqrt = math.sqrt; M.Sin = math.sin; M.Cos = math.cos; M.Tan = math.tan
M.Asin = math.asin; M.Acos = math.acos; M.Atan = math.atan; M.Atan2 = function(y, x) return math.atan(y, x) end
M.Exp = math.exp; M.Log = function(x, b) if b then return math.log(x) / math.log(b) end return math.log(x) end; M.Log10 = function(x) return math.log(x, 10) end
M.Pow = function(a, b) return a ^ b end
M.Floor = function(x) return math.floor(x) + 0.0 end; M.Ceil = function(x) return math.ceil(x) + 0.0 end
M.FloorToInt = math.floor; M.CeilToInt = math.ceil
M.Round = function(x) local f = math.floor(x); local d = x - f; if d > 0.5 or (d == 0.5 and f % 2 == 1) then f = f + 1 end return f + 0.0 end
M.RoundToInt = function(x) return math.tointeger(M.Round(x)) end
M.Sign = function(x) return x >= 0 and 1.0 or -1.0 end
M.Min = function(...) local a = { ... }; if #a == 1 and type(a[1]) == "table" then a = a[1] end; return math.min(unpack_(a)) end
M.Max = function(...) local a = { ... }; if #a == 1 and type(a[1]) == "table" then a = a[1] end; return math.max(unpack_(a)) end
M.Clamp = function(v, a, b) if v < a then return a elseif v > b then return b end return v end
M.Clamp01 = function(v) return M.Clamp(v, 0, 1) end
M.Lerp = function(a, b, t) t = M.Clamp01(t); return a + (b - a) * t end
M.LerpUnclamped = function(a, b, t) return a + (b - a) * t end
M.InverseLerp = function(a, b, v) if a == b then return 0 end return M.Clamp01((v - a) / (b - a)) end
M.MoveTowards = function(c, t, d) if math.abs(t - c) <= d then return t end return c + M.Sign(t - c) * d end
M.Repeat = function(t, l) return M.Clamp(t - math.floor(t / l) * l, 0, l) end
M.PingPong = function(t, l) t = M.Repeat(t, l * 2); return l - math.abs(t - l) end
M.SmoothStep = function(a, b, t) t = M.Clamp01(t); t = -2 * t * t * t + 3 * t * t; return b * t + a * (1 - t) end
M.Approximately = function(a, b) return math.abs(a - b) < 1e-6 end
M.DeltaAngle = function(c, t) local d = M.Repeat(t - c, 360); if d > 180 then d = d - 360 end return d end
M.LerpAngle = function(a, b, t) return a + M.DeltaAngle(a, b) * M.Clamp01(t) end
M.PerlinNoise = function(x, y) return (math.sin(x * 12.9898 + y * 78.233) * 43758.5453) % 1 end
F.Mathf = M

-- Java Math / C++ <cmath>
F.JMath = { abs = math.abs, sqrt = math.sqrt, sin = math.sin, cos = math.cos, tan = math.tan, atan = math.atan, atan2 = function(y, x) return math.atan(y, x) end,
  pow = function(a, b) return a ^ b end, floor = function(x) return math.floor(x) + 0.0 end, ceil = function(x) return math.ceil(x) + 0.0 end,
  round = function(x) return math.floor(x + 0.5) end, max = math.max, min = math.min, random = math.random, PI = math.pi, E = math.exp(1),
  exp = math.exp, log = math.log, log10 = function(x) return math.log(x, 10) end, signum = function(x) return x > 0 and 1.0 or x < 0 and -1.0 or 0.0 end,
  toRadians = function(d) return d * math.pi / 180 end, toDegrees = function(r) return r * 180 / math.pi end, hypot = function(a, b) return math.sqrt(a * a + b * b) end }
F.CPP = { abs = math.abs, fabs = math.abs, sqrt = math.sqrt, sin = math.sin, cos = math.cos, tan = math.tan, atan2 = function(y, x) return math.atan(y, x) end,
  floor = math.floor, ceil = math.ceil, pow = function(a, b) return a ^ b end, fmod = math.fmod, exp = math.exp, log = math.log,
  max = function(a, b) return math.max(a, b) end, min = function(a, b) return math.min(a, b) end, rand = function() return math.random(0, 32767) end,
  to_string = function(x) return F.str(x) end, swap = function() error("std::swap: usa a, b = b, a", 2) end, endl = "\n",
  sort = function(l, cmp) F.call(l, "sort", cmp) end, reverse = function(l) F.call(l, "Reverse") end }

-- Vectores
local function vecStatic(ctor, dims)
  local s = {
    Distance = function(a, b) return (a - b):length() end,
    Dot = function(a, b) return a:dotProduct(b) end,
    Lerp = function(a, b, t) return a:lerp(b, t) end,
    LerpUnclamped = function(a, b, t) return a:lerpUnclamped(b, t) end,
    MoveTowards = function(a, b, d) return a:moveTowards(b, d) end,
    Normalize = function(a) return a:normalized() end,
    ClampMagnitude = function(v, m) local l = v:length(); if l > m and l > 0 then return v * (m / l) end return v end,
    Angle = function(a, b) local d = a:dotProduct(b) / math.max(1e-9, a:length() * b:length()); return math.deg(math.acos(math.max(-1, math.min(1, d)))) end,
    Scale = function(a, b) return a * b end,
  }
  if dims == 3 then s.Cross = function(a, b) return a:crossProduct(b) end; s.Reflect = function(v, n) return v:reflect(n) end end
  local named = dims == 3 and { zero = { 0, 0, 0 }, one = { 1, 1, 1 }, up = { 0, 1, 0 }, down = { 0, -1, 0 }, left = { -1, 0, 0 }, right = { 1, 0, 0 }, forward = { 0, 0, 1 }, back = { 0, 0, -1 } }
    or { zero = { 0, 0 }, one = { 1, 1 }, up = { 0, 1 }, down = { 0, -1 }, left = { -1, 0 }, right = { 1, 0 } }
  return setmetatable({}, {
    __call = function(_, ...) return ctor()(...) end,
    __index = function(_, k)
      if named[k] then return ctor()(unpack_(named[k])) end
      if s[k] then return s[k] end
      return rawField(ctor(), k) or rawField(ctor(), lowerFirst(k))
    end })
end
F.Vector3 = vecStatic(function() return Vector3 end, 3)
F.Vector2 = vecStatic(function() return Vector2 end, 2)
F.Vector4 = setmetatable({}, { __call = function(_, ...) return Vector4(...) end, __index = function(_, k) return rawField(Vector4, k) or rawField(Vector4, lowerFirst(k)) end })

F.Quaternion = setmetatable({
  Euler = function(x, y, z) if type(x) ~= "number" then x, y, z = x.x, x.y, x.z end return Quaternion.euler(x, y, z, RotationOrder.YXZ) end,
  AngleAxis = function(a, axis) return Quaternion.angleAxis(a, axis) end,
  LookRotation = function(f, up) return Quaternion.lookRotation(f, up) end,
  Slerp = function(a, b, t) return Quaternion.slerp(math.max(0, math.min(1, t)), a, b, true) end,
  Lerp = function(a, b, t) return Quaternion.nlerp(math.max(0, math.min(1, t)), a, b, true) end,
  Inverse = function(q) return q:inverse() end,
  Angle = function(a, b) local d = math.min(1, math.abs(a:dot(b))); return math.deg(2 * math.acos(d)) end,
}, { __index = function(_, k) if k == "identity" then return Quaternion.IDENTITY end return rawField(Quaternion, k) or rawField(Quaternion, lowerFirst(k)) end,
  __call = function(_, ...) return Quaternion(...) end })

F.Random = {
  Range = function(a, b)
    if math.type(a) == "integer" and math.type(b) == "integer" then if b <= a then return a end return math.random(a, b - 1) end
    return a + math.random() * (b - a)
  end,
  value = nil,
}
setmetatable(F.Random, { __index = function(_, k)
  if k == "value" then return math.random() end
  if k == "insideUnitCircle" then local a = math.random() * 2 * math.pi; local r = math.sqrt(math.random()); return Vector2(math.cos(a) * r, math.sin(a) * r) end
  if k == "insideUnitSphere" then local v; repeat v = Vector3(math.random() * 2 - 1, math.random() * 2 - 1, math.random() * 2 - 1) until v:length() <= 1; return v end
  if k == "onUnitSphere" then local v; repeat v = Vector3(math.random() * 2 - 1, math.random() * 2 - 1, math.random() * 2 - 1) until v:length() > 0.01; return v:normalized() end
  if k == "rotation" then return Quaternion(math.random() * 360, math.random() * 360, math.random() * 360) end
  return nil
end })

F.ForceMode = { Force = "Force", Impulse = "Impulse", Acceleration = "Acceleration", VelocityChange = "VelocityChange" }
F.ForceMode2D = { Force = "Force", Impulse = "Impulse" }
F.Space = { Self = "Self", World = "World" }

F.GameObject = setmetatable({
  Find = function(n) local r = GameObject.find(n); return r and makeProxy(r, "GameObject") or nil end,
  FindWithTag = function(t) local r = GameObject.findWithTag(t); return r and makeProxy(r, "GameObject") or nil end,
  FindGameObjectWithTag = function(t) local r = GameObject.findWithTag(t); return r and makeProxy(r, "GameObject") or nil end,
  FindGameObjectsWithTag = function(t) local out = F.List({}); for _, r in ipairs(GameObject.findGameObjectsWithTag(t) or {}) do out:Add(makeProxy(r, "GameObject")) end return out end,
  Instantiate = F.Instantiate, Destroy = F.Destroy, FindObjectOfType = F.FindObjectOfType,
}, { __call = function(_, name) local g = GameObject(SceneManager and SceneManager.currentScene or nil); if name then g.name = name end return makeProxy(g, "GameObject") end })

F.SceneManager = staticProxy(rawget(_G, "SceneManager"), {
  LoadScene = function(n) return SceneManager.loadScene(n) end,
  GetActiveScene = function() return { name = SceneManager.currentSceneName, buildIndex = SceneManager.currentSceneId } end,
})
F.PlayerPrefs = staticProxy(rawget(_G, "PlayerPrefs"))
F.Physics = staticProxy(rawget(_G, "Physics"))
F.Physics2D = staticProxy(rawget(_G, "Physics2D"))
F.Screen = staticProxy(rawget(_G, "Screen"))
F.Camera = staticProxy(rawget(_G, "Camera"), { main = nil })
F.Application = staticProxy(rawget(_G, "Application"), {
  Quit = function() if System and System.quit then System.quit() elseif Engine and Engine.quit then Engine.quit() end end,
  targetFrameRate = 60,
})
F.Color = setmetatable({}, {
  __call = function(_, r, g, b, a) return Vector4(r or 0, g or 0, b or 0, a or 1) end,
  __index = function(_, k)
    local C = { red = { 1, 0, 0 }, green = { 0, 1, 0 }, blue = { 0, 0, 1 }, white = { 1, 1, 1 }, black = { 0, 0, 0 }, yellow = { 1, 0.92, 0.016 }, cyan = { 0, 1, 1 },
      magenta = { 1, 0, 1 }, gray = { 0.5, 0.5, 0.5 }, grey = { 0.5, 0.5, 0.5 }, clear = { 0, 0, 0, 0 } }
    local c = C[k]; if c then return Vector4(c[1], c[2], c[3], c[4] or 1) end
    return rawField(rawget(_G, "Color") or {}, k)
  end })
F.Coroutine = rawget(_G, "Coroutine")

-- ============================================================ corrutinas (yield return new WaitForSeconds(1))
function F.WaitForSeconds(s) return { __wait = "seconds", v = s } end
function F.WaitForSecondsRealtime(s) return { __wait = "real", v = s } end
function F.WaitForFixedUpdate() return { __wait = "fixed" } end
function F.WaitForEndOfFrame() return { __wait = "end" } end
function F.WaitUntil(fn) return { __wait = "until", v = fn } end
function F.WaitWhile(fn) return { __wait = "while", v = fn } end
function F.yield(x)
  if x == nil then return Coroutine.nextFrame() end
  if type(x) == "table" and x.__wait then
    local w = x.__wait
    if w == "seconds" then return Coroutine.wait(x.v) end
    if w == "real" then return Coroutine.waitRealtime(x.v) end
    if w == "fixed" then return Coroutine.waitForFixedUpdate() end
    if w == "end" then return Coroutine.waitForEndOfFrame() end
    if w == "until" then return Coroutine.waitUntil(x.v) end
    if w == "while" then return Coroutine.waitWhile(x.v) end
  end
  if type(x) == "number" then return Coroutine.wait(x) end
  return Coroutine.waitFor(x)
end

-- ============================================================ listas y diccionarios (índices desde 0, como en C#, Python, Java y C++)
local ListMT = {}
local ListMethods = {}
local function isList(x) return type(x) == "table" and getmetatable(x) == ListMT end
function F.List(t)
  local items = {}
  if isList(t) then for i = 1, #t.__i do items[i] = t.__i[i] end
  elseif type(t) == "table" then for i = 1, (t.n or #t) do items[i] = t[i] end
  elseif type(t) == "string" then for ch in t:gmatch(utf8 and utf8.charpattern or ".") do items[#items + 1] = ch end end
  return setmetatable({ __i = items }, ListMT)
end
F.toList = function(t) if t == nil then return F.List({}) end if type(t) == "table" and not isList(t) and getmetatable(t) and getmetatable(t).__dict then local l = F.List({}); for k in F.iter(t) do l:append(k) end return l end
  local l = F.List({}); for _, v in F.iter(t) do l:append(v) end return l end
function F.Array(n, fill) local items = {}; for i = 1, (n or 0) do items[i] = fill end return setmetatable({ __i = items }, ListMT) end
local function idx(l, i, forSet)
  local n = #l.__i
  if math.type(i) == "float" and i == math.floor(i) then i = math.tointeger(i) end
  if type(i) ~= "number" then error("Índice de lista no válido: " .. tostring(i), 3) end
  if i < 0 then i = n + i end
  if i < 0 or i >= n then error(("Índice fuera de rango: %d (la lista tiene %d)"):format(i, n), 3) end
  return i + 1
end
ListMT.__index = function(l, k)
  if type(k) == "number" then return l.__i[idx(l, k)] end
  local m = ListMethods[k]; if m then return m end
  if k == "Count" or k == "Length" or k == "length" then return #l.__i end
  return nil
end
ListMT.__newindex = function(l, k, v) if type(k) == "number" then l.__i[idx(l, k)] = v else rawset(l, k, v) end end
ListMT.__len = function(l) return #l.__i end
ListMT.__tostring = function(l) local p = {}; for i, v in ipairs(l.__i) do p[i] = F.repr(v) end return "[" .. table.concat(p, ", ") .. "]" end
ListMT.__concat = function(a, b) return F.str(a) .. F.str(b) end
ListMT.__eq = function(a, b) if getmetatable(a) ~= ListMT or getmetatable(b) ~= ListMT then return false end if #a.__i ~= #b.__i then return false end for i = 1, #a.__i do if not F.eq(a.__i[i], b.__i[i]) then return false end end return true end
local function addItem(l, v) l.__i[#l.__i + 1] = v end
ListMethods.Add = addItem; ListMethods.append = addItem; ListMethods.add = function(l, a, b) if b ~= nil then table.insert(l.__i, a + 1, b) else addItem(l, a) end return true end
ListMethods.push_back = addItem; ListMethods.emplace_back = addItem; ListMethods.Enqueue = addItem; ListMethods.Push = addItem; ListMethods.push = addItem; ListMethods.offer = addItem; ListMethods.addLast = addItem
ListMethods.AddRange = function(l, o) for _, v in F.iter(o) do addItem(l, v) end end; ListMethods.extend = ListMethods.AddRange; ListMethods.addAll = ListMethods.AddRange
ListMethods.Insert = function(l, i, v) table.insert(l.__i, i + 1, v) end; ListMethods.insert = function(l, i, v) if type(i) == "number" then table.insert(l.__i, math.max(1, math.min(#l.__i + 1, (i < 0 and #l.__i + i or i) + 1)), v) else table.insert(l.__i, v) end end
ListMethods.IndexOf = function(l, v) for i, x in ipairs(l.__i) do if F.eq(x, v) then return i - 1 end end return -1 end
ListMethods.indexOf = ListMethods.IndexOf
ListMethods.index = function(l, v) local i = ListMethods.IndexOf(l, v); if i < 0 then error(F.str(v) .. " no está en la lista", 2) end return i end
ListMethods.Contains = function(l, v) return ListMethods.IndexOf(l, v) >= 0 end; ListMethods.contains = ListMethods.Contains
ListMethods.Remove = function(l, v) local i = ListMethods.IndexOf(l, v); if i >= 0 then table.remove(l.__i, i + 1) return true end return false end
ListMethods.remove = function(l, v) if math.type(v) == "integer" and getmetatable(l).__java then return table.remove(l.__i, v + 1) end local ok = ListMethods.Remove(l, v); if not ok then error(F.str(v) .. " no está en la lista", 2) end end
ListMethods.RemoveAt = function(l, i) return table.remove(l.__i, idx(l, i)) end; ListMethods.erase = ListMethods.RemoveAt
ListMethods.RemoveAll = function(l, pred) local n = 0; for i = #l.__i, 1, -1 do if pred(l.__i[i]) then table.remove(l.__i, i); n = n + 1 end end return n end
ListMethods.removeIf = ListMethods.RemoveAll
ListMethods.pop = function(l, i) if i == nil then return table.remove(l.__i) end return table.remove(l.__i, idx(l, i)) end
ListMethods.pop_back = function(l) table.remove(l.__i) end; ListMethods.Pop = function(l) return table.remove(l.__i) end
ListMethods.Dequeue = function(l) return table.remove(l.__i, 1) end; ListMethods.poll = ListMethods.Dequeue; ListMethods.pop_front = ListMethods.Dequeue; ListMethods.removeFirst = ListMethods.Dequeue
ListMethods.Peek = function(l) return l.__i[#l.__i] end; ListMethods.peek = function(l) return l.__i[1] end
ListMethods.front = function(l) return l.__i[1] end; ListMethods.back = function(l) return l.__i[#l.__i] end; ListMethods.top = ListMethods.back
ListMethods.First = function(l, pred) for _, v in ipairs(l.__i) do if not pred or pred(v) then return v end end error("La lista está vacía", 2) end
ListMethods.Last = function(l) return l.__i[#l.__i] end
ListMethods.FirstOrDefault = function(l, pred) for _, v in ipairs(l.__i) do if not pred or pred(v) then return v end end return nil end
ListMethods.Clear = function(l) l.__i = {} end; ListMethods.clear = ListMethods.Clear
ListMethods.size = function(l) return #l.__i end; ListMethods.Count = function(l, pred) if not pred then return #l.__i end local n = 0; for _, v in ipairs(l.__i) do if pred(v) then n = n + 1 end end return n end
ListMethods.count = function(l, v) local n = 0; for _, x in ipairs(l.__i) do if F.eq(x, v) then n = n + 1 end end return n end
ListMethods.isEmpty = function(l) return #l.__i == 0 end; ListMethods.empty = ListMethods.isEmpty
ListMethods.get = function(l, i) return l.__i[idx(l, i)] end; ListMethods.at = ListMethods.get; ListMethods.ElementAt = ListMethods.get
ListMethods.set = function(l, i, v) l.__i[idx(l, i)] = v end
ListMethods.Reverse = function(l) local n = #l.__i; for i = 1, n // 2 do l.__i[i], l.__i[n - i + 1] = l.__i[n - i + 1], l.__i[i] end end; ListMethods.reverse = ListMethods.Reverse
local function sortList(l, cmp, rev)
  local f
  if cmp then
    f = function(a, b) local r = cmp(a, b); if type(r) == "number" then return r < 0 end return r end
  else f = function(a, b) return a < b end end
  table.sort(l.__i, function(a, b) if rev then return f(b, a) end return f(a, b) end)
end
ListMethods.Sort = function(l, cmp) sortList(l, cmp) end
ListMethods.sort = function(l, key, reverse) if type(key) == "function" and debug and debug.getinfo and debug.getinfo(key, "u").nparams == 1 then table.sort(l.__i, function(a, b) if reverse then return key(b) < key(a) end return key(a) < key(b) end) else sortList(l, key, reverse) end end
ListMethods.ToArray = function(l) return F.List(l) end; ListMethods.ToList = ListMethods.ToArray; ListMethods.copy = ListMethods.ToArray
ListMethods.Where = function(l, f) local o = F.List({}); for _, v in ipairs(l.__i) do if f(v) then addItem(o, v) end end return o end
ListMethods.Select = function(l, f) local o = F.List({}); for _, v in ipairs(l.__i) do addItem(o, f(v)) end return o end
ListMethods.Any = function(l, f) for _, v in ipairs(l.__i) do if not f or f(v) then return true end end return false end
ListMethods.All = function(l, f) for _, v in ipairs(l.__i) do if not f(v) then return false end end return true end
ListMethods.Sum = function(l, f) local s = 0; for _, v in ipairs(l.__i) do s = s + (f and f(v) or v) end return s end
ListMethods.Max = function(l, f) local m; for _, v in ipairs(l.__i) do local x = f and f(v) or v; if m == nil or x > m then m = x end end return m end
ListMethods.Min = function(l, f) local m; for _, v in ipairs(l.__i) do local x = f and f(v) or v; if m == nil or x < m then m = x end end return m end
ListMethods.Average = function(l, f) if #l.__i == 0 then return 0 end return ListMethods.Sum(l, f) / #l.__i end
ListMethods.OrderBy = function(l, f) local o = F.List(l); table.sort(o.__i, function(a, b) return f(a) < f(b) end) return o end
ListMethods.OrderByDescending = function(l, f) local o = F.List(l); table.sort(o.__i, function(a, b) return f(a) > f(b) end) return o end
ListMethods.ForEach = function(l, f) for _, v in ipairs(l.__i) do f(v) end end; ListMethods.forEach = ListMethods.ForEach
ListMethods.Find = function(l, f) for _, v in ipairs(l.__i) do if f(v) then return v end end return nil end
ListMethods.FindIndex = function(l, f) for i, v in ipairs(l.__i) do if f(v) then return i - 1 end end return -1 end
ListMethods.Exists = ListMethods.Any
ListMethods.Distinct = function(l) local o, seen = F.List({}), {}; for _, v in ipairs(l.__i) do if not seen[v] then seen[v] = true; addItem(o, v) end end return o end
ListMethods.Take = function(l, n) local o = F.List({}); for i = 1, math.min(n, #l.__i) do addItem(o, l.__i[i]) end return o end
ListMethods.Skip = function(l, n) local o = F.List({}); for i = n + 1, #l.__i do addItem(o, l.__i[i]) end return o end
ListMethods.Join = function(l, sep) return F.joinList(sep, l) end
ListMethods.begin = function(l) return 0 end; ListMethods["end"] = function(l) return #l.__i end
ListMethods.toString = function(l) return tostring(l) end; ListMethods.ToString = ListMethods.toString
ListMethods.equals = function(a, b) return a == b end; ListMethods.Equals = ListMethods.equals
ListMethods.length = function(l) return #l.__i end; ListMethods.resize = function(l, n, v) while #l.__i < n do addItem(l, v or 0) end while #l.__i > n do table.remove(l.__i) end end
ListMethods.CopyTo = function(l, other) for i, v in ipairs(l.__i) do other.__i[i] = v end end
-- conjuntos (HashSet / set de Python): una lista que no repite
ListMethods.discard = function(l, v) ListMethods.Remove(l, v) end
function F.toSet(t) local o = F.List({}); getmetatable(o); for _, v in F.iter(t or {}) do if not ListMethods.Contains(o, v) then addItem(o, v) end end return o end

local DictMT = { __dict = true }
local DictMethods = {}
local function nkey(k) if math.type(k) == "float" and k == math.floor(k) then return math.tointeger(k) end return k end
function F.Dict(pairs_)
  local d = setmetatable({ __k = {}, __v = {} }, DictMT)
  if type(pairs_) == "table" and not isList(pairs_) and getmetatable(pairs_) ~= DictMT then for _, pr in ipairs(pairs_) do DictMethods.set(d, pr[1], pr[2]) end
  elseif getmetatable(pairs_) == DictMT then for _, k in ipairs(pairs_.__k) do DictMethods.set(d, k, pairs_.__v[k]) end end
  return d
end
DictMT.__index = function(d, k)
  local m = DictMethods[k]; if m then return m end
  if k == "Count" then return #d.__k end
  if k == "Keys" then return F.List(d.__k) end
  if k == "Values" then local o = F.List({}); for _, kk in ipairs(d.__k) do addItem(o, d.__v[kk]) end return o end
  return nil
end
DictMT.__len = function(d) return #d.__k end
DictMT.__tostring = function(d) local p = {}; for _, k in ipairs(d.__k) do p[#p + 1] = F.repr(k) .. ": " .. F.repr(d.__v[k]) end return "{" .. table.concat(p, ", ") .. "}" end
DictMT.__concat = function(a, b) return F.str(a) .. F.str(b) end
function DictMethods.set(d, k, v) k = nkey(k); if d.__v[k] == nil then d.__k[#d.__k + 1] = k end; if v == nil then v = F.NIL end d.__v[k] = v end
function DictMethods.get(d, k, def) k = nkey(k); local v = d.__v[k]; if v == nil then return def end if v == F.NIL then return nil end return v end
DictMethods.Add = function(d, k, v) if d.__v[nkey(k)] ~= nil then error("La clave ya existe: " .. F.str(k), 2) end DictMethods.set(d, k, v) end
DictMethods.put = DictMethods.set; DictMethods.insert = function(d, pr) DictMethods.set(d, pr[0], pr[1]) end
DictMethods.ContainsKey = function(d, k) return d.__v[nkey(k)] ~= nil end; DictMethods.containsKey = DictMethods.ContainsKey; DictMethods.count = function(d, k) return d.__v[nkey(k)] ~= nil and 1 or 0 end
DictMethods.ContainsValue = function(d, v) for _, k in ipairs(d.__k) do if F.eq(d.__v[k], v) then return true end end return false end
DictMethods.Remove = function(d, k) k = nkey(k); if d.__v[k] == nil then return false end d.__v[k] = nil; for i, kk in ipairs(d.__k) do if kk == k then table.remove(d.__k, i) break end end return true end
DictMethods.remove = DictMethods.Remove; DictMethods.erase = DictMethods.Remove
DictMethods.pop = function(d, k, def) local v = DictMethods.get(d, k, def); DictMethods.Remove(d, k); return v end
DictMethods.TryGetValue = function(d, k) local v = d.__v[nkey(k)]; return v ~= nil, v end
DictMethods.GetValueOrDefault = function(d, k, def) return DictMethods.get(d, k, def) end; DictMethods.getOrDefault = DictMethods.GetValueOrDefault
DictMethods.Clear = function(d) d.__k = {}; d.__v = {} end; DictMethods.clear = DictMethods.Clear
DictMethods.keys = function(d) return F.List(d.__k) end; DictMethods.keySet = DictMethods.keys
DictMethods.values = function(d) local o = F.List({}); for _, k in ipairs(d.__k) do addItem(o, d.__v[k]) end return o end
DictMethods.items = function(d) local o = F.List({}); for _, k in ipairs(d.__k) do addItem(o, F.List({ k, d.__v[k] })) end return o end
DictMethods.entrySet = DictMethods.items
DictMethods.size = function(d) return #d.__k end; DictMethods.isEmpty = function(d) return #d.__k == 0 end; DictMethods.empty = DictMethods.isEmpty
DictMethods.update = function(d, o) for _, k in ipairs(o.__k) do DictMethods.set(d, k, o.__v[k]) end end
DictMethods.setdefault = function(d, k, v) if d.__v[nkey(k)] == nil then DictMethods.set(d, k, v) end return DictMethods.get(d, k) end
DictMethods.find = function(d, k) return d.__v[nkey(k)] ~= nil and k or nil end
F.NIL = setmetatable({}, { __tostring = function() return "None" end })

-- ============================================================ operaciones que dependen del tipo
function F.len(x)
  if x == nil then error("No se puede medir el largo de null", 2) end
  if type(x) == "string" then return utf8 and utf8.len(x) or #x end
  if isList(x) then return #x.__i end
  if getmetatable(x) == DictMT then return #x.__k end
  local ok, n = pcall(function() return #x end)
  if ok then return n end
  return 0
end
function F.index(o, i)
  if isList(o) then return o.__i[idx(o, i)] end
  if getmetatable(o) == DictMT then
    local v = o.__v[nkey(i)]
    if v == nil then error("No existe la clave " .. F.repr(i), 2) end
    if v == F.NIL then return nil end
    return v
  end
  if type(o) == "string" then
    local n = utf8.len(o); if i < 0 then i = n + i end
    if i < 0 or i >= n then error("Índice fuera de rango en el texto", 2) end
    local s = utf8.offset(o, i + 1); local e = utf8.offset(o, i + 2); return o:sub(s, (e or #o + 1) - 1)
  end
  if o == nil then error("No se puede usar [ ] en null", 2) end
  return unwrap(o)[i]
end
function F.index_set(o, i, v)
  if isList(o) then o.__i[idx(o, i)] = v return end
  if getmetatable(o) == DictMT then DictMethods.set(o, i, v) return end
  unwrap(o)[i] = v
end
function F.del(o, i) if isList(o) then table.remove(o.__i, idx(o, i)) elseif getmetatable(o) == DictMT then DictMethods.Remove(o, i) end end
function F.slice(o, a, b)
  local n = F.len(o)
  a = a or 0; b = b or n
  if a < 0 then a = math.max(0, n + a) end
  if b < 0 then b = n + b end
  b = math.min(b, n)
  if type(o) == "string" then if a >= b then return "" end local s = utf8.offset(o, a + 1); local e = utf8.offset(o, b + 1); return o:sub(s, (e or #o + 1) - 1) end
  local r = F.List({}); for i = a + 1, b do addItem(r, o.__i[i]) end return r
end
function F.iter(x)
  if x == nil then error("No se puede recorrer null", 2) end
  if isList(x) then return ipairs(x.__i) end
  if getmetatable(x) == DictMT then local i = 0; return function() i = i + 1; local k = x.__k[i]; if k ~= nil then return i, k end end end
  if type(x) == "string" then local list = F.List(x); return ipairs(list.__i) end
  if type(x) == "function" then return function() local v = x(); if v ~= nil then return true, v end end end
  if type(x) == "table" then return ipairs(x) end
  error("No se puede recorrer: " .. type(x), 2)
end
function F.unpack(v) if isList(v) then return unpack_(v.__i) end if type(v) == "table" then return unpack_(v) end return v end
function F.contains(c, v)
  if type(c) == "string" then return c:find(F.str(v), 1, true) ~= nil end
  if isList(c) then return ListMethods.Contains(c, v) end
  if getmetatable(c) == DictMT then return c.__v[nkey(v)] ~= nil end
  return false
end
function F.truth(v)
  if v == nil or v == false then return false end
  if isList(v) then return #v.__i > 0 end
  if v == F.NIL then return false end
  if v == 0 or v == "" then return false end
  if isList(v) then return #v.__i > 0 end
  if getmetatable(v) == DictMT then return #v.__k > 0 end
  return true
end
function F.pyor(a, bf) if F.truth(a) then return a end return bf() end
function F.tern(c, a, b) if c then return a() end return b() end
function F.coalesce(a, b) if a == nil or a == F.NIL then return b end return a end
function F.isnull(a)
  if a == nil or a == F.NIL then return true end
  if isProxy(a) then local raw = rawget(a, PROXY); local ex = rawField(raw, "exists"); if ex == false then return true end end
  return false
end
function F.eq(a, b)
  if a == b then return true end
  if F.isnull(a) and F.isnull(b) then return true end
  if isProxy(a) or isProxy(b) then return F.sameObject(a, b) end
  local ta, tb = type(a), type(b)
  if ta == "number" and tb == "number" then return a == b end
  return false
end
function F.add(a, b)
  local ta, tb = type(a), type(b)
  if ta == "number" and tb == "number" then return a + b end
  if ta == "string" or tb == "string" then return F.str(a) .. F.str(b) end
  if isList(a) and isList(b) then local r = F.List(a); for _, v in ipairs(b.__i) do addItem(r, v) end return r end
  return a + b
end
function F.sub(a, b) return a - b end
function F.pow(a, b)
  if math.type(a) == "integer" and math.type(b) == "integer" and b >= 0 then local r = 1; for _ = 1, b do r = r * a end return r end
  return a ^ b
end
function F.mul(a, b)
  local ta, tb = type(a), type(b)
  if ta == "string" and tb == "number" then return a:rep(b) end
  if isList(a) and tb == "number" then local r = F.List({}); for _ = 1, b do for _, v in ipairs(a.__i) do addItem(r, v) end end return r end
  return a * b
end
function F.div(a, b)
  if math.type(a) == "integer" and math.type(b) == "integer" then return F.idiv(a, b) end
  return a / b
end
function F.idiv(a, b) if b == 0 then error("División por cero", 2) end local q = a / b; q = q >= 0 and math.floor(q) or math.ceil(q); return math.tointeger(q) or q end
function F.floordiv(a, b) if b == 0 then error("División por cero", 2) end return a // b end

-- ============================================================ textos
local function fmtNum(v)
  if math.type(v) == "integer" then return tostring(v) end
  if v ~= v then return "NaN" end
  if v == math.huge then return "Infinity" elseif v == -math.huge then return "-Infinity" end
  if v == math.floor(v) and math.abs(v) < 1e15 then return string.format("%d", v) end
  local s = string.format("%.7g", v)
  if s:find("e") then return s end
  return s
end
function F.str(v)
  local t = type(v)
  if t == "string" then return v end
  if t == "nil" then return F.pyMode and "None" or "" end
  if t == "boolean" then return F.pyMode and (v and "True" or "False") or (v and "True" or "False") end
  if t == "number" then return fmtNum(v) end
  if isProxy(v) then return tostring(v) end
  return tostring(v)
end
function F.pystr(v)
  if v == nil or v == F.NIL then return "None" end
  if type(v) == "boolean" then return v and "True" or "False" end
  if math.type(v) == "float" then if v == math.floor(v) and math.abs(v) < 1e16 then return string.format("%.1f", v) end local s = string.format("%.15g", v); if tonumber(s) ~= v then s = string.format("%.17g", v) end return s end
  return F.str(v)
end
function F.jstr(v)
  if v == nil then return "null" end
  if type(v) == "boolean" then return tostring(v) end
  if math.type(v) == "float" then if v == math.floor(v) and math.abs(v) < 1e7 then return string.format("%.1f", v) end return string.format("%.7g", v) end
  return F.str(v)
end
function F.cppstr(v)
  if type(v) == "boolean" then return v and "1" or "0" end
  if math.type(v) == "float" then if v == math.floor(v) and math.abs(v) < 1e6 then return string.format("%d", v) end return string.format("%.6g", v) end
  return F.str(v)
end
function F.repr(v) if type(v) == "string" then return "'" .. v .. "'" end return F.pystr(v) end
function F.int(v)
  if type(v) == "string" then local n = tonumber(v); if not n then error("No es un número entero: '" .. v .. "'", 2) end v = n end
  if type(v) == "boolean" then return v and 1 or 0 end
  local q = v >= 0 and math.floor(v) or math.ceil(v)
  return math.tointeger(q) or q
end
function F.float(v) if type(v) == "string" then local n = tonumber(v); if not n then error("No es un número: '" .. v .. "'", 2) end return n + 0.0 end return v + 0.0 end
function F.format(v, fmt)   -- $"{x:F2}"  /  f"{x:.2f}"
  if fmt == nil or fmt == "" then return F.str(v) end
  local d = fmt:match("^[Ff](%d*)$"); if d then return string.format("%." .. (d ~= "" and d or "2") .. "f", v) end
  d = fmt:match("^[Nn](%d*)$"); if d then local s = string.format("%." .. (d ~= "" and d or "2") .. "f", v); local int, dec = s:match("^(%-?%d+)(.*)$"); int = int:reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^(%-?),", "%1"); return int .. dec end
  d = fmt:match("^[Dd](%d*)$"); if d then return string.format("%0" .. (d ~= "" and d or "1") .. "d", math.floor(v)) end
  d = fmt:match("^[Pp](%d*)$"); if d then return string.format("%." .. (d ~= "" and d or "0") .. "f", v * 100) .. "%" end
  d = fmt:match("^%.(%d+)f$"); if d then return string.format("%." .. d .. "f", v) end
  d = fmt:match("^0*(%d+)d$"); if d then return string.format("%0" .. d .. "d", math.floor(v)) end
  if fmt == "d" then return string.format("%d", math.floor(v)) end
  if fmt:match("^,") then return F.format(v, "N" .. (fmt:match("%.(%d+)") or "0")) end
  if fmt == "%" then return string.format("%.0f%%", v * 100) end
  local pad = fmt:match("^>(%d+)$"); if pad then return string.rep(" ", tonumber(pad) - #F.str(v)) .. F.str(v) end
  pad = fmt:match("^<(%d+)$"); if pad then return F.str(v) .. string.rep(" ", tonumber(pad) - #F.str(v)) end
  return F.str(v)
end
function F.csformat(fmt, ...)   -- string.Format("{0} {1:F2}", a, b)
  local args = { ... }
  return (fmt:gsub("{(%d+):?([^}]*)}", function(i, f) return F.format(args[tonumber(i) + 1], f ~= "" and f or nil) end))
end
function F.pyformat(fmt, args)   -- "%d puntos" % (10,)
  local list = isList(args) and args.__i or { args }
  local i = 0
  return (fmt:gsub("%%([%-%+ 0#]*%d*%.?%d*)([sdifgxXeEc%%])", function(flags, c)
    if c == "%" then return "%" end
    i = i + 1; local v = list[i]
    if c == "s" then return string.format("%" .. flags .. "s", F.str(v)) end
    if c == "d" or c == "i" then return string.format("%" .. flags .. "d", math.floor(v)) end
    return string.format("%" .. flags .. c, v)
  end))
end
function F.joinList(sep, l) local p = {}; for i, v in F.iter(l) do p[#p + 1] = F.str(v) end return table.concat(p, sep) end
function F.chr(n) return utf8.char(n) end
function F.StringBuilder(s)
  local b = { parts = { s or "" } }
  b.Append = function(self, x) self.parts[#self.parts + 1] = F.str(x); return self end
  b.append = b.Append
  b.AppendLine = function(self, x) self.parts[#self.parts + 1] = F.str(x or "") .. "\n"; return self end
  b.ToString = function(self) return table.concat(self.parts) end
  b.toString = b.ToString
  b.Clear = function(self) self.parts = {} return self end
  return setmetatable(b, { __tostring = function(self) return table.concat(self.parts) end })
end

-- métodos de textos (los mismos nombres de C#, Java, Python y C++)
local S = {}
S.ToUpper = string.upper; S.toUpperCase = string.upper; S.upper = string.upper; S.ToLower = string.lower; S.toLowerCase = string.lower; S.lower = string.lower
S.Trim = function(s) return (s:gsub("^%s+", ""):gsub("%s+$", "")) end; S.trim = S.Trim; S.strip = S.Trim
S.TrimStart = function(s) return (s:gsub("^%s+", "")) end; S.lstrip = S.TrimStart; S.TrimEnd = function(s) return (s:gsub("%s+$", "")) end; S.rstrip = S.TrimEnd
S.Contains = function(s, x) return s:find(x, 1, true) ~= nil end; S.contains = S.Contains
S.StartsWith = function(s, x) return s:sub(1, #x) == x end; S.startsWith = S.StartsWith; S.startswith = S.StartsWith
S.EndsWith = function(s, x) return x == "" or s:sub(-#x) == x end; S.endsWith = S.EndsWith; S.endswith = S.EndsWith
S.Substring = function(s, a, n) return F.slice(s, a, n and a + n or nil) end; S.substr = S.Substring
S.substring = function(s, a, b) return F.slice(s, a, b) end
S.IndexOf = function(s, x) local i = s:find(x, 1, true); return i and (utf8.len(s:sub(1, i - 1))) or -1 end; S.indexOf = S.IndexOf
S.find = function(s, x) local r = S.IndexOf(s, x); return r end
S.Replace = function(s, a, b) return (s:gsub(a:gsub("%p", "%%%0"), (b:gsub("%%", "%%%%")))) end; S.replace = S.Replace
S.Split = function(s, sep)
  local out = F.List({})
  if sep == nil or sep == " " and false then for w in s:gmatch("%S+") do addItem(out, w) end return out end
  local pos = 1
  while true do local a, b = s:find(sep, pos, true); if not a then addItem(out, s:sub(pos)) break end addItem(out, s:sub(pos, a - 1)); pos = b + 1 end
  return out
end
S.split = function(s, sep) if sep == nil then local out = F.List({}); for w in s:gmatch("%S+") do addItem(out, w) end return out end return S.Split(s, sep) end
S.join = function(sep, list) return F.joinList(sep, list) end
S.Length = function(s) return utf8.len(s) end; S.length = S.Length; S.size = S.Length
S.charAt = function(s, i) return F.index(s, i) end; S.at = S.charAt
S.equals = function(a, b) return a == b end; S.Equals = S.equals; S.equalsIgnoreCase = function(a, b) return a:lower() == b:lower() end
S.isEmpty = function(s) return s == "" end; S.empty = S.isEmpty
S.ToString = function(s) return s end; S.toString = S.ToString; S.c_str = S.ToString
S.count = function(s, x) local n, pos = 0, 1; while true do local a, b = s:find(x, pos, true); if not a then break end n = n + 1; pos = b + 1 end return n end
S.isdigit = function(s) return s:match("^%d+$") ~= nil end; S.isalpha = function(s) return s:match("^%a+$") ~= nil end
S.capitalize = function(s) return s:sub(1, 1):upper() .. s:sub(2):lower() end; S.title = function(s) return (s:gsub("(%a)([%w]*)", function(a, b) return a:upper() .. b:lower() end)) end
S.format = function(s, ...) local args = { ... }; local i = 0; return (s:gsub("{([^}]*)}", function(f) local k, fm = f:match("^([^:]*):?(.*)$"); local v; if k == "" then i = i + 1; v = args[i] else v = args[tonumber(k) + 1] end return F.format(v, fm ~= "" and fm or nil) end)) end
S.PadLeft = function(s, n, c) return string.rep(c or " ", n - #s) .. s end; S.PadRight = function(s, n, c) return s .. string.rep(c or " ", n - #s) end
S.zfill = function(s, n) return string.rep("0", n - #s) .. s end
S.ljust = function(s, n) return s .. string.rep(" ", n - #s) end; S.rjust = function(s, n) return string.rep(" ", n - #s) .. s end
S.append = function(s, x) return s .. x end
S.ToCharArray = function(s) return F.List(s) end; S.toCharArray = S.ToCharArray
S.compareTo = function(a, b) if a < b then return -1 elseif a > b then return 1 end return 0 end

local N = {}
N.ToString = function(v, fmt) return fmt and F.format(v, fmt) or F.str(v) end; N.toString = N.ToString
N.CompareTo = function(a, b) if a < b then return -1 elseif a > b then return 1 end return 0 end; N.compareTo = N.CompareTo
N.Equals = function(a, b) return a == b end; N.equals = N.Equals
N.is_integer = function(v) return v == math.floor(v) end

-- obj.Miembro  (el generador lo usa cuando no sabe el tipo)
function F.get(o, n)
  if o == nil then error("No se puede leer '" .. n .. "' de null", 2) end
  if isProxy(o) then return o[n] end
  local t = type(o)
  if t == "string" then if n == "Length" or n == "length" then return utf8.len(o) end return S[n] end
  if t == "table" then
    local v = o[n]
    if v ~= nil then return v end
    if n == "transform" and o.gameObject then return F.tr(o) end
    if n == "gameObject" and o.gameObject then return F.go(o) end
    if (n == "name" or n == "tag") and o.gameObject then return F.go(o)[n] end
    if n == "enabled" and rawget(o, "entity") then return o.enabled end
    if n == "magnitude" and type(o.length) == "function" then return o:length() end
    return nil
  end
  if t == "userdata" then
    if n == "magnitude" then return o:length() end
    if n == "sqrMagnitude" then return o:squaredLength() end
    if n == "normalized" then return o:normalized() end
    if n == "eulerAngles" then return Vector3(o:getPitch(), o:getYaw(), o:getRoll()) end
    local v = rawField(o, n); if v ~= nil then return wrapResult(v) end
    v = rawField(o, lowerFirst(n)); if v ~= nil then return wrapResult(v) end
    return nil
  end
  return nil
end
function F.set(o, n, v)
  if o == nil then error("No se puede cambiar '" .. n .. "' de null", 2) end
  if isProxy(o) then o[n] = v return end
  if type(o) == "table" then
    if (n == "name" or n == "tag") and o.gameObject and rawget(o, n) == nil and not getmetatable(o) then F.go(o)[n] = v return end
    o[n] = v return
  end
  if type(o) == "userdata" then
    if not pcall(function() o[n] = unwrap(v) end) then o[lowerFirst(n)] = unwrap(v) end
    return
  end
  error("No se puede cambiar '" .. n .. "'", 2)
end
-- obj.Metodo(...)
function F.call(o, n, ...)
  if o == nil then error("No se puede llamar '" .. n .. "' en null", 2) end
  if isProxy(o) then local f = o[n]; if not f then error("'" .. n .. "' no existe en " .. tostring(o), 2) end return f(o, ...) end
  local t = type(o)
  if t == "string" then local f = S[n]; if not f then error("Los textos no tienen '" .. n .. "'", 2) end return f(o, ...) end
  if t == "number" then local f = N[n]; if not f then error("Los números no tienen '" .. n .. "'", 2) end return f(o, ...) end
  if t == "table" then
    local f = o[n]
    if f == nil and type(n) == "string" then
      if n == "GetComponent" or n == "CompareTag" or n == "SendMessage" then return F.go(o)[n](F.go(o), ...) end
      if (n == "ToString" or n == "toString" or n == "__str__") then return F.str(o) end
      if n == "Equals" or n == "equals" then return F.eq(o, ...) end
      f = o[lowerFirst(n)]
    end
    if type(f) ~= "function" then error("'" .. n .. "' no es una función", 2) end
    return f(o, ...)
  end
  if t == "userdata" then
    if n == "Normalize" then return o:normalize() end
    if n == "ToString" then return tostring(o) end
    local f = rawField(o, n) or rawField(o, lowerFirst(n))
    if type(f) ~= "function" then error("'" .. n .. "' no existe", 2) end
    return wrapResult(f(o, unwrapArgs(...)))
  end
  if t == "function" and (n == "Invoke" or n == "invoke" or n == "run" or n == "apply" or n == "accept" or n == "get" or n == "call") then return o(...) end
  error("No se puede llamar '" .. n .. "'", 2)
end

-- ============================================================ funciones de Python
function F.range(a, b, s)
  if b == nil then a, b = 0, a end
  s = s or 1
  local l = F.List({})
  if s > 0 then for i = a, b - 1, s do addItem(l, i) end else for i = a, b + 1, s do addItem(l, i) end end
  return l
end
function F.min(...) local a = { ... }; if #a == 1 then a = isList(a[1]) and a[1].__i or a end local m = a[1]; for i = 2, #a do if a[i] < m then m = a[i] end end return m end
function F.max(...) local a = { ... }; if #a == 1 then a = isList(a[1]) and a[1].__i or a end local m = a[1]; for i = 2, #a do if a[i] > m then m = a[i] end end return m end
function F.sum(l) local s = 0; for _, v in F.iter(l) do s = s + v end return s end
function F.round(v, d)
  if d then local m = 10 ^ d; return math.floor(v * m + 0.5) / m end
  local f = math.floor(v); local r = v - f
  if r > 0.5 or (r == 0.5 and f % 2 == 1) then f = f + 1 end
  return math.tointeger(f) or f
end
function F.sorted(l, key, rev) local o = F.toList(l); table.sort(o.__i, function(a, b) local x, y = a, b; if key then x, y = key(a), key(b) end if rev then return y < x end return x < y end) return o end
function F.reversed(l) local o = F.toList(l); ListMethods.Reverse(o); return o end
function F.enumerate(l, start) local o = F.List({}); local i = (start or 0); for _, v in F.iter(l) do addItem(o, F.List({ i, v })); i = i + 1 end return o end
function F.zip(a, b) local o = F.List({}); local la, lb = F.toList(a), F.toList(b); for i = 1, math.min(#la.__i, #lb.__i) do addItem(o, F.List({ la.__i[i], lb.__i[i] })) end return o end
function F.map(f, l) local o = F.List({}); for _, v in F.iter(l) do addItem(o, f(v)) end return o end
function F.filter(f, l) local o = F.List({}); for _, v in F.iter(l) do if f(v) then addItem(o, v) end end return o end
function F.any(l) for _, v in F.iter(l) do if F.truth(v) then return true end end return false end
function F.all(l) for _, v in F.iter(l) do if not F.truth(v) then return false end end return true end
function F.typeName(v) local t = type(v); if t == "number" then return math.type(v) == "integer" and "int" or "float" end if t == "string" then return "str" end if isList(v) then return "list" end if getmetatable(v) == DictMT then return "dict" end return t end
function F.isinstance(v, ty)
  local tn = type(ty) == "string" and ty or nil
  if tn == "int" or tn == "Integer" then return math.type(v) == "integer" end
  if tn == "float" or tn == "double" or tn == "Float" then return type(v) == "number" end
  if tn == "str" or tn == "string" or tn == "String" then return type(v) == "string" end
  if tn == "list" or tn == "List" then return isList(v) end
  if tn == "dict" then return getmetatable(v) == DictMT end
  if type(v) == "table" then
    local mt = getmetatable(v)
    while mt do
      if type(ty) == "table" and mt == ty then return true end
      if tn and classes[tn] == mt then return true end
      if tn and v.__name == tn then return true end
      local up = getmetatable(mt); mt = up and up.__index or nil
      if type(mt) ~= "table" then break end
    end
  end
  return false
end
function F.hasattr(o, n) return F.get(o, n) ~= nil end
function F.getattr(o, n, d) local v = F.get(o, n); if v == nil then return d end return v end
function F.setattr(o, n, v) F.set(o, n, v) end
function F.input() return "" end
F.pyrandom = {
  random = math.random, randint = function(a, b) return math.random(a, b) end, uniform = function(a, b) return a + math.random() * (b - a) end,
  choice = function(l) local t = isList(l) and l.__i or l; return t[math.random(1, #t)] end,
  shuffle = function(l) local t = l.__i; for i = #t, 2, -1 do local j = math.random(1, i); t[i], t[j] = t[j], t[i] end end,
  randrange = function(a, b) if b == nil then return math.random(0, a - 1) end return math.random(a, b - 1) end,
  seed = function(s) math.randomseed(s) end,
}
F.pymath = { pi = math.pi, e = math.exp(1), inf = math.huge, sqrt = math.sqrt, sin = math.sin, cos = math.cos, tan = math.tan, atan2 = function(y, x) return math.atan(y, x) end,
  floor = math.floor, ceil = math.ceil, fabs = math.abs, pow = function(a, b) return a ^ b end, log = math.log, exp = math.exp, radians = math.rad, degrees = math.deg,
  hypot = function(a, b) return math.sqrt(a * a + b * b) end, isclose = function(a, b) return math.abs(a - b) < 1e-9 end }
F.JRandom = function() return { nextInt = function(_, n) return math.random(0, n - 1) end, nextFloat = function() return math.random() end, nextDouble = function() return math.random() end, nextBoolean = function() return math.random() < 0.5 end } end
F.JString = { valueOf = F.str, format = function(fmt, ...) return string.format((fmt:gsub("%%n", "\n")), ...) end, join = function(sep, l) return F.joinList(sep, l) end,
  Format = F.csformat, IsNullOrEmpty = function(s) return s == nil or s == "" end, Join = function(sep, l) return F.joinList(sep, l) end, Empty = "" }

F.CSInt = { Parse = function(s) return F.int(s) end, parseInt = function(s) return F.int(s) end, valueOf = function(s) return F.int(s) end, MaxValue = math.maxinteger, MinValue = math.mininteger,
  MAX_VALUE = 2147483647, MIN_VALUE = -2147483648, toString = function(v) return F.str(v) end, TryParse = function(s) local n = tonumber(s); return n ~= nil, n and F.int(n) or 0 end }
F.CSFloat = { Parse = function(s) return F.float(s) end, parseFloat = function(s) return F.float(s) end, parseDouble = function(s) return F.float(s) end, valueOf = function(s) return F.float(s) end,
  MaxValue = math.huge, MinValue = -math.huge, PositiveInfinity = math.huge, NegativeInfinity = -math.huge, MAX_VALUE = math.huge, IsNaN = function(v) return v ~= v end, isNaN = function(v) return v ~= v end }
F.CSBool = { Parse = function(s) return tostring(s):lower() == "true" end, parseBoolean = function(s) return tostring(s):lower() == "true" end }
F.CSChar = { IsDigit = function(c) return c:match("^%d$") ~= nil end, isDigit = function(c) return c:match("^%d$") ~= nil end, IsLetter = function(c) return c:match("^%a$") ~= nil end, isLetter = function(c) return c:match("^%a$") ~= nil end,
  ToUpper = string.upper, toUpperCase = string.upper, ToLower = string.lower, toLowerCase = string.lower }
F.Arrays = { sort = function(l, cmp) F.call(l, "Sort", cmp) end, asList = function(...) local a = { ... }; if #a == 1 and type(a[1]) == "table" then return F.List(a[1]) end return F.List(a) end,
  toString = function(l) return tostring(l) end, fill = function(l, v) for i = 1, #l.__i do l.__i[i] = v end end, reverse = function(l) F.call(l, "Reverse") end,
  max = function(l) return F.max(l) end, min = function(l) return F.min(l) end, shuffle = function(l) F.pyrandom.shuffle(l) end }
-- ============================================================ ayudas de los bloques (ForjaGlobals, ForjaVM)
local globals = {}
F.Globals = {
  Num = function(n) local v = globals[n]; if type(v) == "number" then return v end return tonumber(v) or 0 end,
  Get = function(n) return globals[n] end,
  Set = function(n, v) globals[n] = v end,
  Add = function(n, v) globals[n] = F.Globals.Num(n) + v end,
}
local function identOf(s)
  local map = { ["á"] = "a", ["é"] = "e", ["í"] = "i", ["ó"] = "o", ["ú"] = "u", ["ñ"] = "n", ["Á"] = "A", ["É"] = "E", ["Í"] = "I", ["Ó"] = "O", ["Ú"] = "U", ["Ñ"] = "N", ["ü"] = "u" }
  s = tostring(s or ""):gsub("[\xC3][\x80-\xBF]", function(c) return map[c] or "_" end)
  local r = s:gsub("[^%w_]", "_"):gsub("^_+", ""):gsub("_+$", "")
  if r == "" then return "mensaje" end
  return r
end
local function goRaw(o) o = unwrap(o); if type(o) == "table" and o.gameObject and not rawget(o, "__engine") then return o.gameObject end return goOf(o) end
local function scriptsOf(g) local ok, l = pcall(function() return g:getScripts() end); return ok and l or {} end
F.VM = {
  Interp = function(s) return (tostring(s):gsub("{([%w_]+)}", function(n) local v = globals[n]; if v == nil then return "{" .. n .. "}" end return F.str(v) end)) end,
  SetVar = function(o, name, op, v)
    for _, sc in ipairs(scriptsOf(goRaw(o))) do
      if sc[name] ~= nil then
        local cur = sc[name]
        if op == "=" then sc[name] = v elseif op == "+=" then sc[name] = cur + v elseif op == "-=" then sc[name] = cur - v elseif op == "*=" then sc[name] = cur * v elseif op == "/=" then sc[name] = cur / v end
        return
      end
    end
  end,
  GetVar = function(o, name) for _, sc in ipairs(scriptsOf(goRaw(o))) do if sc[name] ~= nil then return sc[name] end end return 0 end,
  ScaleBy = function(t, op, v) local s = F.get(t, "localScale"); local k = op == "+=" and (s.x + v) / s.x or op == "-=" and (s.x - v) / s.x or op == "*=" and v or op == "/=" and 1 / v or 1; F.set(t, "localScale", s * k) end,
  SetVisible = function(o, v) local g = goRaw(o); pcall(function() g.visible = v and true or false end) end,
  IsVisible = function(o) local g = goRaw(o); local ok, v = pcall(function() return g.visible end); return ok and v ~= false end,
  SetColor = function(o, c)
    local g = goRaw(o)
    for _, name in ipairs({ "Sprite", "Mesh", "Text", "Image" }) do
      local ok, comp = pcall(function() return g:getComponent(name) end)
      if ok and comp then if pcall(function() comp.color = c end) then return end end
    end
  end,
  SetText = function(o, s)
    local g = goRaw(o)
    for _, name in ipairs({ "Text", "TextMesh" }) do
      local ok, comp = pcall(function() return g:getComponent(name) end)
      if ok and comp then if pcall(function() comp.text = tostring(s) end) then return end end
    end
    Log.print(tostring(s))
  end,
  Broadcast = function(msg)
    local m = "AlRecibir_" .. identOf(msg)
    local list = {}
    for inst in pairs(F.instances) do list[#list + 1] = inst end
    for _, inst in ipairs(list) do local f = inst[m]; if type(f) == "function" then f(inst, msg) end end
  end,
  Shake = function(strength, time)
    local ok, cam = pcall(function() return GameObject.findObjectOfType("Camera") end)
    if ok and cam and CameraShake and CameraShake.shake then pcall(CameraShake.shake, cam, strength, time) end
  end,
  PlaySound = function(o, path, volume)
    if path == nil or path == "" then return end
    local g = goRaw(o)
    local ok = pcall(function()
      local a = AudioSource(g.scene)
      a:loadSound(path); a.volume = volume or 1; a:play()
      GameObject.destroy(a:getGameObject(), 10)
    end)
    if not ok then Log.warn("Forja: no se pudo tocar el sonido " .. tostring(path)) end
  end,
  Grounded = function(o)
    local g = goRaw(o)
    local ok, rb = pcall(function() return g:getComponent("Rigidbody2D") end)
    if ok and rb then local v = rb.linearVelocity; local c = 0; pcall(function() c = rb:getContactCount() end); return c > 0 and math.abs(v.y) < 1 end
    ok, rb = pcall(function() return g:getComponent("Rigidbody") end)
    if ok and rb then local v = rb.linearVelocity; return math.abs(v.y) < 0.05 end
    return true
  end,
}

function F.exception(e) if type(e) == "table" then return e end local msg = tostring(e):gsub("^[^:]*:%d+: ", ""); return setmetatable({ Message = msg, message = msg }, { __tostring = function() return msg end }) end
function F.new(name, ...) error("No sé crear un '" .. tostring(name) .. "' con new: usa Instantiate o GetComponent", 2) end
function F.global(name)
  local v = rawget(_G, name)
  if v ~= nil then return v end
  error("'" .. tostring(name) .. "' no existe (¿falta declararlo?)", 2)
end

return F

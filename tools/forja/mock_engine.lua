-- Motor falso para probar ForjaLang + Forja.lua sin el editor (lua5.4 tools/forja/run_tests.lua)
local M = {}
M.logs = {}
local function vec(n)
  local mt = {}
  local function new(...) local a = { ... }; local v = setmetatable({ __n = n }, mt); v.x = a[1] or 0; v.y = a[2] or 0; if n >= 3 then v.z = a[3] or 0 end; if n >= 4 then v.w = a[4] or 0 end; return v end
  local function comps(v) return v.x, v.y, v.z or 0, v.w or 0 end
  local function op(f) return function(a, b)
    if type(a) == "number" then a, b = b, a end
    if type(b) == "number" then return new(f(a.x, b), f(a.y, b), a.z and f(a.z, b), a.w and f(a.w, b)) end
    return new(f(a.x, b.x), f(a.y, b.y), a.z and f(a.z, b.z or 0), a.w and f(a.w, b.w or 0)) end end
  mt.__add = op(function(x, y) return x + y end); mt.__sub = op(function(x, y) return x - y end)
  mt.__mul = op(function(x, y) return x * y end); mt.__div = op(function(x, y) return x / y end)
  mt.__unm = function(a) return new(-a.x, -a.y, a.z and -a.z, a.w and -a.w) end
  mt.__eq = function(a, b) return math.abs(a.x - b.x) < 1e-6 and math.abs(a.y - b.y) < 1e-6 and math.abs((a.z or 0) - (b.z or 0)) < 1e-6 end
  mt.__tostring = function(a) if n == 2 then return string.format("(%.2f, %.2f)", a.x, a.y) end return string.format("(%.2f, %.2f, %.2f)", a.x, a.y, a.z) end
  local methods = {}
  methods.length = function(a) return math.sqrt(a.x * a.x + a.y * a.y + (a.z or 0) ^ 2) end
  methods.squaredLength = function(a) return a.x * a.x + a.y * a.y + (a.z or 0) ^ 2 end
  methods.normalized = function(a) local l = methods.length(a); if l == 0 then return new(0, 0, 0) end return a / l end
  methods.normalize = methods.normalized
  methods.dotProduct = function(a, b) return a.x * b.x + a.y * b.y + (a.z or 0) * (b.z or 0) end
  methods.crossProduct = function(a, b) return new(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x) end
  methods.lerp = function(a, b, t) t = math.max(0, math.min(1, t)); return a + (b - a) * t end
  methods.moveTowards = function(a, b, d) local dv = b - a; local l = methods.length(dv); if l <= d then return b end return a + dv / l * d end
  methods.distance = function(a, b) return methods.length(a - b) end
  mt.__index = function(v, k) return methods[k] end
  local cls = setmetatable({}, { __call = function(_, ...) return new(...) end, __index = function(_, k) if k == "ZERO" then return new(0, 0, 0) end return methods[k] end })
  return cls
end
M.Vector2 = vec(2); M.Vector3 = vec(3); M.Vector4 = vec(4)
-- Quaternion: solo ángulos de Euler (alcanza para las pruebas)
local QM = {}
local function quat(x, y, z) return setmetatable({ ex = x or 0, ey = y or 0, ez = z or 0 }, QM) end
QM.__mul = function(a, b)
  if getmetatable(b) == QM then return quat(a.ex + b.ex, a.ey + b.ey, a.ez + b.ez) end
  if type(b) == "number" then return a end
  local r = math.rad(a.ez); local c, s = math.cos(r), math.sin(r)
  return M.Vector3(b.x * c - b.y * s, b.x * s + b.y * c, b.z)
end
QM.__index = { getPitch = function(q) return q.ex end, getYaw = function(q) return q.ey end, getRoll = function(q) return q.ez end, inverse = function(q) return quat(-q.ex, -q.ey, -q.ez) end }
QM.__tostring = function(q) return string.format("Q(%g,%g,%g)", q.ex, q.ey, q.ez) end
M.Quaternion = setmetatable({ IDENTITY = quat(), lookRotation = function(v) return quat(0, math.deg(math.atan(v.x, v.z)), 0) end, euler = function(x, y, z) return quat(x, y, z) end, angleAxis = function(a, ax) return quat(ax.x * a, ax.y * a, ax.z * a) end }, { __call = function(_, x, y, z) return quat(x, y, z) end })
M.RotationOrder = { YXZ = 1 }
M.BodyType = { STATIC = 0, KINEMATIC = 1, DYNAMIC = 2 }

-- GameObjects
local entities = {}
local nextId = 1
local GOmethods = {}
local function newGO(name, tag)
  local g = { __engine = true, entity = nextId, scene = "scene", name = name or "GameObject", tag = tag or "Untagged", position = M.Vector3(0, 0, 0), rotation = quat(), scale = M.Vector3(1, 1, 1),
    activeSelf = true, activeInHierarchy = true, exists = true, scripts = {}, comps = {} }
  nextId = nextId + 1
  entities[g.entity] = g
  return setmetatable(g, { __index = GOmethods })
end
M.newGO = newGO
function GOmethods.setActive(g, b) g.activeSelf = b end
function GOmethods.compareTag(g, t) return g.tag == t end
function GOmethods.getWorldPosition(g) return g.position end
function GOmethods.getWorldRotation(g) return g.rotation end
function GOmethods.setRotation(g, x, y, z) g.rotation = quat(x, y, z) end
function GOmethods.setScale(g, a, b, c) if b then g.scale = M.Vector3(a, b, c) else g.scale = M.Vector3(a, a, a) end end
function GOmethods.getScript(g, n) for _, s in ipairs(g.scripts) do if s.__name == n then return s end end return nil end
function GOmethods.getScripts(g) return g.scripts end
function GOmethods.getComponent(g, n) return g.comps[n] end
function GOmethods.getRigidbody2D(g)
  if not g.comps.Rigidbody2D then
    local rb = { __engine = true, entity = g.entity, scene = g.scene, linearVelocity = M.Vector2(0, 0), angle = 0, gravityScale = 1, type = 2, enabled = true, go = g }
    rb.applyForceToCenter = function(self, f) self.linearVelocity = self.linearVelocity + f * (1 / 60) end
    rb.applyLinearImpulseToCenter = function(self, f) self.linearVelocity = self.linearVelocity + f end
    rb.applyForce = rb.applyForceToCenter
    rb.applyLinearImpulse = rb.applyLinearImpulseToCenter
    rb.applyTorque = function() end
    rb.getMass = function() return 1 end
    rb.movePosition = function(self, v) g.position = M.Vector3(v.x, v.y, g.position.z) end
    g.comps.Rigidbody2D = rb
  end
  return g.comps.Rigidbody2D
end
M.GameObject = setmetatable({
  find = function(n) for _, g in pairs(entities) do if g.name == n and g.exists then return g end end end,
  findWithTag = function(t) for _, g in pairs(entities) do if g.tag == t and g.exists then return g end end end,
  findGameObjectsWithTag = function(t) local o = {}; for _, g in pairs(entities) do if g.tag == t and g.exists then o[#o + 1] = g end end return o end,
  instantiate = function(orig, pos, rot)
    local src = orig
    if type(orig) == "string" then src = M.prefabs[orig] end
    local g = newGO(src.name .. "(Clone)", src.tag)
    if pos then g.position = pos end
    if src.template then for _, sc in ipairs(src.template) do M.attach(g, sc.module, sc.props) end end
    return g
  end,
  destroy = function(g) g = (type(g) == "table" and g.gameObject) or g; g.exists = false; M.log("[destruido " .. g.name .. "]") end,
  findObjectOfType = function(n) for _, g in pairs(entities) do for _, s in ipairs(g.scripts) do if s.__name == n then return s end end end end,
}, { __call = function(_, sc) return newGO() end })
M.prefabs = {}

-- Input / Time / Log
M.keys, M.down = {}, {}
M.Input = { KEY_SPACE = "space", KEY_LEFT = "left", KEY_RIGHT = "right", KEY_UP = "up", KEY_DOWN = "down", KEY_A = "a", KEY_D = "d", KEY_E = "e", KEY_W = "w", KEY_S = "s", KEY_ESCAPE = "escape", KEY_LEFT_SHIFT = "left_shift" }
for c = string.byte("A"), string.byte("Z") do local ch = string.char(c); M.Input["KEY_" .. ch] = ch:lower() end
function M.Input.getKey(k) return M.keys[k] == true end
function M.Input.getKeyDown(k) return M.down[k] == true end
function M.Input.getKeyUp(k) return false end
function M.Input.getAxis(n)
  if n == "Horizontal" then return (M.keys.right or M.keys.d) and 1 or (M.keys.left or M.keys.a) and -1 or 0 end
  if n == "Vertical" then return (M.keys.up or M.keys.w) and 1 or (M.keys.down or M.keys.s) and -1 or 0 end
  return 0
end
M.Input.getAxisRaw = M.Input.getAxis
function M.Input.getButtonDown(n) return n == "Jump" and M.down.space == true end
function M.Input.getMousePosition() return M.Vector2(0, 0) end
M.Time = { deltaTime = 1 / 60, time = 0, frameCount = 0 }
M.Engine = { deltatime = 1 / 60 }
function M.log(s) M.logs[#M.logs + 1] = s end
M.Log = { print = function(...) local p = {}; for i = 1, select("#", ...) do p[i] = tostring((select(i, ...))) end M.log(table.concat(p, "\t")) end }
M.Log.warn = function(s) M.log("WARN " .. s) end; M.Log.error = function(s) M.log("ERROR " .. s) end; M.Log.info = M.Log.print
M.PlayerPrefs = { store = {} }
function M.PlayerPrefs.getInt(k, d) return M.PlayerPrefs.store[k] or d or 0 end
function M.PlayerPrefs.setInt(k, v) M.PlayerPrefs.store[k] = v end
M.SceneManager = { loadScene = function(n) M.log("[cargar escena " .. tostring(n) .. "]") end, currentSceneName = "Nivel1" }

-- corrutinas y eventos
local updates, fixed, coros, post = {}, {}, {}, {}
function M.RegisterEngineEvent(self, name) if name == "onUpdate" then updates[#updates + 1] = self elseif name == "onFixedUpdate" then fixed[#fixed + 1] = self elseif name == "onPostUpdate" then post[#post + 1] = self end end
M.Coroutine = {}
function M.Coroutine.wait(s) local t = 0; repeat coroutine.yield(); t = t + M.Time.deltaTime until t >= s - 1e-9 end
function M.Coroutine.nextFrame() coroutine.yield() end
function M.Coroutine.waitUntil(f) repeat coroutine.yield() until f() end
function M.Coroutine.waitForFixedUpdate() coroutine.yield() end
function M.Coroutine.waitFor(co) while coroutine.status(co) ~= "dead" do coroutine.yield() end return true end

local function instance(module, g, props)
  local inst = setmetatable({}, { __index = module })
  inst.__name = module.__fname
  inst.scene = g.scene; inst.entity = g.entity; inst.gameObject = g; inst.enabled = true
  for _, pr in ipairs(module.properties or {}) do inst[pr.name] = pr.default end
  for k, v in pairs(props or {}) do inst[k] = v end
  function inst.startCoroutine(self, fn, ...) local a = { ... }; local co = coroutine.create(function() if type(fn) == "string" then return self[fn](self, table.unpack(a)) end return fn(table.unpack(a)) end); local ok, err = coroutine.resume(co); if not ok then error(err) end; coros[#coros + 1] = co; return co end
  function inst.invokeRepeating(self, name, delay, every) self:startCoroutine(function() M.Coroutine.wait(delay); while true do self[name](self); M.Coroutine.wait(every) end end) end
  function inst.invoke(self, name, delay) self:startCoroutine(function() M.Coroutine.wait(delay); self[name](self) end) end
  g.scripts[#g.scripts + 1] = inst
  return inst
end
M.pending = {}
function M.attach(g, module, props)
  local inst = instance(module, g, props)
  if inst.init then inst:init() end
  M.pending[#M.pending + 1] = inst
  return inst
end
function M.step(n)
  for _ = 1, n or 1 do
    local p = M.pending; M.pending = {}
    for _, inst in ipairs(p) do if inst.start then inst:start() end end
    for _, s in ipairs(fixed) do if s.gameObject.exists then s:onFixedUpdate() end end
    for _, s in ipairs(updates) do if s.gameObject.exists then s:onUpdate() end end
    for _, s in ipairs(post) do if s.gameObject.exists then s:onPostUpdate() end end
    for _, g in pairs(entities) do local rb = g.comps.Rigidbody2D; if rb then g.position = g.position + M.Vector3(rb.linearVelocity.x, rb.linearVelocity.y, 0) * M.Time.deltaTime end end
    local still = {}
    for _, co in ipairs(coros) do if coroutine.status(co) == "suspended" then local ok, err = coroutine.resume(co); if not ok then error(err) end if coroutine.status(co) == "suspended" then still[#still + 1] = co end end end
    coros = still
    M.down = {}
    M.Time.time = M.Time.time + M.Time.deltaTime; M.Time.frameCount = M.Time.frameCount + 1
  end
end
function M.collide(g1, g2, kind)   -- llama onCollisionEnter2D / onTriggerEnter2D en los scripts de g1
  local col = { __engine = true, gameObject = g2, relativeVelocity = M.Vector2(0, 0), contactCount = 1, collider = nil }
  for _, s in ipairs(g1.scripts) do local f = s[kind or "onCollisionEnter2D"]; if f then f(s, col) end end
end
function M.install() for k, v in pairs(M) do if k:match("^%u") then _G[k] = v end end _G.RegisterEngineEvent = M.RegisterEngineEvent end
return M

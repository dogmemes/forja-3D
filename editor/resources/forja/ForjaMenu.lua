-- Forja 3D: menú de los scripts en C#, Python, Java y C++ (lo copia el editor, no lo edites).
-- Los scripts se convierten solos al guardarlos; "Convertir todos" los vuelve a convertir de una vez.
local ForjaLang = require("ForjaLang")
local Menu = {}
local EXTS = { cs = "cs", py = "py", java = "java", fcpp = "cpp", bloques = "bloques" }

local function call(tool, args) local r = Editor.call(tool, args) or {}; return r end

local function luaRoot()
  local r = call("search_files", { pattern = "Forja 3D - Forja.lua", glob = "**/Forja.lua", max_results = 1 })
  local m = r.ok and r.data and r.data.matches and r.data.matches[1]
  if m then return m.path:match("^(.*)/[^/]*$") or "" end
  return "lua"
end

local function readAll(path)
  local r = call("read_file", { path = path, max_lines = 20000 })
  if not r.ok then return nil, r.text end
  return (r.text:gsub("^[^\n]*\n", ""))
end

local function sources()
  local list, seen = {}, {}
  for ext in pairs(EXTS) do
    local r = call("search_files", { pattern = ext == "bloques" and "triggers" or "MonoBehaviour", glob = "**/*." .. ext, max_results = 500 })
    if r.ok and r.data then
      for _, m in ipairs(r.data.matches or {}) do
        if not seen[m.path] and not m.path:find("^%.jasperengine/") then seen[m.path] = true; list[#list + 1] = m.path end
      end
    end
  end
  table.sort(list)
  return list
end

---@menu Forja/Convertir todos los scripts (C#, Python, Java, C++, bloques) [shortcut=Ctrl+Shift+B]
function Menu.convertAll(ctx)
  local ok, bad = 0, 0
  for _, path in ipairs(sources()) do
    local code, rerr = readAll(path)
    local ext = path:match("%.(%w+)$")
    local name = path:match("([^/]+)%.%w+$")
    local lua, err
    if code then lua, err = ForjaLang.compile(code, EXTS[ext], name) else err = { line = 0, message = tostring(rerr) } end
    if lua then
      local out = path:gsub("%.%w+$", ".lua")
      local w = call("write_file", { path = out, content = lua })
      if w.ok then ok = ok + 1 else bad = bad + 1; Editor.log(out .. ": " .. tostring(w.text)) end
    else
      bad = bad + 1
      Editor.log(("%s:%d: %s"):format(path, err.line or 0, err.message or "?"))
    end
  end
  Editor.log(("Forja: %d scripts convertidos, %d con errores"):format(ok, bad))
end

local TEMPLATES = {
  cs = [[using UnityEngine;

public class %s : MonoBehaviour
{
    public float velocidad = 5f;

    void Start()
    {
        Debug.Log("Hola, soy " + name);
    }

    void Update()
    {
        float h = Input.GetAxis("Horizontal");
        transform.Translate(h * velocidad * Time.deltaTime, 0, 0);
    }
}
]],
  py = [[class %s(MonoBehaviour):
    velocidad = 5.0

    def start(self):
        print("Hola, soy", self.name)

    def update(self):
        h = Input.GetAxis("Horizontal")
        self.transform.Translate(h * self.velocidad * Time.deltaTime, 0, 0)
]],
  java = [[public class %s extends MonoBehaviour {
    public float velocidad = 5f;

    void Start() {
        System.out.println("Hola, soy " + name);
    }

    void Update() {
        float h = Input.GetAxis("Horizontal");
        transform.Translate(h * velocidad * Time.deltaTime, 0, 0);
    }
}
]],
  fcpp = [[class %s : public MonoBehaviour {
public:
    float velocidad = 5.0f;

    void Start() override {
        cout << "Hola, soy " << name << endl;
    }

    void Update() override {
        float h = Input::GetAxis("Horizontal");
        transform->Translate(h * velocidad * Time::deltaTime, 0, 0);
    }
};
]],
  bloques = [[{
 "version": 1,
 "is2D": %s,
 "triggers": [
  {"trig": "start", "body": [{"t": "log", "expr": {"e": "str", "v": "¡Hola desde los bloques!"}}]},
  {"trig": "update", "body": []}
 ]
}
]],
}

local function create(ctx, ext, arg)
  local folder
  local sel = ctx and ctx.assets and ctx.assets[1]
  if sel then folder = sel:match("%.%w+$") and (sel:match("^(.*)/[^/]*$") or "") or sel end
  if not folder or folder == "" then folder = luaRoot() end
  local base, n, path = ext == "bloques" and "NuevosBloques" or "NuevoScript", 1, nil
  repeat
    local name = n == 1 and base or (base .. n)
    path = (folder ~= "" and folder .. "/" or "") .. name .. "." .. ext
    local exists = call("read_file", { path = path, max_lines = 1 }).ok
    n = n + 1
  until not exists
  local cls = path:match("([^/]+)%.%w+$")
  local w = call("write_file", { path = path, content = ext == "bloques" and TEMPLATES.bloques:format(arg and "true" or "false") or TEMPLATES[ext]:format(cls) })
  if w.ok and ext == "bloques" then Editor.log("Forja: creado " .. path .. " (doble clic para abrir el editor de bloques)")
  elseif w.ok then Editor.log("Forja: creado " .. path .. " (cambia el nombre del archivo y de la clase juntos)")
  else Editor.log("Forja: no se pudo crear " .. path .. ": " .. tostring(w.text)) end
end

---@menu Assets/Create/Forja/Script C# (estilo Unity)
function Menu.newCs(ctx) create(ctx, "cs") end
---@menu Assets/Create/Forja/Script Python
function Menu.newPy(ctx) create(ctx, "py") end
---@menu Assets/Create/Forja/Script Java
function Menu.newJava(ctx) create(ctx, "java") end
---@menu Assets/Create/Forja/Script C++
function Menu.newCpp(ctx) create(ctx, "fcpp") end

---@menu Assets/Create/Forja/Bloques (juego 3D)
function Menu.newBlocks3D(ctx) create(ctx, "bloques", false) end
---@menu Assets/Create/Forja/Bloques (juego 2D)
function Menu.newBlocks2D(ctx) create(ctx, "bloques", true) end

return Menu

-- Forja 3D - ForjaLang: scripts estilo Unity escritos en C#, Python, Java o C++ -> script Lua del motor.
--
--   local ForjaLang = require("ForjaLang")
--   local lua, err = ForjaLang.compile(source, "cs" | "py" | "java" | "cpp", "Jugador")
--   -- err = { line = n, message = "..." } cuando el código tiene un error
--
-- Todos los lenguajes se leen a un mismo árbol (clase, campos, métodos, sentencias, expresiones) y un
-- solo generador escribe el Lua. El Lua generado usa el módulo "Forja" (Forja.lua), que da los nombres
-- de Unity (transform, Input.GetKey, Time.deltaTime, GetComponent, Debug.Log...) sobre la API del motor.
-- Código propio de Forja 3D (licencia MIT, como el motor).

local M = {}

local function fail(line, msg) error({ forja = true, line = line or 0, message = msg }, 0) end
local function set(list) local s = {} for w in list:gmatch("%S+") do s[w] = true end return s end
local function lowerFirst(s) return (s:gsub("^%u", string.lower)) end

-- =====================================================================================================
-- Lexer de C#, Java y C++
-- =====================================================================================================
local OPS = { ">>=", "<<=", "...", "->", "::", "++", "--", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "&&", "||",
  "==", "!=", "<=", ">=", "=>", "??=", "??", "?.", "<<" }
table.sort(OPS, function(a, b) return #a > #b end)

local function lexC(src)
  local toks, i, line, n = {}, 1, 1, #src
  local function push(k, v, l) toks[#toks + 1] = { k = k, v = v, line = l or line } end
  local function readString(q, verbatim)
    local buf, l0 = {}, line
    while true do
      local c = src:sub(i, i)
      if c == "" then fail(l0, "Falta cerrar el texto con " .. q) end
      if c == "\n" then
        if not verbatim then fail(l0, "Falta cerrar el texto con " .. q) end
        line = line + 1
      end
      if verbatim and c == q and src:sub(i + 1, i + 1) == q then buf[#buf + 1] = q; i = i + 2
      elseif c == q then i = i + 1; break
      elseif c == "\\" and not verbatim then
        local e = src:sub(i + 1, i + 1); i = i + 2
        local map = { n = "\n", t = "\t", r = "\r", ["0"] = "\0", ["\\"] = "\\", ['"'] = '"', ["'"] = "'" }
        buf[#buf + 1] = map[e] or e
      else buf[#buf + 1] = c; i = i + 1 end
    end
    return table.concat(buf), l0
  end
  while i <= n do
    local c = src:sub(i, i)
    if c == "\n" then line = line + 1; i = i + 1
    elseif c:match("%s") then i = i + 1
    elseif src:sub(i, i + 1) == "//" then local e = src:find("\n", i) or n + 1; i = e
    elseif src:sub(i, i + 1) == "/*" then
      local e = src:find("*/", i + 2, true) or n
      for _ in src:sub(i, e):gmatch("\n") do line = line + 1 end
      i = e + 2
    elseif c == "#" and (#toks == 0 or toks[#toks].line < line) then   -- #include, #pragma, #region...
      local e = src:find("\n", i) or n + 1; i = e
    elseif c == "@" and src:sub(i + 1, i + 1) == '"' then i = i + 2; local s, l0 = readString('"', true); push("str", s, l0)
    elseif c == "@" and src:sub(i + 1, i + 1):match("[%a_]") then   -- anotación de Java: @Override
      i = i + 1; while src:sub(i, i):match("[%w_%.]") do i = i + 1 end
      if src:sub(i, i) == "(" then local d = 0 repeat local ch = src:sub(i, i); if ch == "(" then d = d + 1 elseif ch == ")" then d = d - 1 end i = i + 1 until d == 0 or i > n end
    elseif c == "$" and (src:sub(i + 1, i + 1) == '"' or src:sub(i + 1, i + 2) == '@"') then
      local verb = src:sub(i + 1, i + 1) == "@"; i = i + (verb and 3 or 2)
      -- texto con huecos {expr}: dentro de las llaves puede haber comillas
      local buf, l0, depth = {}, line, 0
      while true do
        local ch = src:sub(i, i)
        if ch == "" or (ch == "\n" and not verb and depth == 0) then fail(l0, "Falta cerrar el texto con \"") end
        if ch == "\n" then line = line + 1 end
        if depth == 0 and ch == '"' then
          if verb and src:sub(i + 1, i + 1) == '"' then buf[#buf + 1] = '"'; i = i + 2 else i = i + 1; break end
        elseif depth == 0 and ch == "\\" and not verb then
          local e = src:sub(i + 1, i + 1); i = i + 2
          buf[#buf + 1] = ({ n = "\n", t = "\t", r = "\r", ["\\"] = "\\", ['"'] = '"' })[e] or e
        else
          if ch == "{" then if src:sub(i + 1, i + 1) == "{" and depth == 0 then buf[#buf + 1] = "{{"; i = i + 1 else depth = depth + 1 end
          elseif ch == "}" and depth > 0 then depth = depth - 1 end
          if ch == '"' and depth > 0 then   -- texto dentro del hueco
            local j = i + 1
            while j <= n and src:sub(j, j) ~= '"' do if src:sub(j, j) == "\\" then j = j + 1 end j = j + 1 end
            buf[#buf + 1] = src:sub(i, j); i = j + 1
            goto next
          end
          buf[#buf + 1] = ch; i = i + 1
        end
        ::next::
      end
      push("interp", table.concat(buf), l0)
    elseif c == '"' then i = i + 1; local s, l0 = readString('"'); push("str", s, l0)
    elseif c == "'" then i = i + 1; local s, l0 = readString("'"); push("str", s, l0)
    elseif c:match("%d") or (c == "." and src:sub(i + 1, i + 1):match("%d")) then
      local s, e = src:find("^0[xX]%x+", i)
      if not s then s, e = src:find("^%d*%.?%d+[eE][%+%-]?%d+", i) end
      if not s then s, e = src:find("^%d+%.%d*", i) end
      if not s then s, e = src:find("^%.%d+", i) end
      if not s then s, e = src:find("^%d+", i) end
      local txt = src:sub(s, e); i = e + 1
      local isFloat = txt:find("[%.eE]") and not txt:find("^0[xX]")
      local suf = src:sub(i, i)
      if suf:match("[fFdDmM]") then isFloat = true; i = i + 1
      elseif suf:match("[lLuU]") then i = i + 1; if src:sub(i, i):match("[lLuU]") then i = i + 1 end end
      push("num", { v = tonumber(txt), float = isFloat and true or false, text = txt })
    elseif c:match("[%a_]") then
      local s, e = src:find("^[%w_]+", i); push("id", src:sub(s, e)); i = e + 1
    else
      local found
      for _, op in ipairs(OPS) do if src:sub(i, i + #op - 1) == op then found = op break end end
      found = found or c
      push("op", found); i = i + #found
    end
  end
  push("eof", "<fin>")
  return toks
end

-- =====================================================================================================
-- Parser de C#, Java y C++ -> árbol común
-- =====================================================================================================
local MODIFIERS = set("public private protected internal static readonly const final virtual override abstract sealed async unsafe extern volatile transient synchronized native strictfp inline constexpr explicit mutable new partial")
local PRIMS = set("int float double bool boolean string String char long short byte uint ulong ushort sbyte decimal void var auto object Object unsigned signed size_t")

local function parserC(toks, lang)
  local p = { pos = 1 }
  local function pk(o) return toks[p.pos + (o or 0)] end
  local function nx() local t = toks[p.pos]; p.pos = p.pos + 1; return t end
  local function isOp(v, o) local t = pk(o); return t.k == "op" and t.v == v end
  local function isId(v, o) local t = pk(o); return t.k == "id" and (v == nil or t.v == v) end
  local function expectOp(v) local t = pk(); if t.k == "op" and t.v == v then return nx() end
    if v == ";" then local prev = toks[p.pos - 1] or t; fail(prev.line, "Falta ';' al final de la línea") end
    fail(t.line, "Se esperaba '" .. v .. "' y hay '" .. tostring(t.k == "num" and t.v.text or t.v) .. "'") end
  local function expectId() local t = pk(); if t.k == "id" then return nx().v end fail(t.line, "Se esperaba un nombre y hay '" .. tostring(t.k == "num" and t.v.text or t.v) .. "'") end
  local function acceptOp(v) if isOp(v) then return nx() end end

  -- tipo: Nombre(.Nombre|::Nombre)* [<tipos>] ([])* (*|&)*   ó  "unsigned int", "const X&"
  local function parseType(soft)
    local save = p.pos
    while isId("const") or isId("unsigned") or isId("signed") or isId("struct") or isId("typename") do nx() end
    if not isId() then if soft then p.pos = save return nil end fail(pk().line, "Se esperaba un tipo") end
    local name = nx().v
    while (isOp(".") or isOp("::")) and isId(nil, 1) do nx(); name = nx().v end   -- std::vector -> vector
    if (name == "long" or name == "short") and isId("int") then nx() end
    local args
    if isOp("<") and isOp(">", 1) then nx(); nx(); args = {}   -- new ArrayList<>()
    elseif isOp("<") then
      local s2 = p.pos; nx(); args = {}
      local ok = true
      while true do
        local a = parseType(true); if not a then ok = false break end
        args[#args + 1] = a
        if acceptOp(",") then elseif isOp(">") then nx() break else ok = false break end
      end
      if not ok then p.pos = s2; args = nil; if soft then p.pos = save return nil end end
    end
    local arr = 0
    while isOp("[") and isOp("]", 1) do nx(); nx(); arr = arr + 1 end
    while isOp("*") or isOp("&") or isOp("&&") or isOp("?") do nx() end
    while isId("const") do nx() end
    return { name = name, args = args, arr = arr }
  end

  local expr, stmt, block

  local function parseArgs()
    local args = {}
    expectOp("(")
    if not isOp(")") then
      repeat
        if isId("ref") or isId("out") or isId("in") then nx() if isId("var") or (isId(nil) and isId(nil, 1)) then nx() end end
        if isId() and isOp(":", 1) and lang == "cs" then nx(); nx() end   -- argumentos con nombre
        args[#args + 1] = expr()
      until not acceptOp(",")
    end
    expectOp(")")
    return args
  end

  local function parseInitList()   -- { a, b, c }  ó  { {k, v}, ... }
    local items = {}
    expectOp("{")
    while not isOp("}") do
      if isOp("{") then local sub = parseInitList(); items[#items + 1] = { t = "list", items = sub, line = pk().line }
      else items[#items + 1] = expr() end
      if not acceptOp(",") then break end
    end
    expectOp("}")
    return items
  end

  local function tryGenericCall(name, line)
    -- Nombre<Tipo>(args)  (GetComponent<Rigidbody2D>())
    local save = p.pos
    if not isOp("<") then return nil end
    nx()
    local tys = {}
    while true do
      local ty = parseType(true); if not ty then p.pos = save return nil end
      tys[#tys + 1] = ty
      if acceptOp(",") then elseif isOp(">") then nx() break else p.pos = save return nil end
    end
    if not isOp("(") then p.pos = save return nil end
    return tys
  end

  local function parseLambdaBody()
    if isOp("{") then return { block = block() } end
    return { expr = expr() }
  end

  local function primary()
    local t = pk()
    if t.k == "num" then nx(); return { t = "num", v = t.v.v, float = t.v.float, line = t.line } end
    if t.k == "str" then nx(); return { t = "str", v = t.v, line = t.line } end
    if t.k == "interp" then
      nx()
      local parts, s, i = {}, t.v, 1
      while i <= #s do
        local a = s:find("{", i, true)
        if not a then parts[#parts + 1] = s:sub(i); break end
        if s:sub(a + 1, a + 1) == "{" then parts[#parts + 1] = s:sub(i, a); i = a + 2
        else
          if a > i then parts[#parts + 1] = s:sub(i, a - 1) end
          local d, j = 0, a
          repeat local ch = s:sub(j, j); if ch == "{" then d = d + 1 elseif ch == "}" then d = d - 1 end; j = j + 1 until d == 0 or j > #s
          local inner = s:sub(a + 1, j - 2)
          local fmt; local colon = inner:find(":[^:]*$"); if colon and not inner:find("[%?]") then fmt = inner:sub(colon + 1); inner = inner:sub(1, colon - 1) end
          local sub = parserC(lexC(inner), lang)
          parts[#parts + 1] = { t = "fmt", e = sub.expr(), fmt = fmt }
          i = j
        end
      end
      return { t = "interp", parts = parts, line = t.line }
    end
    if t.k == "id" then
      local v = t.v
      if v == "true" or v == "false" then nx(); return { t = "bool", v = v == "true", line = t.line } end
      if v == "null" or v == "nullptr" or v == "NULL" then nx(); return { t = "null", line = t.line } end
      if v == "this" then nx(); return { t = "this", line = t.line } end
      if v == "base" or v == "super" then nx(); return { t = "base", line = t.line } end
      if v == "typeof" or v == "nameof" or v == "sizeof" then nx(); expectOp("("); local ty = parseType(); expectOp(")"); return { t = "str", v = ty.name, line = t.line } end
      if v == "new" then
        nx()
        if isOp("[") then nx(); expectOp("]"); return { t = "list", items = parseInitList(), line = t.line } end   -- new[] {..}
        if isOp("{") then return { t = "list", items = parseInitList(), line = t.line } end
        local ty = parseType()
        if isOp("[") then   -- new int[5]  /  new int[] {1,2}
          nx(); local size; if not isOp("]") then size = expr() end; expectOp("]")
          while isOp("[") do nx(); if not isOp("]") then expr() end; expectOp("]") end
          if isOp("{") then return { t = "list", items = parseInitList(), line = t.line } end
          return { t = "newarr", ty = ty, size = size, line = t.line }
        end
        local args = {}
        if isOp("(") then args = parseArgs() end
        local init; if isOp("{") then init = parseInitList() end
        return { t = "new", ty = ty, args = args, init = init, line = t.line }
      end
      -- lambda  x => ...
      if isOp("=>", 1) then nx(); nx(); local b = parseLambdaBody(); return { t = "lambda", params = { v }, body = b.block, expr = b.expr, line = t.line } end
      -- casts de C++ (static_cast<float>(x))
      if (v == "static_cast" or v == "dynamic_cast" or v == "reinterpret_cast") and isOp("<", 1) then
        nx(); nx(); local ty = parseType(); expectOp(">"); expectOp("("); local e = expr(); expectOp(")"); return { t = "cast", ty = ty, e = e, line = t.line }
      end
      nx()
      local gen = tryGenericCall(v, t.line)
      if gen then return { t = "call", f = { t = "id", n = v, line = t.line }, gen = gen, args = parseArgs(), line = t.line } end
      if (v == "vector" or v == "List" or v == "ArrayList") and isOp("{") then return { t = "list", items = parseInitList(), line = t.line } end
      return { t = "id", n = v, line = t.line }
    end
    if t.k == "op" then
      if t.v == "(" then
        -- lambda (a, b) => ...  /  () => ...
        local save = p.pos; nx()
        local params, okL = {}, true
        while not isOp(")") do
          if not isId() then okL = false break end
          local nm = nx().v
          if isId() then nm = nx().v end   -- (int a) => ...
          params[#params + 1] = nm
          if not acceptOp(",") then break end
        end
        if okL and isOp(")") and isOp("=>", 1) then nx(); nx(); local b = parseLambdaBody(); return { t = "lambda", params = params, body = b.block, expr = b.expr, line = t.line } end
        p.pos = save
        -- cast  (float)x
        if isId(nil, 1) and PRIMS[pk(1).v] then
          local s2 = p.pos; nx(); local ty = parseType(true)
          if ty and isOp(")") then nx(); local e = expr("unary"); return { t = "cast", ty = ty, e = e, line = t.line } end
          p.pos = s2
        end
        nx(); local e = expr(); expectOp(")"); return { t = "paren", e = e, line = t.line }
      end
      if t.v == "{" then return { t = "list", items = parseInitList(), line = t.line } end
      if t.v == "[" and lang == "cpp" then   -- lambda de C++ [&](...) {...}
        while not isOp("]") do nx() end; nx()
        local params = {}
        if isOp("(") then nx(); while not isOp(")") do local ty = parseType(true); if isId() then params[#params + 1] = nx().v elseif ty then params[#params + 1] = ty.name end if not acceptOp(",") then break end end expectOp(")") end
        if isOp("->") then nx(); parseType() end
        return { t = "lambda", params = params, body = block(), line = t.line }
      end
    end
    fail(t.line, "No entiendo '" .. tostring(t.k == "num" and t.v.text or t.v) .. "' aquí")
  end

  local function postfix(e)
    while true do
      local t = pk()
      if t.k ~= "op" then break end
      if t.v == "." or t.v == "->" or t.v == "?." or (t.v == "::" ) then
        nx(); local name = expectId()
        local gen = tryGenericCall(name, t.line)
        if gen then e = { t = "call", f = { t = "mem", o = e, n = name, line = t.line }, gen = gen, args = parseArgs(), line = t.line }
        else e = { t = "mem", o = e, n = name, safe = t.v == "?.", line = t.line } end
      elseif t.v == "(" then e = { t = "call", f = e, args = parseArgs(), line = t.line }
      elseif t.v == "[" then nx(); local i = expr(); expectOp("]"); e = { t = "idx", o = e, i = i, line = t.line }
      elseif t.v == "++" or t.v == "--" then nx(); e = { t = "post", op = t.v, a = e, line = t.line }
      elseif t.v == "!" and lang == "cs" and (isOp(")", 1) or isOp(";", 1) or isOp(".", 1)) then nx()   -- null-forgiving x!
      else break end
    end
    return e
  end

  local function unary()
    local t = pk()
    if t.k == "op" and (t.v == "!" or t.v == "-" or t.v == "+" or t.v == "~") then nx(); return { t = "un", op = t.v, a = unary(), line = t.line } end
    if t.k == "op" and (t.v == "++" or t.v == "--") then nx(); return { t = "pre", op = t.v, a = unary(), line = t.line } end
    if t.k == "op" and (t.v == "*" or t.v == "&") and lang == "cpp" then nx(); return unary() end   -- *p, &x
    if t.k == "id" and t.v == "await" then nx(); return unary() end
    return postfix(primary())
  end

  local BIN = {
    { "||" }, { "&&" }, { "|" }, { "^" }, { "&" }, { "==", "!=" }, { "<", ">", "<=", ">=", "is", "as", "instanceof" }, { "<<" }, { "+", "-" }, { "*", "/", "%" },
  }
  local function binLevel(lv)
    if lv > #BIN then return unary() end
    local a = binLevel(lv + 1)
    while true do
      local t = pk(); local op
      for _, o in ipairs(BIN[lv]) do if (t.k == "op" or t.k == "id") and t.v == o then op = o end end
      if not op then break end
      -- "a < b" vs genéricos: ya se resolvieron en primary
      nx()
      if op == "is" or op == "as" or op == "instanceof" then
        local ty = parseType()
        if op == "is" and isId() then nx() end   -- x is Enemigo e  (patrón: se ignora la variable)
        a = { t = op == "as" and "cast" or "is", e = a, ty = ty, line = t.line }
      elseif op == "<<" and lang == "cpp" then a = { t = "bin", op = "<<", a = a, b = binLevel(lv + 1), line = t.line }
      else a = { t = "bin", op = op, a = a, b = binLevel(lv + 1), line = t.line } end
    end
    return a
  end

  local function ternary()
    local c = binLevel(1)
    if isOp("??") then nx(); local b = ternary(); return { t = "coalesce", a = c, b = b, line = c.line } end
    if isOp("?") then local l = nx().line; local a = expr(); expectOp(":"); local b = ternary(); return { t = "tern", c = c, a = a, b = b, line = l } end
    return c
  end

  expr = function(level)
    if level == "unary" then return unary() end
    local l = ternary()
    local t = pk()
    if t.k == "op" and (t.v == "=" or t.v == "+=" or t.v == "-=" or t.v == "*=" or t.v == "/=" or t.v == "%=" or t.v == "??=" or t.v == "|=" or t.v == "&=") then
      nx(); local r = expr(); return { t = "assign", op = t.v, l = l, r = r, line = t.line }
    end
    return l
  end

  -- ¿empieza aquí una declaración "Tipo nombre"?
  local function isDecl()
    local save = p.pos
    while isId() and MODIFIERS[pk().v] and pk().v ~= "new" do nx() end
    local ty = parseType(true)
    local ok = ty and isId() and not MODIFIERS[pk().v] and (isOp("=", 1) or isOp(";", 1) or isOp(",", 1) or isOp(":", 1) or isOp("[", 1) or isOp("(", 1) or isId("in", 1))
    if ok and isOp("(", 1) then ok = false end
    p.pos = save
    return ok
  end

  local function localDecl(noSemi)
    while isId() and MODIFIERS[pk().v] do nx() end
    local ty = parseType()
    local decls = {}
    repeat
      local l = pk().line
      local name = expectId()
      local arr = 0; while isOp("[") do nx(); if not isOp("]") then expr() end; expectOp("]"); arr = arr + 1 end
      local init
      if acceptOp("=") then init = isOp("{") and { t = "list", items = parseInitList(), line = l } or expr()
      elseif isOp("{") and lang == "cpp" then init = { t = "list", items = parseInitList(), line = l }
      elseif isOp("(") and lang == "cpp" then init = { t = "new", ty = ty, args = parseArgs(), line = l } end
      decls[#decls + 1] = { name = name, init = init, line = l }
    until not acceptOp(",")
    if not noSemi then expectOp(";") end
    return { t = "local", ty = ty, decls = decls, line = decls[1].line }
  end

  block = function()
    local l = expectOp("{").line
    local body = {}
    while not isOp("}") do
      if pk().k == "eof" then fail(l, "Falta cerrar con '}' el bloque que empieza aquí") end
      body[#body + 1] = stmt()
    end
    nx()
    return body
  end

  local function body() if isOp("{") then return block() end return { stmt() } end

  stmt = function()
    local t = pk()
    if t.k == "op" then
      if t.v == "{" then return { t = "block", body = block(), line = t.line } end
      if t.v == ";" then nx(); return { t = "empty", line = t.line } end
    end
    if t.k == "id" then
      local v = t.v
      if v == "if" then
        nx(); expectOp("("); local c = expr(); expectOp(")")
        local a = body(); local b
        if isId("else") then nx(); b = body() end
        return { t = "if", c = c, a = a, b = b, line = t.line }
      elseif v == "while" then nx(); expectOp("("); local c = expr(); expectOp(")"); return { t = "while", c = c, body = body(), line = t.line }
      elseif v == "do" then nx(); local b = body(); if not isId("while") then fail(pk().line, "Falta 'while' después de 'do'") end nx(); expectOp("("); local c = expr(); expectOp(")"); expectOp(";"); return { t = "dowhile", c = c, body = b, line = t.line }
      elseif v == "foreach" then
        nx(); expectOp("("); if isId("var") or isId(nil, 1) then parseType() end
        local name = expectId(); if not isId("in") then fail(pk().line, "Falta 'in' en el foreach") end nx()
        local it = expr(); expectOp(")")
        return { t = "foreach", name = name, it = it, body = body(), line = t.line }
      elseif v == "for" then
        nx(); expectOp("(")
        -- for (Tipo x : lista)  (Java / C++)
        local save = p.pos
        if isDecl() or isId("auto") or isId("var") then
          local s2 = p.pos
          while isId("const") do nx() end
          local ty = parseType(true)
          if ty and isId() and isOp(":", 1) then
            local name = nx().v; nx(); local it = expr(); expectOp(")")
            return { t = "foreach", name = name, it = it, body = body(), line = t.line }
          end
          p.pos = s2
        end
        p.pos = save
        local init
        if not isOp(";") then if isDecl() then init = localDecl(true) else init = { t = "expr", e = expr(), line = t.line }; while acceptOp(",") do init = { t = "block", body = { init, { t = "expr", e = expr() } } } end end end
        expectOp(";")
        local c; if not isOp(";") then c = expr() end
        expectOp(";")
        local steps = {}
        if not isOp(")") then repeat steps[#steps + 1] = { t = "expr", e = expr(), line = t.line } until not acceptOp(",") end
        expectOp(")")
        return { t = "for", init = init, c = c, steps = steps, body = body(), line = t.line }
      elseif v == "return" then nx(); local e; if not isOp(";") then e = expr() end; expectOp(";"); return { t = "return", e = e, line = t.line }
      elseif v == "break" then nx(); expectOp(";"); return { t = "break", line = t.line }
      elseif v == "continue" then nx(); expectOp(";"); return { t = "continue", line = t.line }
      elseif v == "throw" then nx(); local e; if not isOp(";") then e = expr() end; expectOp(";"); return { t = "throw", e = e, line = t.line }
      elseif v == "yield" then
        nx()
        if isId("break") then nx(); expectOp(";"); return { t = "return", line = t.line } end
        if isId("return") then nx() end
        local e = expr(); expectOp(";"); return { t = "yield", e = e, line = t.line }
      elseif v == "switch" then
        nx(); expectOp("("); local e = expr(); expectOp(")"); expectOp("{")
        local cases = {}
        while not isOp("}") do
          local cs = { vals = {}, body = {} }
          while isId("case") or isId("default") do
            if isId("default") then nx(); cs.default = true else nx(); cs.vals[#cs.vals + 1] = expr() end
            expectOp(":")
          end
          while not (isId("case") or isId("default") or isOp("}")) do cs.body[#cs.body + 1] = stmt() end
          cases[#cases + 1] = cs
        end
        nx()
        return { t = "switch", e = e, cases = cases, line = t.line }
      elseif v == "try" then
        nx(); local b = block(); local cb, cn, fb
        while isId("catch") do nx(); if isOp("(") then nx(); local ty = parseType(); if isId() then cn = nx().v end; expectOp(")") end; cb = block() end
        if isId("finally") then nx(); fb = block() end
        return { t = "try", body = b, catchBody = cb, catchName = cn, finally = fb, line = t.line }
      elseif v == "using" and isOp("(", 1) then nx(); expectOp("("); if isDecl() then localDecl(true) else expr() end; expectOp(")"); return { t = "block", body = body(), line = t.line }
      end
      if isDecl() then return localDecl() end
    end
    local e = expr()
    expectOp(";")
    return { t = "expr", e = e, line = t.line }
  end

  -- ---------------------------------- clases ----------------------------------
  local function parseClass(defaultAccess)
    local l = pk().line
    local kind = nx().v   -- class / struct / interface
    local name = expectId()
    if isOp("<") then parseType(true) end
    local bases = {}
    if isOp(":") or isId("extends") or isId("implements") then
      repeat
        nx()
        while isId("public") or isId("private") or isId("protected") or isId("virtual") do nx() end
        local ty = parseType(); bases[#bases + 1] = ty.name
      until not (isOp(",") or isId("implements"))
    end
    expectOp("{")
    local cls = { t = "class", name = name, bases = bases, fields = {}, methods = {}, classes = {}, enums = {}, line = l }
    local access = (kind == "struct" or lang ~= "cpp") and "private" or "private"
    if lang == "java" then access = "package" end
    local attrs = {}
    while not isOp("}") do
      if pk().k == "eof" then fail(l, "Falta cerrar con '}' la clase " .. name) end
      -- C++: public: / private:
      if (isId("public") or isId("private") or isId("protected")) and isOp(":", 1) then access = nx().v; nx(); goto continue end
      -- atributos de C#  [SerializeField] [Header("x")]
      if isOp("[") then
        nx()
        repeat
          local an = expectId(); local aargs
          if isOp("(") then aargs = parseArgs() end
          attrs[an] = aargs or true
        until not acceptOp(",")
        expectOp("]")
        goto continue
      end
      if isOp(";") then nx() goto continue end
      do
        local mods = {}
        while isId() and MODIFIERS[pk().v] do mods[nx().v] = true end
        if isId("class") or isId("struct") or isId("interface") then cls.classes[#cls.classes + 1] = parseClass(); attrs = {}; goto continue end
        if isId("enum") then
          nx(); if isId("class") then nx() end
          local en = expectId(); if isOp(":") then nx(); parseType() end
          expectOp("{"); local vals = {}
          while not isOp("}") do local vn = expectId(); if acceptOp("=") then expr() end; vals[#vals + 1] = vn; if not acceptOp(",") then break end end
          expectOp("}"); acceptOp(";")
          cls.enums[#cls.enums + 1] = { name = en, values = vals }
          goto continue
        end
        -- constructor / destructor:  Nombre(...) {   ~Nombre() {
        if isOp("~") then nx() end
        if isId(name) and isOp("(", 1) then
          local ml = nx().line
          local params = {}
          expectOp("(")
          while not isOp(")") do local ty = parseType(); local pn = expectId(); if acceptOp("=") then expr() end; params[#params + 1] = { name = pn, ty = ty }; if not acceptOp(",") then break end end
          expectOp(")")
          if isOp(":") then nx(); while not isOp("{") do nx() end end   -- lista de inicialización de C++ / base(...)
          local b = isOp("{") and block() or (expectOp(";") and {})
          cls.methods[#cls.methods + 1] = { name = "__ctor", params = params, body = b, line = ml, mods = mods }
          attrs = {}
          goto continue
        end
        local ty = parseType()
        local ml = pk().line
        local mname = expectId()
        if isOp("(") then
          local params = {}
          nx()
          while not isOp(")") do
            while isId("ref") or isId("out") or isId("params") or isId("final") or isId("in") or isId("this") do nx() end
            local pty = parseType(); local pn = expectId(); local def; if acceptOp("=") then def = expr() end
            params[#params + 1] = { name = pn, ty = pty, def = def }
            if not acceptOp(",") then break end
          end
          expectOp(")")
          while isId("const") or isId("override") or isId("noexcept") or isId("final") or isId("throws") do
            if nx().v == "throws" then repeat parseType() until not acceptOp(",") end
          end
          local b
          if isOp("=>") then nx(); local e = expr(); expectOp(";"); b = { { t = "return", e = e, line = ml } }
          elseif isOp("{") then b = block()
          else expectOp(";"); b = nil end
          if b then cls.methods[#cls.methods + 1] = { name = mname, params = params, body = b, ret = ty, line = ml, mods = mods } end
        elseif isOp("{") then   -- propiedad de C#  { get; set; }
          nx()
          local init
          while not isOp("}") do nx() end
          nx()
          if acceptOp("=") then init = expr(); expectOp(";") end
          cls.fields[#cls.fields + 1] = { name = mname, ty = ty, init = init, public = mods.public or access == "public", static = mods.static, line = ml, attrs = attrs }
        else
          local function addField(fname, fl)
            local init
            while isOp("[") do nx(); if not isOp("]") then expr() end; expectOp("]") end
            if acceptOp("=") then init = isOp("{") and { t = "list", items = parseInitList(), line = fl } or expr()
            elseif isOp("{") and lang == "cpp" then init = { t = "list", items = parseInitList(), line = fl } end
            cls.fields[#cls.fields + 1] = { name = fname, ty = ty, init = init, public = mods.public or (lang == "cpp" and access == "public") or attrs.SerializeField ~= nil,
              static = mods.static, const = mods.const or (mods.static and mods.final), line = fl, attrs = attrs }
          end
          addField(mname, ml)
          while acceptOp(",") do local fl = pk().line; addField(expectId(), fl) end
          expectOp(";")
        end
        attrs = {}
      end
      ::continue::
    end
    nx(); acceptOp(";")
    return cls
  end

  function p.compUnit()
    local classes = {}
    while pk().k ~= "eof" do
      if isId("using") or isId("import") or isId("package") then
        while not isOp(";") and pk().k ~= "eof" do nx() end; acceptOp(";")
      elseif isId("namespace") then
        nx(); while not isOp("{") and not isOp(";") do nx() end
        if acceptOp(";") then else nx() end
      elseif isOp("}") or isOp(";") then nx()
      else
        while isId() and MODIFIERS[pk().v] do nx() end
        if isId("class") or isId("struct") or isId("interface") then classes[#classes + 1] = parseClass()
        elseif isId("enum") then
          nx(); if isId("class") then nx() end
          local en = expectId(); expectOp("{"); local vals = {}
          while not isOp("}") do local vn = expectId(); if acceptOp("=") then expr() end; vals[#vals + 1] = vn; if not acceptOp(",") then break end end
          expectOp("}"); acceptOp(";")
          classes[#classes + 1] = { t = "enum", name = en, values = vals }
        else
          local t = pk(); fail(t.line, "Aquí solo puede ir una clase (class Nombre : MonoBehaviour { ... }), no '" .. tostring(t.k == "num" and t.v.text or t.v) .. "'")
        end
      end
    end
    return classes
  end
  p.expr = expr
  return p
end

-- =====================================================================================================
-- Python -> el mismo árbol
-- =====================================================================================================
local PYKW = set("and or not in is if elif else while for def class return pass break continue True False None lambda try except finally raise with as import from global nonlocal yield del assert")

local function lexPy(src)
  local toks, line, i, n = {}, 1, 1, #src
  local indents = { 0 }
  local depth = 0          -- dentro de () [] {} no cuentan los saltos de línea
  local atLineStart = true
  local function push(k, v, l) toks[#toks + 1] = { k = k, v = v, line = l or line } end
  while i <= n do
    if atLineStart and depth == 0 then
      local s, e = src:find("^[ \t]*", i)
      local ind = 0
      for ch in src:sub(s, e):gmatch(".") do ind = ind + (ch == "\t" and 4 or 1) end
      i = e + 1
      local c = src:sub(i, i)
      if c == "\n" or c == "#" or c == "" or c == "\r" then
        -- línea vacía o comentario: no cambia la sangría
      else
        if ind > indents[#indents] then indents[#indents + 1] = ind; push("indent", ind)
        else
          while ind < indents[#indents] do table.remove(indents); push("dedent", ind) end
          if ind ~= indents[#indents] then fail(line, "La sangría (espacios al principio) no coincide con ninguna de arriba") end
        end
      end
      atLineStart = false
    end
    local c = src:sub(i, i)
    if c == "\n" then
      if depth == 0 and #toks > 0 and toks[#toks].k ~= "nl" and toks[#toks].k ~= "indent" and toks[#toks].k ~= "dedent" then push("nl", "\n") end
      line = line + 1; i = i + 1; atLineStart = true
    elseif c == "\\" and src:sub(i + 1, i + 1) == "\n" then i = i + 2; line = line + 1
    elseif c:match("%s") then i = i + 1
    elseif c == "#" then local e = src:find("\n", i) or n + 1; i = e
    elseif c:match("[%a_]") or (c:match("[fFrRbB]") ) then
      -- prefijos de texto: f"..." r"..." b"..."
      local s, e = src:find("^[fFrRbB][fFrRbB]?['\"]", i)
      if s then
        local pre = src:sub(s, e - 1):lower(); i = e
        local q = src:sub(i, i)
        local triple = src:sub(i, i + 2) == q:rep(3)
        local l0 = line
        local close = triple and q:rep(3) or q
        i = i + #close
        local buf = {}
        while true do
          if i > n then fail(l0, "Falta cerrar el texto") end
          if src:sub(i, i + #close - 1) == close then i = i + #close; break end
          local ch = src:sub(i, i)
          if ch == "\n" then if not triple then fail(l0, "Falta cerrar el texto") end line = line + 1 end
          if ch == "\\" and not pre:find("r") then
            local e2 = src:sub(i + 1, i + 1); buf[#buf + 1] = ({ n = "\n", t = "\t", ["\\"] = "\\", ["'"] = "'", ['"'] = '"' })[e2] or ("\\" .. e2); i = i + 2
          else buf[#buf + 1] = ch; i = i + 1 end
        end
        push(pre:find("f") and "fstr" or "str", table.concat(buf), l0)
      else
        local s2, e2 = src:find("^[%w_]+", i); local w = src:sub(s2, e2); i = e2 + 1
        push(PYKW[w] and "kw" or "id", w)
      end
    elseif c == '"' or c == "'" then
      local q = c; local triple = src:sub(i, i + 2) == q:rep(3)
      local close = triple and q:rep(3) or q
      local l0 = line; i = i + #close
      local buf = {}
      while true do
        if i > n then fail(l0, "Falta cerrar el texto") end
        if src:sub(i, i + #close - 1) == close then i = i + #close; break end
        local ch = src:sub(i, i)
        if ch == "\n" then if not triple then fail(l0, "Falta cerrar el texto") end line = line + 1 end
        if ch == "\\" then local e2 = src:sub(i + 1, i + 1); buf[#buf + 1] = ({ n = "\n", t = "\t", ["\\"] = "\\", ["'"] = "'", ['"'] = '"' })[e2] or ("\\" .. e2); i = i + 2
        else buf[#buf + 1] = ch; i = i + 1 end
      end
      push("str", table.concat(buf), l0)
    elseif c:match("%d") or (c == "." and src:sub(i + 1, i + 1):match("%d")) then
      local s, e = src:find("^0[xX]%x+", i)
      if not s then s, e = src:find("^%d*%.?%d+[eE][%+%-]?%d+", i) end
      if not s then s, e = src:find("^%d+%.%d*", i) end
      if not s then s, e = src:find("^%.%d+", i) end
      if not s then s, e = src:find("^%d+", i) end
      local txt = src:sub(s, e):gsub("_", ""); i = e + 1
      push("num", { v = tonumber(txt), float = txt:find("[%.eE]") ~= nil, text = txt })
    else
      local three, two = src:sub(i, i + 2), src:sub(i, i + 1)
      local op
      if three == "**=" or three == "//=" or three == "..." then op = three
      elseif ({ ["**"] = 1, ["//"] = 1, ["=="] = 1, ["!="] = 1, ["<="] = 1, [">="] = 1, ["+="] = 1, ["-="] = 1, ["*="] = 1, ["/="] = 1, ["%="] = 1, ["->"] = 1, [":="] = 1 })[two] then op = two
      else op = c end
      if op == "(" or op == "[" or op == "{" then depth = depth + 1 elseif op == ")" or op == "]" or op == "}" then depth = math.max(0, depth - 1) end
      push("op", op); i = i + #op
    end
  end
  if #toks > 0 and toks[#toks].k ~= "nl" then push("nl", "\n") end
  while #indents > 1 do table.remove(indents); push("dedent", 0) end
  push("eof", "<fin>")
  return toks
end

local function parserPy(toks)
  local p = { pos = 1 }
  local function pk(o) return toks[p.pos + (o or 0)] end
  local function nx() local t = toks[p.pos]; p.pos = p.pos + 1; return t end
  local function isOp(v, o) local t = pk(o); return t.k == "op" and t.v == v end
  local function isKw(v, o) local t = pk(o); return t.k == "kw" and t.v == v end
  local function shown(t) return t.k == "num" and t.v.text or t.k == "nl" and "fin de línea" or t.k == "indent" and "sangría" or t.k == "dedent" and "fin de bloque" or tostring(t.v) end
  local function expectOp(v) local t = pk(); if t.k == "op" and t.v == v then return nx() end
    if v == ":" then fail(t.line, "Falta ':' al final de la línea") end
    fail(t.line, "Se esperaba '" .. v .. "' y hay '" .. shown(t) .. "'") end
  local function expectId() local t = pk(); if t.k == "id" then return nx().v end fail(t.line, "Se esperaba un nombre y hay '" .. shown(t) .. "'") end
  local function acceptOp(v) if isOp(v) then return nx() end end
  local function endLine() local t = pk(); if t.k == "nl" then nx() elseif t.k ~= "eof" and t.k ~= "dedent" then fail(t.line, "Sobra algo al final de la línea: '" .. shown(t) .. "'") end end

  local expr, suite, stmt

  local function fstring(s, line)
    local parts, i = {}, 1
    while i <= #s do
      local a = s:find("[{}]", i)
      if not a then parts[#parts + 1] = s:sub(i); break end
      local ch = s:sub(a, a)
      if s:sub(a + 1, a + 1) == ch then parts[#parts + 1] = s:sub(i, a); i = a + 2
      elseif ch == "}" then parts[#parts + 1] = s:sub(i, a); i = a + 1
      else
        if a > i then parts[#parts + 1] = s:sub(i, a - 1) end
        local d, j = 0, a
        repeat local c2 = s:sub(j, j); if c2 == "{" then d = d + 1 elseif c2 == "}" then d = d - 1 end; j = j + 1 until d == 0 or j > #s
        local inner = s:sub(a + 1, j - 2)
        local fmt; local colon = inner:find(":[^%]%)]*$"); if colon then fmt = inner:sub(colon + 1); inner = inner:sub(1, colon - 1) end
        if inner:sub(-1) == "=" then parts[#parts + 1] = inner; inner = inner:sub(1, -2) end
        local sub = parserPy(lexPy(inner))
        parts[#parts + 1] = { t = "fmt", e = sub.expr(), fmt = fmt }
        i = j
      end
    end
    return { t = "interp", parts = parts, line = line }
  end

  local function atom()
    local t = pk()
    if t.k == "num" then nx(); return { t = "num", v = t.v.v, float = t.v.float, py = true, line = t.line } end
    if t.k == "str" then nx(); local s = t.v; while pk().k == "str" do s = s .. nx().v end; return { t = "str", v = s, line = t.line } end
    if t.k == "fstr" then nx(); return fstring(t.v, t.line) end
    if t.k == "kw" then
      if t.v == "True" or t.v == "False" then nx(); return { t = "bool", v = t.v == "True", line = t.line } end
      if t.v == "None" then nx(); return { t = "null", line = t.line } end
      if t.v == "lambda" then
        nx(); local params = {}
        while not isOp(":") do params[#params + 1] = expectId(); if not acceptOp(",") then break end end
        expectOp(":")
        return { t = "lambda", params = params, expr = expr(), line = t.line }
      end
    end
    if t.k == "id" then nx(); if t.v == "self" then return { t = "this", line = t.line } end return { t = "id", n = t.v, line = t.line } end
    if t.k == "op" then
      if t.v == "(" then
        nx()
        if isOp(")") then nx(); return { t = "list", items = {}, tuple = true, line = t.line } end
        local e = expr()
        if isKw("for") then local comp = p.comp(e, ")"); return comp end
        if isOp(",") then
          local items = { e }
          while acceptOp(",") do if isOp(")") then break end items[#items + 1] = expr() end
          expectOp(")"); return { t = "list", items = items, tuple = true, line = t.line }
        end
        expectOp(")"); return { t = "paren", e = e, line = t.line }
      end
      if t.v == "[" then
        nx()
        if isOp("]") then nx(); return { t = "list", items = {}, line = t.line } end
        local e = expr()
        if isKw("for") then return p.comp(e, "]") end
        local items = { e }
        while acceptOp(",") do if isOp("]") then break end items[#items + 1] = expr() end
        expectOp("]"); return { t = "list", items = items, line = t.line }
      end
      if t.v == "{" then
        nx()
        local pairs_ = {}
        if isOp("}") then nx(); return { t = "dict", pairs = pairs_, line = t.line } end
        local k = expr()
        if not isOp(":") then   -- set {1, 2}
          local items = { k }; while acceptOp(",") do if isOp("}") then break end items[#items + 1] = expr() end
          expectOp("}"); return { t = "list", items = items, set = true, line = t.line }
        end
        expectOp(":"); local v = expr()
        if isKw("for") then return p.comp({ k = k, v = v }, "}", true) end
        pairs_[1] = { k = k, v = v }
        while acceptOp(",") do if isOp("}") then break end local k2 = expr(); expectOp(":"); pairs_[#pairs_ + 1] = { k = k2, v = expr() } end
        expectOp("}"); return { t = "dict", pairs = pairs_, line = t.line }
      end
    end
    fail(t.line, "No entiendo '" .. shown(t) .. "' aquí")
  end

  function p.comp(e, close, isDict)
    local l = pk().line
    local gens = {}
    while isKw("for") do
      nx()
      local names = { expectId() }; while acceptOp(",") do names[#names + 1] = expectId() end
      if not isKw("in") then fail(pk().line, "Falta 'in'") end nx()
      local it = p.orTest()
      local cond; if isKw("if") then nx(); cond = p.orTest() end
      gens[#gens + 1] = { names = names, it = it, cond = cond }
    end
    expectOp(close)
    return { t = "comp", e = (not isDict) and e or nil, kv = isDict and e or nil, gens = gens, dict = isDict, line = l }
  end

  local function trailer(e)
    while true do
      local t = pk()
      if isOp("(") then
        nx(); local args, kw = {}, {}
        while not isOp(")") do
          if pk().k == "id" and isOp("=", 1) then local kn = nx().v; nx(); kw[kn] = expr()
          elseif isOp("*") then nx(); args[#args + 1] = expr()
          else
            local a = expr()
            if isKw("for") then a = p.comp(a, ")"); args[#args + 1] = a; p.pos = p.pos - 1 break end
            args[#args + 1] = a
          end
          if not acceptOp(",") then break end
        end
        expectOp(")")
        e = { t = "call", f = e, args = args, kw = kw, line = t.line }
      elseif isOp("[") then
        nx()
        local a, b, isSlice
        if not isOp(":") then a = expr() end
        if acceptOp(":") then isSlice = true; if not isOp("]") then b = expr() end end
        expectOp("]")
        e = isSlice and { t = "slice", o = e, a = a, b = b, line = t.line } or { t = "idx", o = e, i = a, line = t.line }
      elseif isOp(".") then nx(); e = { t = "mem", o = e, n = expectId(), line = t.line }
      else break end
    end
    return e
  end

  local function power() local a = trailer(atom()); if isOp("**") then local l = nx().line; return { t = "bin", op = "**", a = a, b = p.factor(), line = l } end return a end
  function p.factor()
    if isOp("-") or isOp("+") or isOp("~") then local t = nx(); return { t = "un", op = t.v, a = p.factor(), line = t.line } end
    return power()
  end
  local function term() local a = p.factor(); while isOp("*") or isOp("/") or isOp("//") or isOp("%") do local t = nx(); a = { t = "bin", op = t.v, a = a, b = p.factor(), line = t.line } end return a end
  local function arith() local a = term(); while isOp("+") or isOp("-") do local t = nx(); a = { t = "bin", op = t.v, a = a, b = term(), line = t.line } end return a end
  local CMP = set("< > == != <= >=")
  local function comparison()
    local a = arith()
    local res
    while true do
      local t = pk(); local op
      if t.k == "op" and CMP[t.v] then op = t.v; nx()
      elseif isKw("in") then op = "in"; nx()
      elseif isKw("not") and isKw("in", 1) then op = "notin"; nx(); nx()
      elseif isKw("is") then nx(); if isKw("not") then nx(); op = "!=" else op = "==" end
      else break end
      local b = arith()
      local c = { t = "bin", op = op, a = a, b = b, line = t.line }
      if op == "in" or op == "notin" then c = { t = "in", e = a, list = b, neg = op == "notin", line = t.line } end
      res = res and { t = "bin", op = "&&", a = res, b = c, line = t.line } or c
      a = b
    end
    return res or a
  end
  local function notTest() if isKw("not") then local t = nx(); return { t = "un", op = "!", a = notTest(), line = t.line } end return comparison() end
  local function andTest() local a = notTest(); while isKw("and") do local t = nx(); a = { t = "bin", op = "&&", a = a, b = notTest(), line = t.line } end return a end
  function p.orTest() local a = andTest(); while isKw("or") do local t = nx(); a = { t = "bin", op = "||", a = a, b = andTest(), line = t.line } end return a end
  expr = function()
    if isKw("lambda") then return atom() end
    local a = p.orTest()
    if isKw("if") then local l = nx().line; local c = p.orTest(); if not isKw("else") then fail(pk().line, "Falta 'else' en la expresión") end nx(); return { t = "tern", c = c, a = a, b = expr(), line = l } end
    return a
  end
  local function exprList()
    local e = expr()
    if isOp(",") then local items = { e }; while acceptOp(",") do if pk().k == "nl" or isOp("=") then break end items[#items + 1] = expr() end; return { t = "list", items = items, tuple = true, line = e.line } end
    return e
  end

  suite = function()
    if pk().k ~= "nl" then local s = stmt(); return { s } end   -- if x: return
    nx()
    if pk().k ~= "indent" then fail(pk().line, "Falta la sangría (espacios) del bloque después de ':'") end
    nx()
    local body = {}
    while pk().k ~= "dedent" and pk().k ~= "eof" do body[#body + 1] = stmt() end
    if pk().k == "dedent" then nx() end
    return body
  end

  local AUG = set("+= -= *= /= %= //= **=")
  stmt = function()
    local t = pk()
    if t.k == "kw" then
      local v = t.v
      if v == "pass" then nx(); endLine(); return { t = "empty", line = t.line } end
      if v == "if" then
        nx(); local c = expr(); expectOp(":"); local a = suite()
        local node = { t = "if", c = c, a = a, line = t.line }
        local cur = node
        while isKw("elif") do local l = nx().line; local c2 = expr(); expectOp(":"); local n2 = { t = "if", c = c2, a = suite(), line = l }; cur.b = { n2 }; cur = n2 end
        if isKw("else") then nx(); expectOp(":"); cur.b = suite() end
        return node
      end
      if v == "while" then nx(); local c = expr(); expectOp(":"); return { t = "while", c = c, body = suite(), line = t.line } end
      if v == "for" then
        nx(); local names = { expectId() }
        while acceptOp(",") do names[#names + 1] = expectId() end
        if not isKw("in") then fail(pk().line, "Falta 'in' en el for") end nx()
        local it = exprList(); expectOp(":")
        return { t = "foreach", name = names[1], names = #names > 1 and names or nil, it = it, body = suite(), line = t.line }
      end
      if v == "return" then nx(); local e; if pk().k ~= "nl" then e = exprList() end; endLine(); return { t = "return", e = e, line = t.line } end
      if v == "break" then nx(); endLine(); return { t = "break", line = t.line } end
      if v == "continue" then nx(); endLine(); return { t = "continue", line = t.line } end
      if v == "yield" then nx(); local e; if pk().k ~= "nl" then e = expr() end; endLine(); return { t = "yield", e = e or { t = "null" }, line = t.line } end
      if v == "raise" then nx(); local e; if pk().k ~= "nl" then e = expr() end; endLine(); return { t = "throw", e = e, line = t.line } end
      if v == "global" or v == "nonlocal" then nx(); repeat expectId() until not acceptOp(","); endLine(); return { t = "empty", line = t.line } end
      if v == "import" or v == "from" then while pk().k ~= "nl" and pk().k ~= "eof" do nx() end; endLine(); return { t = "empty", line = t.line } end
      if v == "del" then nx(); local e = expr(); endLine(); return { t = "del", e = e, line = t.line } end
      if v == "assert" then nx(); local c = expr(); local m; if acceptOp(",") then m = expr() end; endLine(); return { t = "assert", c = c, m = m, line = t.line } end
      if v == "try" then
        nx(); expectOp(":"); local b = suite(); local cb, cn, fb
        while isKw("except") do nx(); if pk().k ~= "op" then expr(); if isKw("as") then nx(); cn = expectId() end end; expectOp(":"); cb = suite() end
        if isKw("finally") then nx(); expectOp(":"); fb = suite() end
        return { t = "try", body = b, catchBody = cb, catchName = cn, finally = fb, line = t.line }
      end
      if v == "with" then nx(); expr(); if isKw("as") then nx(); expectId() end; expectOp(":"); return { t = "block", body = suite(), line = t.line } end
      if v == "def" then return p.funcdef() end
      if v == "class" then return p.classdef() end
    end
    local e = exprList()
    if isOp(":") and e.t ~= "list" then   -- anotación  x: int = 5
      nx(); local ann = expr()
      local init; if acceptOp("=") then init = exprList() end
      endLine()
      return { t = "expr", e = { t = "assign", op = "=", l = e, r = init or { t = "null" }, ann = ann, line = t.line }, ann = ann, line = t.line }
    end
    if isOp("=") then
      local targets = { e }
      local r
      while acceptOp("=") do r = exprList(); targets[#targets + 1] = r end
      table.remove(targets)
      endLine()
      if #targets == 1 then return { t = "expr", e = { t = "assign", op = "=", l = targets[1], r = r, line = t.line }, line = t.line } end
      local body = {}
      for _, tg in ipairs(targets) do body[#body + 1] = { t = "expr", e = { t = "assign", op = "=", l = tg, r = r, line = t.line }, line = t.line } end
      return { t = "block", body = body, flat = true, line = t.line }
    end
    if pk().k == "op" and AUG[pk().v] then
      local op = nx().v; local r = exprList(); endLine()
      return { t = "expr", e = { t = "assign", op = op, l = e, r = r, line = t.line }, line = t.line }
    end
    endLine()
    return { t = "expr", e = e, line = t.line }
  end

  function p.funcdef()
    local l = nx().line
    local name = expectId()
    expectOp("(")
    local params = {}
    while not isOp(")") do
      if isOp("*") or isOp("**") then nx() end
      local pn = expectId()
      if acceptOp(":") then expr() end
      local def; if acceptOp("=") then def = expr() end
      params[#params + 1] = { name = pn, def = def }
      if not acceptOp(",") then break end
    end
    expectOp(")")
    local ret; if acceptOp("->") then ret = expr() end
    expectOp(":")
    return { t = "def", name = name, params = params, body = suite(), line = l }
  end

  function p.classdef()
    local l = nx().line
    local name = expectId()
    local bases = {}
    if acceptOp("(") then while not isOp(")") do local b = expr(); bases[#bases + 1] = b.n or (b.t == "mem" and b.n) or "?"; if not acceptOp(",") then break end end; expectOp(")") end
    expectOp(":")
    local body = suite()
    local cls = { t = "class", name = name, bases = bases, fields = {}, methods = {}, classes = {}, enums = {}, line = l, py = true }
    for _, s in ipairs(body) do
      if s.t == "def" then
        local params = {}
        local isStatic = false
        for k, prm in ipairs(s.params) do if k > 1 or (prm.name ~= "self" and prm.name ~= "cls") then params[#params + 1] = prm end end
        if s.params[1] == nil or (s.params[1].name ~= "self" and s.params[1].name ~= "cls") then isStatic = true end
        local mname = s.name == "__init__" and "__ctor" or s.name
        cls.methods[#cls.methods + 1] = { name = mname, params = params, body = s.body, line = s.line, mods = { static = isStatic, public = true } }
      elseif s.t == "expr" and s.e.t == "assign" and s.e.l.t == "id" then
        local ty
        local ann = s.e.ann
        if ann then ty = { name = ann.t == "id" and ann.n or (ann.t == "mem" and ann.n) or "object" } end
        cls.fields[#cls.fields + 1] = { name = s.e.l.n, init = s.e.r.t ~= "null" and s.e.r or nil, ty = ty, public = not s.e.l.n:find("^_"), line = s.line, attrs = {} }
      elseif s.t == "class" then cls.classes[#cls.classes + 1] = s
      elseif s.t == "empty" or (s.t == "expr" and s.e.t == "str") then
      else fail(s.line, "Dentro de la clase solo van variables (x = 5) y funciones (def ...)") end
    end
    return cls
  end

  function p.compUnit()
    local classes = {}
    while pk().k ~= "eof" do
      if pk().k == "nl" then nx()
      else
        local s = stmt()
        if s.t == "class" then classes[#classes + 1] = s
        elseif s.t == "empty" then
        elseif s.t == "expr" and s.e.t == "str" then
        else fail(s.line, "Aquí solo puede ir una clase:  class Nombre(MonoBehaviour):") end
      end
    end
    return classes
  end
  p.expr = expr
  return p
end

-- =====================================================================================================
-- Generador de Lua
-- =====================================================================================================
local LUA_KW = set("and break do else elseif end false for function goto if in local nil not or repeat return then true until while")
local function safeName(n) if LUA_KW[n] then return n .. "_" end return n end

-- métodos de Unity -> métodos que llama el motor
local LIFECYCLE = { Awake = "init", Start = "start", Update = "onUpdate", FixedUpdate = "onFixedUpdate", LateUpdate = "onPostUpdate",
  OnEnable = "onEnable", OnDisable = "onDisable", OnDestroy = "onDestroy", OnApplicationQuit = "onApplicationQuit",
  OnApplicationPause = "onApplicationPause", OnApplicationFocus = "onApplicationFocus",
  OnCollisionEnter = "onCollisionEnter", OnCollisionStay = "onCollisionStay", OnCollisionExit = "onCollisionExit",
  OnTriggerEnter = "onTriggerEnter", OnTriggerStay = "onTriggerStay", OnTriggerExit = "onTriggerExit",
  OnCollisionEnter2D = "onCollisionEnter2D", OnCollisionStay2D = "onCollisionStay2D", OnCollisionExit2D = "onCollisionExit2D",
  OnTriggerEnter2D = "onTriggerEnter2D", OnTriggerStay2D = "onTriggerStay2D", OnTriggerExit2D = "onTriggerExit2D",
  OnPointerClick = "onPointerClick", OnPointerDown = "onPointerDown", OnPointerUp = "onPointerUp", OnPointerEnter = "onPointerEnter", OnPointerExit = "onPointerExit" }
-- nombres en minúscula (Python: def update(self))
local LIFE_LOWER = {}
for k, v in pairs(LIFECYCLE) do
  LIFE_LOWER[k:lower()] = v
  local snake = (k:gsub("(%l)(%u)", "%1_%2")):lower()
  LIFE_LOWER[snake] = v
  LIFE_LOWER[(snake:gsub("2d$", "_2d"))] = v
  LIFE_LOWER[lowerFirst(k)] = v
end
local REGISTERED = set("onUpdate onFixedUpdate onPostUpdate")
local CALLBACK_WRAP = set("onCollisionEnter onCollisionStay onCollisionExit onTriggerEnter onTriggerStay onTriggerExit onCollisionEnter2D onCollisionStay2D onCollisionExit2D onTriggerEnter2D onTriggerStay2D onTriggerExit2D")

-- nombres globales de Unity que da el módulo Forja
local STATICS = set("ForjaGlobals ForjaVM Input Time Debug Mathf Vector2 Vector3 Vector4 Quaternion KeyCode Random GameObject Physics Physics2D SceneManager PlayerPrefs Color Application ForceMode ForceMode2D Space Screen Camera Rigidbody Rigidbody2D Collider Collider2D Collision Collision2D AudioSource Transform MonoBehaviour String Math System List Dictionary HashSet Queue Stack Console JMath Integer Float Double Boolean Character Arrays Collections Objects CPP std random math WaitForSeconds WaitForFixedUpdate WaitForEndOfFrame WaitUntil WaitWhile Coroutine")
-- funciones sueltas de Unity dentro de un MonoBehaviour
local SELF_FUNCS = { Instantiate = "F.Instantiate", Destroy = "F.Destroy", DestroyImmediate = "F.Destroy", print = "F.print", Print = "F.print",
  FindObjectOfType = "F.FindObjectOfType", FindAnyObjectByType = "F.FindObjectOfType", FindFirstObjectByType = "F.FindObjectOfType", FindObjectsOfType = "F.FindObjectsOfType", FindObjectsByType = "F.FindObjectsOfType", DontDestroyOnLoad = "F.DontDestroyOnLoad" }
-- funciones de Python
local PY_FUNCS = { print = "F.pyprint", len = "F.len", range = "F.range", str = "F.pystr", int = "F.int", float = "F.float", bool = "F.truth", abs = "math.abs",
  min = "F.min", max = "F.max", round = "F.round", list = "F.toList", dict = "F.Dict", sum = "F.sum", sorted = "F.sorted", reversed = "F.reversed",
  enumerate = "F.enumerate", zip = "F.zip", isinstance = "F.isinstance", type = "F.typeName", input = "F.input", any = "F.any", all = "F.all", set = "F.toSet", tuple = "F.toList", map = "F.map", filter = "F.filter", hasattr = "F.hasattr", getattr = "F.getattr", setattr = "F.setattr", ord = "string.byte", chr = "F.chr" }

local NUMT = set("int float double long short byte uint ulong ushort sbyte decimal Integer Float Double Long size_t unsigned signed")
local INTT = set("int long short byte uint ulong ushort sbyte Integer Long size_t unsigned signed")
local function tyKind(ty)
  if not ty then return nil end
  local n = ty.name
  if ty.arr and ty.arr > 0 then return "list" end
  if NUMT[n] then return INTT[n] and "int" or "num" end
  if n == "string" or n == "String" or n == "str" or n == "char" then return "str" end
  if n == "bool" or n == "boolean" then return "bool" end
  if n == "List" or n == "ArrayList" or n == "vector" or n == "LinkedList" or n == "list" or n == "array" or n == "deque" then return "list" end
  if n == "Dictionary" or n == "HashMap" or n == "map" or n == "unordered_map" or n == "dict" or n == "TreeMap" then return "dict" end
  return "obj:" .. n
end

local PROP_TYPES = { float = "float", double = "float", decimal = "float", Float = "float", Double = "float", int = "int", long = "int", short = "int", Integer = "int", Long = "int",
  bool = "bool", boolean = "bool", Boolean = "bool", string = "string", String = "string", str = "string", Vector2 = "vec2", Vector3 = "vec3", Vector4 = "vec4", Color = "color",
  GameObject = "entity", Transform = "entity" }

local function newEmitter(cls, lang, unit)
  local E = { out = {}, ind = 1, tmp = 0, scopes = {}, cls = cls, lang = lang, loops = {} }
  local fields, methods, statics = {}, {}, {}
  for _, f in ipairs(cls.fields) do fields[f.name] = f; if f.static then statics[f.name] = true end end
  for _, m in ipairs(cls.methods) do methods[m.name] = m; if m.mods and m.mods.static then statics[m.name] = true end end
  E.fields, E.methods, E.statics = fields, methods, statics
  local classNames = {}
  for _, c in ipairs(unit) do classNames[c.name] = c end
  for _, c in ipairs(cls.classes or {}) do classNames[c.name] = c end
  E.classNames = classNames
  local enums = {}
  for _, en in ipairs(cls.enums or {}) do enums[en.name] = en end
  for _, c in ipairs(unit) do if c.t == "enum" then enums[c.name] = c end end
  E.enums = enums

  function E.line(s) E.out[#E.out + 1] = string.rep("    ", E.ind) .. s end
  function E.push() E.scopes[#E.scopes + 1] = {} end
  function E.pop() table.remove(E.scopes) end
  function E.declare(n, kind) E.scopes[#E.scopes][n] = kind or "any" end
  function E.lookup(n) for i = #E.scopes, 1, -1 do local v = E.scopes[i][n]; if v then return v end end end
  function E.newTmp(base) E.tmp = E.tmp + 1; return "__" .. (base or "t") .. E.tmp end

  -- tipo aproximado de una expresión: "str", "num", "int", "bool", "list", "dict" o nil (no se sabe)
  function E.kind(e)
    if not e then return nil end
    local t = e.t
    if t == "num" then return (e.float or e.py and e.float) and "num" or "int" end
    if t == "str" or t == "interp" then return "str" end
    if t == "bool" then return "bool" end
    if t == "paren" then return E.kind(e.e) end
    if t == "list" then return "list" end
    if t == "dict" then return "dict" end
    if t == "cast" then local k = tyKind(e.ty); if k == "int" or k == "num" or k == "str" or k == "bool" then return k end end
    if t == "id" then local k = E.lookup(e.n); if k and k ~= "any" then return k end
      local f = fields[e.n]; if f and not E.lookup(e.n) then return f.kind end end
    if t == "mem" and e.o.t == "this" then local f = fields[e.n]; if f then return f.kind end end
    if t == "bin" then
      local op = e.op
      if op == "==" or op == "!=" or op == "<" or op == ">" or op == "<=" or op == ">=" or op == "&&" or op == "||" then return "bool" end
      local a, b = E.kind(e.a), E.kind(e.b)
      if op == "+" and (a == "str" or b == "str") then return "str" end
      if op == "/" and E.lang == "py" then return "num" end
      if (a == "int") and (b == "int") then return "int" end
      if (a == "int" or a == "num") and (b == "int" or b == "num") then return "num" end
      if op == "*" and (a == "list" or b == "list") then return "list" end
    end
    if t == "un" and e.op == "!" then return "bool" end
    if t == "un" and e.op == "-" then return E.kind(e.a) end
    if t == "in" or t == "is" then return "bool" end
    if t == "call" and e.f.t == "id" then
      local n = e.f.n
      if n == "str" or n == "String" then return "str" end
      if n == "len" or n == "int" then return "int" end
      if n == "float" then return "num" end
      local m = methods[n]; if m and m.ret then local k = tyKind(m.ret); if k and not k:find("^obj:") then return k end end
    end
    if t == "call" and e.f.t == "mem" and e.f.o.t == "id" and (e.f.o.n == "Mathf" or e.f.o.n == "Math" or e.f.o.n == "math") then return "num" end
    if t == "mem" and e.n == "deltaTime" then return "num" end
    if t == "comp" then return e.dict and "dict" or "list" end
    return nil
  end

  -- ---------------------------------- expresiones ----------------------------------
  local PREC = { ["or"] = 1, ["and"] = 2, ["=="] = 3, ["~="] = 3, ["<"] = 3, [">"] = 3, ["<="] = 3, [">="] = 3, [".."] = 4, ["+"] = 5, ["-"] = 5, ["*"] = 6, ["/"] = 6, ["//"] = 6, ["%"] = 6, ["^"] = 8 }

  local ex

  local function args(list, sep) local o = {} for i, a in ipairs(list) do o[i] = ex(a) end return table.concat(o, sep or ", ") end

  local STRF = ({ py = "F.pystr", java = "F.jstr", cpp = "F.cppstr" })[lang] or "F.str"
  E.STRF = STRF
  local function strOf(e) local k = E.kind(e); if k == "str" then return ex(e) end return STRF .. "(" .. ex(e) .. ")" end

  local TYPE_STATICS = { string = "String", String = "String", int = "F.CSInt", Integer = "F.CSInt", long = "F.CSInt", Long = "F.CSInt", float = "F.CSFloat", double = "F.CSFloat",
    Float = "F.CSFloat", Double = "F.CSFloat", bool = "F.CSBool", Boolean = "F.CSBool", char = "F.CSChar", Character = "F.CSChar", Arrays = "F.Arrays", Collections = "F.Arrays" }
  E.TYPE_STATICS = TYPE_STATICS
  local function isStaticTarget(o)
    if o.t ~= "id" then return false end
    if TYPE_STATICS[o.n] and not E.lookup(o.n) then return true end
    if E.lookup(o.n) then return false end
    if fields[o.n] then return false end
    return STATICS[o.n] or classNames[o.n] or enums[o.n] or (o.n:match("^%u") and not methods[o.n])
  end

  local function assignTarget(l)
    -- Unity: transform.position.x = 3 no se puede (struct); aquí sí, y se escribe con F.setMember
    return ex(l)
  end

  function E.callExpr(e)
    local f = e.f
    -- llamadas especiales por nombre
    if f.t == "id" and not E.lookup(f.n) then
      local n = f.n
      if n == "StartCoroutine" or n == "start_coroutine" then
        local a = e.args[1]
        if a and a.t == "call" then return "self:startCoroutine(function() return " .. ex(a) .. " end)" end
        if a and a.t == "str" then return "self:startCoroutine(\"" .. a.v .. "\")" end
        return "self:startCoroutine(" .. args(e.args) .. ")"
      end
      if n == "StopCoroutine" then return "self:stopCoroutine(" .. args(e.args) .. ")" end
      if n == "StopAllCoroutines" then return "self:stopAllCoroutines()" end
      if n == "Invoke" then return "self:invoke(" .. args(e.args) .. ")" end
      if n == "InvokeRepeating" then return "self:invokeRepeating(" .. args(e.args) .. ")" end
      if n == "CancelInvoke" then return "self:cancelInvoke(" .. args(e.args) .. ")" end
      if n == "GetComponent" or n == "GetComponentInChildren" or n == "GetComponentInParent" or n == "AddComponent" then
        local tn = e.gen and e.gen[1].name or (e.args[1] and (e.args[1].t == "str" and e.args[1].v or e.args[1].n)) or "?"
        return "F." .. n .. "(self, \"" .. tn .. "\")"
      end
      if n == "CompareTag" then return "F.go(self):CompareTag(" .. args(e.args) .. ")" end
      if n == "SendMessage" then return "F.SendMessage(self, " .. args(e.args) .. ")" end
      if SELF_FUNCS[n] and not methods[n] and not (E.lang == "py" and PY_FUNCS[n]) then return SELF_FUNCS[n] .. "(" .. args(e.args) .. ")" end
      if E.lang == "py" and PY_FUNCS[n] and not methods[n] then
        if n == "print" and e.kw and (e.kw["end"] or e.kw.sep) then return "F.pyprint(" .. args(e.args) .. ")" end
        if n == "sorted" and e.kw then return "F.sorted(" .. args(e.args) .. ", " .. (e.kw.key and ex(e.kw.key) or "nil") .. ", " .. (e.kw.reverse and ex(e.kw.reverse) or "false") .. ")" end
        if n == "round" and #e.args == 2 then return "F.round(" .. args(e.args) .. ")" end
        return PY_FUNCS[n] .. "(" .. args(e.args) .. ")"
      end
      if (n == "WaitForSeconds" or n == "WaitForSecondsRealtime" or n == "WaitForFixedUpdate" or n == "WaitForEndOfFrame" or n == "WaitUntil" or n == "WaitWhile") then
        return "F." .. n .. "(" .. args(e.args) .. ")"
      end
      if methods[n] then
        local m = methods[n]
        if m.mods and m.mods.static then return "F.statics." .. E.cls.name .. "." .. n .. "(" .. args(e.args) .. ")" end
        return "self:" .. safeName(n) .. "(" .. args(e.args) .. ")"
      end
      if classNames[n] and classNames[n] ~= E.cls then return n .. ".new(" .. args(e.args) .. ")" end   -- Python: Enemigo(3)
      if n == "printf" or n == "puts" then return "F.printf(" .. args(e.args) .. ")" end
      if n == "to_string" or n == "toString" then return "F.str(" .. args(e.args) .. ")" end
      if n == "stoi" or n == "atoi" then return "F.int(" .. args(e.args) .. ")" end
      if n == "stof" or n == "atof" or n == "stod" then return "F.float(" .. args(e.args) .. ")" end
      if n == "make_pair" then return "F.List({" .. args(e.args) .. "})" end
      if n == "abs" or n == "fabs" or n == "sqrt" or n == "sin" or n == "cos" or n == "tan" or n == "floor" or n == "ceil" or n == "pow" or n == "atan2" or n == "fmod" or n == "exp" or n == "log" then
        return "F.CPP." .. n .. "(" .. args(e.args) .. ")"
      end
    end
    -- métodos:  obj.Metodo(...)
    if f.t == "mem" then
      local o, n = f.o, f.n
      if o.t == "this" and E.lang ~= "py" then return E.callExpr({ t = "call", f = { t = "id", n = n }, args = e.args, gen = e.gen, kw = e.kw }) end
      if o.t == "this" and E.lang == "py" then
        if methods[n] then return "self:" .. safeName(n) .. "(" .. args(e.args) .. ")" end
        return E.callExpr({ t = "call", f = { t = "id", n = n }, args = e.args, gen = e.gen, kw = e.kw })
      end
      if o.t == "base" then return E.cls.name .. "__base." .. n .. "(self" .. (#e.args > 0 and ", " .. args(e.args) or "") .. ")" end
      if (n == "GetComponent" or n == "GetComponentInChildren" or n == "GetComponentInParent" or n == "AddComponent") then
        local tn = e.gen and e.gen[1].name or (e.args[1] and (e.args[1].t == "str" and e.args[1].v or e.args[1].n)) or "?"
        return "F." .. n .. "(" .. ex(o) .. ", \"" .. tn .. "\")"
      end
      -- std::cout << ...  ya se trató; System.out.println
      if o.t == "mem" and o.o.t == "id" and o.o.n == "System" and (o.n == "out" or o.n == "err") then return (n == "print" and "F.jwrite(" or n == "printf" and "F.printf(" or "F.jprint(") .. args(e.args) .. ")" end
      if o.t == "id" and o.n == "Console" and (n == "WriteLine" or n == "Write") then return "F.print(" .. args(e.args) .. ")" end
      if o.t == "id" and (o.n == "random" or o.n == "math") and E.lang == "py" and not E.lookup(o.n) then return "F.py" .. o.n .. "." .. n .. "(" .. args(e.args) .. ")" end
      if isStaticTarget(o) then
        if statics and classNames[o.n] == E.cls then return "F.statics." .. E.cls.name .. "." .. n .. "(" .. args(e.args) .. ")" end
        if classNames[o.n] then return o.n .. "." .. n .. "(" .. args(e.args) .. ")" end
        return ex(o) .. "." .. n .. "(" .. args(e.args) .. ")"
      end
      -- strings / listas: métodos comunes con el mismo nombre en todos los lenguajes
      return "F.call(" .. ex(o) .. ", \"" .. n .. "\"" .. (#e.args > 0 and ", " .. args(e.args) or "") .. ")"
    end
    if f.t == "lambda" or f.t == "paren" or f.t == "idx" or f.t == "call" then return ex(f) .. "(" .. args(e.args) .. ")" end
    if f.t == "id" then
      if E.lookup(f.n) then return safeName(f.n) .. "(" .. args(e.args) .. ")" end
      if fields[f.n] then return "self." .. f.n .. "(" .. args(e.args) .. ")" end
      return "F.global(\"" .. f.n .. "\")(" .. args(e.args) .. ")"
    end
    return ex(f) .. "(" .. args(e.args) .. ")"
  end

  local function interp(e)
    local parts = {}
    for _, pt in ipairs(e.parts) do
      if type(pt) == "string" then if pt ~= "" then parts[#parts + 1] = string.format("%q", pt) end
      elseif pt.fmt then parts[#parts + 1] = "F.format(" .. ex(pt.e) .. ", " .. string.format("%q", pt.fmt) .. ")"
      else parts[#parts + 1] = strOf(pt.e) end
    end
    if #parts == 0 then return '""' end
    if #parts == 1 and parts[1]:sub(1, 1) == '"' then return parts[1] end
    return "(" .. table.concat(parts, " .. ") .. ")"
  end

  local function cout(e)   -- std::cout << a << b << std::endl
    local items = {}
    local function walk(x) if x.t == "bin" and x.op == "<<" then walk(x.a); items[#items + 1] = x.b else items[#items + 1] = x end end
    walk(e)
    local head = items[1]
    if head.t == "id" and (head.n == "cout" or head.n == "cerr") then
      local parts, nl = {}, false
      for k = 2, #items do local it = items[k]; if it.t == "id" and it.n == "endl" then nl = true elseif it.t == "str" and it.v == "\n" then nl = true else parts[#parts + 1] = strOf(it) end end
      return "F.cout(" .. (#parts > 0 and table.concat(parts, " .. ") or '""') .. ", " .. tostring(nl) .. ")"
    end
    return nil
  end

  ex = function(e)
    local t = e.t
    if t == "num" then
      local v = e.v
      if math.type(v) == "integer" or (v == math.floor(v) and not e.float and math.abs(v) < 2^53) then return string.format("%d", v) end
      local s = string.format("%.15g", v); if tonumber(s) ~= v then s = string.format("%.17g", v) end
      if not s:find("[%.eEn]") then s = s .. ".0" end
      return s
    end
    if t == "str" then return string.format("%q", e.v):gsub("\\\n", "\\n") end
    if t == "bool" then return tostring(e.v) end
    if t == "null" then return "nil" end
    if t == "this" then return "self" end
    if t == "paren" then return "(" .. ex(e.e) .. ")" end
    if t == "interp" then return interp(e) end
    if t == "id" then
      local n = e.n
      if E.lookup(n) then return safeName(n) end
      if fields[n] then
        if fields[n].static or fields[n].const then return "F.statics." .. E.cls.name .. "." .. n end
        return "self." .. n
      end
      if methods[n] then return "function(...) return self:" .. safeName(n) .. "(...) end" end
      if n == "transform" then return "F.tr(self)" end
      if n == "gameObject" then return "F.go(self)" end
      if n == "name" or n == "tag" then return "F.go(self)." .. n end
      if n == "enabled" then return "self.enabled" end
      if enums[n] then return "F.statics." .. E.cls.name .. "." .. n end
      if E.TYPE_STATICS[n] then return E.TYPE_STATICS[n] end
      if classNames[n] then return n end
      if STATICS[n] then return n end
      if E.lang == "cpp" and (n == "endl") then return '"\\n"' end
      if E.lang == "py" and PY_FUNCS[n] then return PY_FUNCS[n] end
      return "F.global(\"" .. n .. "\")"
    end
    if t == "mem" then
      local o, n = e.o, e.n
      if o.t == "this" then
        if fields[n] then if fields[n].static then return "F.statics." .. E.cls.name .. "." .. n end return "self." .. n end
        if methods[n] then return "function(...) return self:" .. safeName(n) .. "(...) end" end
        if n == "transform" or n == "gameObject" or n == "name" or n == "tag" then return ex({ t = "id", n = n, line = e.line }) end
        return "self." .. n
      end
      if o.t == "id" and enums[o.n] and not E.lookup(o.n) then return string.format("%q", n) end
      if o.t == "id" and o.n == E.cls.name and statics[n] then return "F.statics." .. E.cls.name .. "." .. n end
      if o.t == "id" and (o.n == "std") then return "F.CPP." .. n end
      if n == "Length" or n == "Count" or n == "length" then
        if not (o.t == "id" and isStaticTarget(o)) then return "F.len(" .. ex(o) .. ")" end
      end
      if o.t == "id" and (o.n == "random" or o.n == "math") and E.lang == "py" and not E.lookup(o.n) then return "F.py" .. o.n .. "." .. n end
      if isStaticTarget(o) then return ex(o) .. "." .. n end
      return "F.get(" .. ex(o) .. ", \"" .. n .. "\")"
    end
    if t == "idx" then return "F.index(" .. ex(e.o) .. ", " .. ex(e.i) .. ")" end
    if t == "slice" then return "F.slice(" .. ex(e.o) .. ", " .. (e.a and ex(e.a) or "nil") .. ", " .. (e.b and ex(e.b) or "nil") .. ")" end
    if t == "call" then return E.callExpr(e) end
    if t == "new" then
      local n = e.ty.name
      local kind = tyKind(e.ty)
      if kind == "list" or n == "HashSet" or n == "Queue" or n == "Stack" or n == "set" or n == "unordered_set" or n == "queue" or n == "stack" or n == "LinkedList" then
        local items = e.init and args(e.init) or ""
        if #e.args == 1 and E.kind(e.args[1]) == "list" then return "F.List(" .. ex(e.args[1]) .. ")" end
        return "F.List({" .. items .. "})"
      end
      if kind == "dict" then
        if e.init then local ps = {} for _, it in ipairs(e.init) do if it.t == "list" and it.items[2] then ps[#ps + 1] = "{" .. ex(it.items[1]) .. ", " .. ex(it.items[2]) .. "}" end end return "F.Dict({" .. table.concat(ps, ", ") .. "})" end
        return "F.Dict()"
      end
      if n == "String" or n == "string" then return #e.args > 0 and strOf(e.args[1]) or '""' end
      if n == "Random" then return "F.JRandom()" end
      if n:find("^Wait") then return "F." .. n .. "(" .. args(e.args) .. ")" end
      if n == "Vector2" or n == "Vector3" or n == "Vector4" or n == "Quaternion" or n == "Color" or n == "GameObject" then return n .. "(" .. args(e.args) .. ")" end
      if n == "StringBuilder" then return "F.StringBuilder(" .. args(e.args) .. ")" end
      if n == "Exception" or n:find("Exception$") or n:find("Error$") then return (#e.args > 0 and ex(e.args[1]) or string.format("%q", n)) end
      if classNames[n] then return n .. ".new(" .. args(e.args) .. ")" end
      return "F.new(\"" .. n .. "\"" .. (#e.args > 0 and ", " .. args(e.args) or "") .. ")"
    end
    if t == "newarr" then
      local k = tyKind({ name = e.ty.name })
      local fill = (k == "int" or k == "num") and "0" or (k == "bool" and "false" or "nil")
      return "F.Array(" .. (e.size and ex(e.size) or "0") .. ", " .. fill .. ")"
    end
    if t == "list" then
      if e.set then return "F.toSet({" .. args(e.items) .. "})" end
      return "F.List({" .. args(e.items) .. "})"
    end
    if t == "dict" then
      local ps = {}
      for _, pr in ipairs(e.pairs) do ps[#ps + 1] = "{" .. ex(pr.k) .. ", " .. ex(pr.v) .. "}" end
      return "F.Dict({" .. table.concat(ps, ", ") .. "})"
    end
    if t == "comp" then
      -- [x*x for x in xs if x > 1]  ->  función que arma la lista
      local saveOut, saveInd = E.out, E.ind
      E.out = {}; E.ind = 1
      E.push()
      local res = E.newTmp("r")
      E.line("local " .. res .. " = " .. (e.dict and "F.Dict()" or "F.List({})"))
      local closers = 0
      for _, g in ipairs(e.gens) do
        for _, nm in ipairs(g.names) do E.declare(nm) end
        local names = {}
        for k, nm in ipairs(g.names) do names[k] = safeName(nm) end
        E.line("for _, " .. (#names == 1 and names[1] or "__v") .. " in F.iter(" .. ex(g.it) .. ") do")
        E.ind = E.ind + 1; closers = closers + 1
        if #names > 1 then E.line("local " .. table.concat(names, ", ") .. " = F.unpack(__v)") end
        if g.cond then E.line("if F.truth(" .. ex(g.cond) .. ") then"); E.ind = E.ind + 1; closers = closers + 1 end
      end
      if e.dict then E.line("F.index_set(" .. res .. ", " .. ex(e.kv.k) .. ", " .. ex(e.kv.v) .. ")")
      else E.line(res .. ":append(" .. ex(e.e) .. ")") end
      for _ = 1, closers do E.ind = E.ind - 1; E.line("end") end
      E.line("return " .. res)
      E.pop()
      local body = table.concat(E.out, " ")
      E.out, E.ind = saveOut, saveInd
      return "(function() " .. body .. " end)()"
    end
    if t == "lambda" then
      E.push()
      local ps = {}
      for k, pn in ipairs(e.params) do E.declare(pn); ps[k] = safeName(pn) end
      local s
      if e.expr then s = "function(" .. table.concat(ps, ", ") .. ") return " .. ex(e.expr) .. " end"
      else
        local saveOut, saveInd = E.out, E.ind
        E.out = {}; E.ind = 1
        E.stmts(e.body)
        local body = table.concat(E.out, " ")
        E.out, E.ind = saveOut, saveInd
        s = "function(" .. table.concat(ps, ", ") .. ") " .. body .. " end"
      end
      E.pop()
      return "(" .. s .. ")"
    end
    if t == "cast" then
      local k = tyKind(e.ty)
      if k == "int" then return "F.int(" .. ex(e.e) .. ")" end
      if k == "num" then return "F.float(" .. ex(e.e) .. ")" end
      if k == "str" then return strOf(e.e) end
      return ex(e.e)
    end
    if t == "is" then return "F.isinstance(" .. ex(e.e) .. ", \"" .. e.ty.name .. "\")" end
    if t == "in" then local s = "F.contains(" .. ex(e.list) .. ", " .. ex(e.e) .. ")"; if e.neg then s = "not " .. s end return s end
    if t == "coalesce" then return "F.coalesce(" .. ex(e.a) .. ", " .. ex(e.b) .. ")" end
    if t == "tern" then return "F.tern(" .. E.cond(e.c) .. ", function() return " .. ex(e.a) .. " end, function() return " .. ex(e.b) .. " end)" end
    if t == "un" then
      if e.op == "!" then return "not " .. E.wrapNot(e.a) end
      if e.op == "-" then return "-" .. E.atom(e.a) end
      if e.op == "~" then return "~" .. E.atom(e.a) end
      return ex(e.a)
    end
    if t == "pre" or t == "post" then
      -- x++ dentro de una expresión: se vuelve una función que cambia y devuelve
      local tgt = ex(e.a)
      local d = e.op == "++" and "+ 1" or "- 1"
      if t == "pre" then return "(function() " .. tgt .. " = " .. tgt .. " " .. d .. " return " .. tgt .. " end)()" end
      return "(function() local __o = " .. tgt .. " " .. tgt .. " = __o " .. d .. " return __o end)()"
    end
    if t == "assign" then
      -- asignación dentro de una expresión (while ((x = f()) != null)): poco común
      local saveOut = E.out; E.out = {}
      E.assign(e)
      local body = table.concat(E.out, " "); E.out = saveOut
      return "(function() " .. body .. " return " .. ex(e.l) .. " end)()"
    end
    if t == "bin" then
      local op = e.op
      if op == "<<" and E.lang == "cpp" then local c = cout(e); if c then return c end end
      if op == "&&" then return E.cond(e.a) .. " and " .. E.cond(e.b) end
      if op == "||" then
        if E.lang == "py" then return "F.pyor(" .. ex(e.a) .. ", function() return " .. ex(e.b) .. " end)" end
        return E.cond(e.a) .. " or " .. E.cond(e.b)
      end
      if op == "==" or op == "!=" then
        local s = "F.eq(" .. ex(e.a) .. ", " .. ex(e.b) .. ")"
        local ka, kb = E.kind(e.a), E.kind(e.b)
        if (ka == "int" or ka == "num" or ka == "bool" or ka == "str") and ka == kb then s = E.atom(e.a) .. " == " .. E.atom(e.b) end
        if e.b.t == "null" or e.a.t == "null" then s = "F.isnull(" .. ex(e.a.t == "null" and e.b or e.a) .. ")" end
        if op == "!=" then return "not " .. "(" .. s .. ")" end
        return s
      end
      if op == "<" or op == ">" or op == "<=" or op == ">=" then return E.atom(e.a) .. " " .. op .. " " .. E.atom(e.b) end
      local ka, kb = E.kind(e.a), E.kind(e.b)
      if op == "+" then
        if ka == "str" or kb == "str" then
          -- "a" + 1 + 2  en C# es "a12": se respeta el orden de izquierda a derecha
          return strOf(e.a) .. " .. " .. strOf(e.b)
        end
        if (ka == "int" or ka == "num") and (kb == "int" or kb == "num") then return E.atom(e.a) .. " + " .. E.atom(e.b) end
        if ka == "list" then return "F.add(" .. ex(e.a) .. ", " .. ex(e.b) .. ")" end
        return "F.add(" .. ex(e.a) .. ", " .. ex(e.b) .. ")"
      end
      if op == "/" then
        if E.lang ~= "py" and ka == "int" and kb == "int" then return "F.idiv(" .. ex(e.a) .. ", " .. ex(e.b) .. ")" end
        if (ka == "int" or ka == "num") and (kb == "int" or kb == "num") then return E.atom(e.a) .. " / " .. E.atom(e.b) end
        return "F.div(" .. ex(e.a) .. ", " .. ex(e.b) .. ")"
      end
      if op == "//" then return "F.floordiv(" .. ex(e.a) .. ", " .. ex(e.b) .. ")" end
      if op == "%" then
        if ka == "str" then return "F.pyformat(" .. ex(e.a) .. ", " .. ex(e.b) .. ")" end
        if E.lang == "py" then return E.atom(e.a) .. " % " .. E.atom(e.b) end
        return "math.fmod(" .. ex(e.a) .. ", " .. ex(e.b) .. ")"
      end
      if op == "**" then return "F.pow(" .. ex(e.a) .. ", " .. ex(e.b) .. ")" end
      if op == "*" then
        if (ka == "int" or ka == "num") and (kb == "int" or kb == "num") then return E.atom(e.a) .. " * " .. E.atom(e.b) end
        return "F.mul(" .. ex(e.a) .. ", " .. ex(e.b) .. ")"
      end
      if op == "-" then
        if (ka == "int" or ka == "num") and (kb == "int" or kb == "num") then return E.atom(e.a) .. " - " .. E.atom(e.b) end
        return "F.sub(" .. ex(e.a) .. ", " .. ex(e.b) .. ")"
      end
      if op == "&" then return E.atom(e.a) .. " & " .. E.atom(e.b) end
      if op == "|" then return E.atom(e.a) .. " | " .. E.atom(e.b) end
      if op == "^" then return E.atom(e.a) .. " ~ " .. E.atom(e.b) end
      fail(e.line, "Operador no soportado: " .. op)
    end
    fail(e.line, "No sé convertir esto (" .. tostring(t) .. ")")
  end
  E.ex = ex

  -- una expresión como operando (con paréntesis si hace falta)
  function E.atom(e)
    local s = ex(e)
    if e.t == "bin" or e.t == "un" or e.t == "tern" or e.t == "in" or (e.t == "num" and e.v < 0) then return "(" .. s .. ")" end
    return s
  end
  function E.wrapNot(e) local s = E.cond(e); if e.t == "bin" or e.t == "in" or e.t == "is" then return "(" .. s .. ")" end return s end
  -- condición: en Python una lista vacía o 0 es falso; en C# ya es bool
  function E.cond(e)
    local k = E.kind(e)
    if k == "bool" then
      if e.t == "bin" and (e.op == "&&" or e.op == "||") then return "(" .. ex(e) .. ")" end
      return ex(e)
    end
    if E.lang == "py" or E.lang == "cpp" then return "F.truth(" .. ex(e) .. ")" end
    return ex(e)
  end

  -- ---------------------------------- sentencias ----------------------------------
  function E.assign(e)
    local l, r, op = e.l, e.r, e.op
    -- a, b = b, a
    if l.t == "list" and l.tuple then
      local names = {}
      for k, it in ipairs(l.items) do
        if it.t == "id" and not E.lookup(it.n) and not fields[it.n] then E.declare(it.n); E.line("local " .. safeName(it.n)) end
        names[k] = ex(it)
      end
      if r.t == "list" and r.tuple then E.line(table.concat(names, ", ") .. " = " .. args(r.items))
      else E.line(table.concat(names, ", ") .. " = F.unpack(" .. ex(r) .. ")") end
      return
    end
    if l.t == "id" and E.lang == "py" and not E.lookup(l.n) and not fields[l.n] and l.n ~= "transform" then
      -- Python: la primera asignación crea la variable local
      local k = E.kind(r)
      E.declare(l.n, k or "any")
      E.line("local " .. safeName(l.n) .. " = " .. ex(r))
      return
    end
    local target
    local setter
    if l.t == "idx" then setter = function(v) E.line("F.index_set(" .. ex(l.o) .. ", " .. ex(l.i) .. ", " .. v .. ")") end; target = ex(l)
    elseif l.t == "mem" and not (l.o.t == "this") and not (l.o.t == "id" and isStaticTarget(l.o)) then
      setter = function(v) E.line("F.set(" .. ex(l.o) .. ", \"" .. l.n .. "\", " .. v .. ")") end; target = ex(l)
    else target = ex(l); setter = function(v) E.line(target .. " = " .. v) end end
    if op == "=" then setter(ex(r)) return end
    if op == "??=" then setter("F.coalesce(" .. target .. ", " .. ex(r) .. ")") return end
    local bop = op:sub(1, -2)
    local fake = { t = "bin", op = bop, a = l, b = r, line = e.line }
    if bop == "&&" or bop == "||" then fake.op = bop end
    setter(ex(fake))
  end

  function E.stmts(list) for _, s in ipairs(list) do E.stmt(s) end end

  function E.loopBody(body, contLabel, after)
    E.line("do"); E.ind = E.ind + 1
    E.push(); E.stmts(body); E.pop()
    E.ind = E.ind - 1; E.line("end")
    if contLabel.used then E.line("::" .. contLabel.name .. "::") end
    if after then after() end
  end

  function E.stmt(s)
    local t = s.t
    if t == "empty" then return end
    if t == "block" then
      if s.flat then E.stmts(s.body) return end
      E.line("do"); E.ind = E.ind + 1; E.push(); E.stmts(s.body); E.pop(); E.ind = E.ind - 1; E.line("end"); return
    end
    if t == "local" then
      local k = tyKind(s.ty)
      for _, d in ipairs(s.decls) do
        local kind = k
        if (s.ty.name == "var" or s.ty.name == "auto") and d.init then kind = E.kind(d.init) end
        if kind and kind:find("^obj:") then kind = "any" end
        local init = d.init and ex(d.init)
        if not init then
          if kind == "int" or kind == "num" then init = "0" elseif kind == "bool" then init = "false"
          elseif kind == "list" then init = "F.List({})" elseif kind == "dict" then init = "F.Dict()" elseif kind == "str" and E.lang == "cpp" then init = '""' end
        end
        E.declare(d.name, kind or "any")
        E.line("local " .. safeName(d.name) .. (init and (" = " .. init) or ""))
      end
      return
    end
    if t == "expr" then
      local e = s.e
      if e.t == "assign" then E.assign(e) return end
      if e.t == "post" or e.t == "pre" then
        E.assign({ t = "assign", op = e.op == "++" and "+=" or "-=", l = e.a, r = { t = "num", v = 1 }, line = s.line }) return
      end
      if e.t == "str" then return end   -- docstring
      local code = ex(e)
      if e.t == "call" or code:find("^F%.cout") then E.line(code) else E.line("local _ = " .. code) end
      return
    end
    if t == "if" then
      E.line("if " .. E.cond(s.c) .. " then"); E.ind = E.ind + 1; E.push(); E.stmts(s.a); E.pop(); E.ind = E.ind - 1
      local b = s.b
      while b do
        if #b == 1 and b[1].t == "if" then
          E.line("elseif " .. E.cond(b[1].c) .. " then"); E.ind = E.ind + 1; E.push(); E.stmts(b[1].a); E.pop(); E.ind = E.ind - 1
          b = b[1].b
        else
          E.line("else"); E.ind = E.ind + 1; E.push(); E.stmts(b); E.pop(); E.ind = E.ind - 1
          b = nil
        end
      end
      E.line("end"); return
    end
    if t == "while" or t == "dowhile" or t == "for" or t == "foreach" then
      local lbl = { name = E.newTmp("continue"), used = false }
      E.loops[#E.loops + 1] = lbl
      if t == "while" then
        E.line("while " .. E.cond(s.c) .. " do"); E.ind = E.ind + 1
        E.loopBody(s.body, lbl)
        E.ind = E.ind - 1; E.line("end")
      elseif t == "dowhile" then
        E.line("repeat"); E.ind = E.ind + 1
        E.loopBody(s.body, lbl)
        E.line("local __c = " .. E.cond(s.c))
        E.ind = E.ind - 1; E.line("until not __c")
      elseif t == "for" then
        E.line("do"); E.ind = E.ind + 1; E.push()
        if s.init then E.stmt(s.init) end
        E.line("while " .. (s.c and E.cond(s.c) or "true") .. " do"); E.ind = E.ind + 1
        E.loopBody(s.body, lbl, function() E.stmts(s.steps) end)
        E.ind = E.ind - 1; E.line("end")
        E.pop(); E.ind = E.ind - 1; E.line("end")
      else   -- foreach
        E.push()
        local it = s.it
        -- for i in range(a, b, s): bucle numérico de Lua (rápido)
        if it.t == "call" and it.f.t == "id" and it.f.n == "range" and E.lang == "py" and #it.args >= 1 and #it.args <= 3 and not s.names then
          local a, b, st = "0", nil, nil
          if #it.args == 1 then b = E.atom(it.args[1]) else a = ex(it.args[1]); b = E.atom(it.args[2]) end
          if #it.args == 3 then st = it.args[3] end
          E.declare(s.name, "int")
          if not st then E.line("for " .. safeName(s.name) .. " = " .. a .. ", " .. b .. " - 1 do")
          elseif st.t == "num" or (st.t == "un" and st.op == "-" and st.a.t == "num") then
            local neg = st.t == "un"
            E.line("for " .. safeName(s.name) .. " = " .. a .. ", " .. b .. (neg and " + 1" or " - 1") .. ", " .. ex(st) .. " do")
          else E.line("for _, " .. safeName(s.name) .. " in F.iter(F.range(" .. args(it.args) .. ")) do") end
        else
          for _, nm in ipairs(s.names or { s.name }) do E.declare(nm) end
          if s.names then
            local names = {}
            for k, nm in ipairs(s.names) do names[k] = safeName(nm) end
            E.line("for _, __v in F.iter(" .. ex(it) .. ") do"); E.ind = E.ind + 1
            E.line("local " .. table.concat(names, ", ") .. " = F.unpack(__v)"); E.ind = E.ind - 1
          else
            E.line("for _, " .. safeName(s.name) .. " in F.iter(" .. ex(it) .. ") do")
          end
        end
        E.ind = E.ind + 1
        E.loopBody(s.body, lbl)
        E.ind = E.ind - 1; E.line("end")
        E.pop()
      end
      table.remove(E.loops)
      return
    end
    if t == "break" then E.line("break") return end
    if t == "continue" then local l = E.loops[#E.loops]; if not l then fail(s.line, "'continue' fuera de un ciclo") end l.used = true; E.line("goto " .. l.name) return end
    if t == "return" then
      if E.inCtor then E.line("do return self end") return end
      if s.e then
        if s.e.t == "list" and s.e.tuple then E.line("do return F.List({" .. args(s.e.items) .. "}) end") else E.line("do return " .. ex(s.e) .. " end") end
      else E.line("do return end") end
      return
    end
    if t == "yield" then
      local e = s.e
      E.line("F.yield(" .. ((e and e.t ~= "null") and ex(e) or "nil") .. ")")
      return
    end
    if t == "throw" then E.line("error(" .. (s.e and ex(s.e) or '"error"') .. ", 0)") return end
    if t == "del" then
      local e = s.e
      if e.t == "idx" then E.line("F.del(" .. ex(e.o) .. ", " .. ex(e.i) .. ")") end
      return
    end
    if t == "assert" then E.line("assert(" .. E.cond(s.c) .. (s.m and (", " .. ex(s.m)) or "") .. ")") return end
    if t == "switch" then
      local v = E.newTmp("s")
      E.line("local " .. v .. " = " .. ex(s.e))
      E.line("repeat"); E.ind = E.ind + 1
      local first = true
      local default
      for _, cs in ipairs(s.cases) do
        if cs.default and #cs.vals == 0 then default = cs
        else
          local conds = {}
          for k, val in ipairs(cs.vals) do conds[k] = "F.eq(" .. v .. ", " .. ex(val) .. ")" end
          E.line((first and "if " or "elseif ") .. table.concat(conds, " or ") .. " then"); first = false
          E.ind = E.ind + 1; E.push(); E.stmts(cs.body); E.pop(); E.ind = E.ind - 1
          if cs.default then default = nil end
        end
      end
      if default then
        if first then E.line("do") else E.line("else") end
        E.ind = E.ind + 1; E.push(); E.stmts(default.body); E.pop(); E.ind = E.ind - 1
        E.line("end")
      elseif not first then E.line("end") end
      E.ind = E.ind - 1; E.line("until true")
      return
    end
    if t == "try" then
      E.line("do"); E.ind = E.ind + 1
      E.line("local __ok, __err = pcall(function()"); E.ind = E.ind + 1; E.push(); E.stmts(s.body); E.pop(); E.ind = E.ind - 1; E.line("end)")
      if s.catchBody then
        E.line("if not __ok then"); E.ind = E.ind + 1; E.push()
        if s.catchName then E.declare(s.catchName); E.line("local " .. safeName(s.catchName) .. " = F.exception(__err)") end
        E.stmts(s.catchBody); E.pop(); E.ind = E.ind - 1; E.line("end")
      end
      if s.finally then E.push(); E.stmts(s.finally); E.pop() end
      if not s.catchBody then E.line("if not __ok then error(__err, 0) end") end
      E.ind = E.ind - 1; E.line("end")
      return
    end
    if t == "def" then   -- función dentro de una función (Python)
      E.declare(s.name)
      local ps = {}
      E.push()
      for k, prm in ipairs(s.params) do E.declare(prm.name); ps[k] = safeName(prm.name) end
      E.line("local function " .. safeName(s.name) .. "(" .. table.concat(ps, ", ") .. ")"); E.ind = E.ind + 1
      E.stmts(s.body); E.ind = E.ind - 1; E.line("end")
      E.pop()
      return
    end
    fail(s.line, "No sé convertir esta línea (" .. tostring(t) .. ")")
  end

  return E
end

local function defaultValue(f)
  if not f.init then return nil end
  local e = f.init
  if e.t == "un" and e.op == "-" and e.a.t == "num" then return -e.a.v end
  if e.t == "num" or e.t == "str" or e.t == "bool" then return e.v end
  return nil
end

local function emitMethodBody(E, m, lname)
  E.push()
  local ps = {}
  for k, prm in ipairs(m.params) do E.declare(prm.name, tyKind(prm.ty) or "any"); ps[k] = safeName(prm.name) end
  E.line(("function %s:%s(%s)"):format(E.cls.name, lname, table.concat(ps, ", ")))
  E.ind = E.ind + 1
  for _, prm in ipairs(m.params) do if prm.def then E.line(("if %s == nil then %s = %s end"):format(safeName(prm.name), safeName(prm.name), E.ex(prm.def))) end end
  if CALLBACK_WRAP[lname] and m.params[1] then E.line(("%s = F.wrap(%s)"):format(safeName(m.params[1].name), safeName(m.params[1].name))) end
  return ps
end

local function emitBehaviour(cls, lang, unit)
  local E = newEmitter(cls, lang, unit)
  local L = function(s) E.line(s) end
  E.ind = 0
  for _, f in ipairs(cls.fields) do
    local k = tyKind(f.ty)
    if not k and f.init then k = E.kind(f.init) end
    if k and k:find("^obj:") then k = nil end
    f.kind = k
  end
  L("-- Generado por Forja 3D desde " .. cls.name .. "." .. lang .. ". No lo edites: cambia el archivo original.")
  L("local F = require(\"Forja\")")
  L("local Input, Time, Debug, Mathf, Vector2, Vector3, Vector4, Quaternion, KeyCode, Random, GameObject, Physics, Physics2D, SceneManager, PlayerPrefs, Color, Application, ForceMode, ForceMode2D, Space, Screen, Camera, Math, String, Console, Coroutine =")
  L("      F.Input, F.Time, F.Debug, F.Mathf, F.Vector2, F.Vector3, F.Vector4, F.Quaternion, F.KeyCode, F.Random, F.GameObject, F.Physics, F.Physics2D, F.SceneManager, F.PlayerPrefs, F.Color, F.Application, F.ForceMode, F.ForceMode2D, F.Space, F.Screen, F.Camera, F.JMath, F.JString, F.Console, F.Coroutine")
  L("local ForjaGlobals, ForjaVM = F.Globals, F.VM")
  for _, c in ipairs(unit) do if c ~= cls and c.t == "class" then L("local " .. c.name .. " = F.class(\"" .. c.name .. "\")") end end
  for _, c in ipairs(cls.classes or {}) do L("local " .. c.name .. " = F.class(\"" .. c.name .. "\")") end
  L("")
  -- propiedades del Inspector (los campos públicos con valor simple)
  local props = {}
  for _, f in ipairs(cls.fields) do
    if f.public and not f.static and not f.const then
      local tn = f.ty and PROP_TYPES[f.ty.name]
      if not tn and f.init then local k = E.kind(f.init); tn = k == "int" and "int" or k == "num" and "float" or k == "str" and "string" or k == "bool" and "bool" or nil end
      if f.ty and f.ty.name == "GameObject" and f.name:lower():find("prefab") then tn = "Prefab" end
      if lang == "py" and f.init and f.init.t == "num" and not f.ty then tn = f.init.float and "float" or "float" end
      if tn then
        local d = defaultValue(f)
        local entry = ("{ name = %q, type = %q"):format(f.name, tn)
        if d ~= nil then entry = entry .. ", default = " .. (type(d) == "string" and string.format("%q", d) or tostring(d)) end
        local hdr = f.attrs and f.attrs.Header; if type(hdr) == "table" and hdr[1] and hdr[1].t == "str" then entry = entry .. (", header = %q"):format(hdr[1].v) end
        local rng = f.attrs and f.attrs.Range; if type(rng) == "table" and rng[2] then entry = entry .. (", min = %s, max = %s"):format(E.ex(rng[1]), E.ex(rng[2])) end
        local tip = f.attrs and f.attrs.Tooltip; if type(tip) == "table" and tip[1] and tip[1].t == "str" then entry = entry .. (", tooltip = %q"):format(tip[1].v) end
        props[#props + 1] = entry .. " },"
        f.isProp = true
      end
    end
  end
  L("---@class " .. cls.name .. " : ScriptInstance")
  L("local " .. cls.name .. " = { properties = {")
  for _, pr in ipairs(props) do L("    " .. pr) end
  L("} }")
  L("")
  -- campos estáticos y enums (compartidos por todas las copias)
  local hasStatic = false
  for _, f in ipairs(cls.fields) do if f.static or f.const then hasStatic = true end end
  if hasStatic or #cls.enums > 0 then
    L("do")
    L("    local S = F.statics." .. cls.name)
    for _, en in ipairs(cls.enums) do
      local vs = {}
      for k, v in ipairs(en.values) do vs[k] = ("%s = %q"):format(v, v) end
      L("    S." .. en.name .. " = { " .. table.concat(vs, ", ") .. " }")
    end
    E.push()
    for _, f in ipairs(cls.fields) do if f.static or f.const then L(("    if S.%s == nil then S.%s = %s end"):format(f.name, f.name, f.init and E.ex(f.init) or (f.kind == "int" or f.kind == "num") and "0" or f.kind == "list" and "F.List({})" or f.kind == "bool" and "false" or "nil")) end end
    E.pop()
    L("end")
    L("")
  end
  -- métodos
  local lifeNames = {}
  local function lifeName(n)
    if LIFECYCLE[n] then return LIFECYCLE[n] end
    if lang == "py" and LIFE_LOWER[n] then return LIFE_LOWER[n] end
    return nil
  end
  local userInit
  for _, m in ipairs(cls.methods) do
    local ln = lifeName(m.name)
    if ln == "init" then userInit = m end
    if ln then lifeNames[ln] = m end
  end
  -- init: crea los campos, registra los updates y corre Awake
  E.ind = 0
  L("function " .. cls.name .. ":init()")
  E.ind = 1
  L("F.setup(self)")
  E.push()
  for _, f in ipairs(cls.fields) do
    if not f.static and not f.const then
      if f.isProp then
        if f.init and defaultValue(f) == nil then L(("if self.%s == nil then self.%s = %s end"):format(f.name, f.name, E.ex(f.init))) end
      else
        local v = f.init and E.ex(f.init)
        if not v then v = (f.kind == "int" or f.kind == "num") and "0" or f.kind == "bool" and "false" or f.kind == "list" and "F.List({})" or f.kind == "dict" and "F.Dict()" or nil end
        if v then L(("self.%s = %s"):format(f.name, v)) end
      end
    end
  end
  E.pop()
  for ev in pairs(REGISTERED) do if lifeNames[ev] then L(("RegisterEngineEvent(self, %q)"):format(ev)) end end
  if userInit then L("self:" .. "__Awake()") end
  E.ind = 0
  L("end")
  L("")
  for _, m in ipairs(cls.methods) do
    local ln = lifeName(m.name) or safeName(m.name)
    if ln == "init" then ln = "__Awake" end
    if m.name == "__ctor" then ln = "__ctor" end
    E.ind = 0
    if m.mods and m.mods.static then
      E.push()
      local ps = {}
      for k, prm in ipairs(m.params) do E.declare(prm.name, tyKind(prm.ty) or "any"); ps[k] = safeName(prm.name) end
      L(("function F.statics.%s.%s(%s)"):format(cls.name, m.name, table.concat(ps, ", ")))
      E.ind = 1
      E.stmts(m.body)
      E.pop()
      E.ind = 0; L("end"); L("")
    else
      emitMethodBody(E, m, ln)
      E.stmts(m.body)
      E.pop()
      E.ind = 0; L("end")
      -- el mismo método también con el nombre de Unity, para llamarlo desde otros scripts o con Invoke
      if ln ~= m.name and ln ~= "__Awake" then L(("%s.%s = %s.%s"):format(cls.name, m.name, cls.name, ln)) end
      L("")
    end
  end
  return E
end

-- clase normal (no MonoBehaviour): tabla con .new()
local function emitPlainClass(cls, lang, unit, E0)
  local E = newEmitter(cls, lang, unit)
  E.out = E0.out
  E.ind = 0
  for _, f in ipairs(cls.fields) do local k = tyKind(f.ty); if not k and f.init then k = E.kind(f.init) end; if k and k:find("^obj:") then k = nil end; f.kind = k end
  local L = function(s) E.line(s) end
  local base = cls.bases[1]
  if base and E.classNames[base] then L(("setmetatable(%s, { __index = %s })"):format(cls.name, base)); L(("local %s__base = %s"):format(cls.name, base)) end
  L(("%s.__index = %s"):format(cls.name, cls.name))
  local ctor
  for _, m in ipairs(cls.methods) do if m.name == "__ctor" then ctor = m end end
  L(("function %s.new(...)"):format(cls.name))
  E.ind = 1
  L(("local self = setmetatable({}, %s)"):format(cls.name))
  E.push()
  for _, f in ipairs(cls.fields) do
    if not f.static then
      local v = f.init and E.ex(f.init) or ((f.kind == "int" or f.kind == "num") and "0" or f.kind == "bool" and "false" or f.kind == "list" and "F.List({})" or nil)
      if v then L(("self.%s = %s"):format(f.name, v)) end
    end
  end
  E.pop()
  if ctor then L("self:__ctor(...)") end
  L("return self")
  E.ind = 0
  L("end")
  for _, m in ipairs(cls.methods) do
    if m.mods and m.mods.static then
      E.push(); local ps = {}
      for k, prm in ipairs(m.params) do E.declare(prm.name, tyKind(prm.ty) or "any"); ps[k] = safeName(prm.name) end
      L(("function %s.%s(%s)"):format(cls.name, m.name, table.concat(ps, ", "))); E.ind = 1; E.stmts(m.body); E.ind = 0; L("end"); E.pop()
    else
      if m.name == "__ctor" then E.inCtor = false end
      local mn = m.name == "__str__" and "__tostring" or m.name == "ToString" and "__tostring" or m.name == "toString" and "__tostring" or safeName(m.name)
      emitMethodBody(E, m, mn)
      E.stmts(m.body)
      E.pop()
      E.ind = 0; L("end")
      if mn == "__tostring" then L(("%s.__tostring = function(s) return s:__tostring() end"):format(cls.name)) end
    end
  end
  L("")
end

local function isBehaviour(c)
  for _, b in ipairs(c.bases or {}) do if b == "MonoBehaviour" or b == "NetworkBehaviour" then return true end end
  return false
end

function M.parse(src, lang)
  lang = lang or "cs"
  if lang == "py" then return parserPy(lexPy(src)).compUnit() end
  return parserC(lexC(src), lang).compUnit()
end

-- devuelve el código Lua, o nil y { line, message }

-- =====================================================================================================
-- Bloques de Forja (.bloques, JSON) -> C# estilo Unity -> (el mismo camino de C#) -> Lua
-- =====================================================================================================
local J = {}
do   -- JSON propio (leer y escribir)
  local function skip(s, i) local _, e = s:find("^[ \n\r\t]*", i); return e + 1 end
  local esc = { b = "\b", f = "\f", n = "\n", r = "\r", t = "\t", ['"'] = '"', ["\\"] = "\\", ["/"] = "/" }
  local function str(s, i)
    local out, j = {}, i + 1
    while true do
      local c = s:sub(j, j)
      if c == "" then error("JSON: texto sin cerrar") end
      if c == '"' then return table.concat(out), j + 1 end
      if c == "\\" then
        local e = s:sub(j + 1, j + 1)
        if e == "u" then
          local cp = tonumber(s:sub(j + 2, j + 5), 16); j = j + 6
          if cp >= 0xD800 and cp <= 0xDBFF and s:sub(j, j + 1) == "\\u" then local lo = tonumber(s:sub(j + 2, j + 5), 16); cp = 0x10000 + (cp - 0xD800) * 0x400 + (lo - 0xDC00); j = j + 6 end
          out[#out + 1] = utf8.char(cp)
        else out[#out + 1] = esc[e] or e; j = j + 2 end
      else out[#out + 1] = c; j = j + 1 end
    end
  end
  local val
  val = function(s, i)
    i = skip(s, i)
    local c = s:sub(i, i)
    if c == "{" then
      local o = {}; i = skip(s, i + 1)
      if s:sub(i, i) == "}" then return o, i + 1 end
      while true do
        local k; k, i = str(s, skip(s, i)); i = skip(s, i)
        if s:sub(i, i) ~= ":" then error("JSON: falta ':'") end
        o[k], i = val(s, i + 1); i = skip(s, i)
        local d = s:sub(i, i); i = i + 1
        if d == "}" then return o, i end
        if d ~= "," then error("JSON: falta ','") end
      end
    elseif c == "[" then
      local a = { __array = true }; i = skip(s, i + 1)
      if s:sub(i, i) == "]" then return a, i + 1 end
      while true do
        a[#a + 1], i = val(s, i); i = skip(s, i)
        local d = s:sub(i, i); i = i + 1
        if d == "]" then return a, i end
        if d ~= "," then error("JSON: falta ','") end
      end
    elseif c == '"' then return str(s, i)
    elseif s:sub(i, i + 3) == "true" then return true, i + 4
    elseif s:sub(i, i + 4) == "false" then return false, i + 5
    elseif s:sub(i, i + 3) == "null" then return nil, i + 4
    else
      local _, e = s:find("^%-?%d+%.?%d*[eE]?[%+%-]?%d*", i)
      if not e then error("JSON: no entiendo '" .. s:sub(i, i + 10) .. "'") end
      return tonumber(s:sub(i, e)), e + 1
    end
  end
  function J.decode(s) local v = val(s, 1); return v end
end
M.json = J

local B = {}
local function S(v) if v == nil then return "" end return tostring(v) end
local function N(v) return tonumber(v) or 0 end
local function L(d, k) local v = d and d[k]; if type(v) == "table" then return v end return {} end
local function E(d, k) local v = d and d[k]; if type(v) == "table" then return v end return nil end
local CSKW = set("int float string bool class public private void new return if else for while object base this var event params default in is as")
local function ident(s, fallback)
  if s == nil or s == "" then return fallback or "x" end
  local map = { ["á"] = "a", ["é"] = "e", ["í"] = "i", ["ó"] = "o", ["ú"] = "u", ["ñ"] = "n", ["Á"] = "A", ["É"] = "E", ["Í"] = "I", ["Ó"] = "O", ["Ú"] = "U", ["Ñ"] = "N", ["ü"] = "u" }
  s = s:gsub("[\xC3][\x80-\xBF]", function(c) return map[c] or "_" end)
  local r = s:gsub("[^%w_]", "_"):gsub("^_+", ""):gsub("_+$", "")
  if r == "" then return fallback or "x" end
  if r:match("^%d") then r = "_" .. r end
  if CSKW[r] then r = r .. "_" end
  return r
end
local function pascal(s)
  local id = ident(s, "Funcion")
  local out = {}
  for p in id:gmatch("[^_]+") do out[#out + 1] = p:sub(1, 1):upper() .. p:sub(2) end
  local r = table.concat(out); if r == "" then r = "Funcion" end
  if r:match("^%d") then r = "_" .. r end
  return r
end
local function F(v) v = N(v); local s; if v == math.floor(v) and math.abs(v) < 1e15 then s = string.format("%d", v) else s = string.format("%.10g", v) end return s .. "f" end
local function Q(s) return '"' .. S(s):gsub("\\", "\\\\"):gsub('"', '\\"'):gsub("\n", "\\n") .. '"' end
local KEYS = { Space = "Space", Enter = "Return", Escape = "Escape", Tab = "Tab", Backspace = "Backspace", ArrowLeft = "LeftArrow", ArrowRight = "RightArrow",
  ArrowUp = "UpArrow", ArrowDown = "DownArrow", ShiftLeft = "LeftShift", ControlLeft = "LeftControl", AltLeft = "LeftAlt", Mouse0 = "Mouse0", Mouse1 = "Mouse1" }
local function keyCode(k)
  k = S(k)
  if k:match("^Key%u$") then return "KeyCode." .. k:sub(4) end
  if k:match("^Digit%d$") then return "KeyCode.Alpha" .. k:sub(6) end
  if KEYS[k] then return "KeyCode." .. KEYS[k] end
  if k:match("^%u$") then return "KeyCode." .. k end
  return "KeyCode.Space"
end
local function prettyKey(k)
  k = S(k)
  if k:match("^Key") then return k:sub(4) end
  if k:match("^Digit") then return k:sub(6) end
  local P = { Space = "Espacio", ArrowLeft = "Izquierda", ArrowRight = "Derecha", ArrowUp = "Arriba", ArrowDown = "Abajo", ShiftLeft = "Shift", ControlLeft = "Ctrl", AltLeft = "Alt", Mouse0 = "ClicIzq", Mouse1 = "ClicDer", any = "Cualquiera" }
  return P[k] or k
end
local function keyTest(k, mode)   -- mode: GetKey / GetKeyDown / GetKeyUp
  if S(k) == "any" then return mode == "GetKeyDown" and "Input.anyKeyDown" or "Input.anyKey" end
  return "Input." .. mode .. "(" .. keyCode(k) .. ")"
end

local function needsCo(body)
  for _, d in ipairs(body) do
    if type(d) == "table" and not d.off then
      local t = S(d.t)
      if t == "wait" or t == "waitUntil" or t == "forever" or t == "until" or (t == "while" and not d.noWait) then return true end
      if t == "if" then for _, br in ipairs(L(d, "branches")) do if needsCo(L(br, "body")) then return true end end
      elseif type(d.body) == "table" and needsCo(d.body) then return true end
    end
  end
  return false
end
local function hasReturnValue(body)
  for _, d in ipairs(body) do
    if type(d) == "table" then
      if S(d.t) == "return" and d.expr then return true end
      if type(d.body) == "table" and hasReturnValue(d.body) then return true end
      if S(d.t) == "if" then for _, br in ipairs(L(d, "branches")) do if hasReturnValue(L(br, "body")) then return true end end end
    end
  end
  return false
end

local PARAMS = { Colisionador = "otro", Valor = "valor", ["Valor 2"] = "valor2", ["Valor 3"] = "valor3", Mensaje = "mensaje", ["Quién llama"] = "gameObject" }

function B.toCSharp(doc, className)
  local c = { is2D = doc.is2D ~= false and doc.mode ~= "3d", fields = {}, fieldOrder = {}, objFields = {}, objOrder = {}, locals = {}, prms = {}, methods = {}, funcs = {}, tmp = 0, loops = 0, helpers = {} }
  local function addField(code) if not c.fields[code] then c.fields[code] = true; c.fieldOrder[#c.fieldOrder + 1] = code end end
  local Ex, Stmts, SetCode, CallCode
  local function localName(name) local id = ident(name); if c.prms[id] or id == "otro" or id == "rb" or id == "anim" then id = id .. "Local" end return id end
  local function isSelf(e) return e == nil or S(e.e) == "self" end
  local function obj(e) if isSelf(e) then return "gameObject" end return Ex(e).c end
  local function tr(e) local ob = obj(e); return ob == "gameObject" and "transform" or ob .. ".transform" end
  local function rb(e) if isSelf(e) then c.needRb = true; return "rb" end return obj(e) .. ".GetComponent<" .. (c.is2D and "Rigidbody2D" or "Rigidbody") .. ">()" end
  local function V(code, t) return { c = code, t = t } end

  Ex = function(e)
    if e == nil then return V("0f", "float") end
    local k = S(e.e)
    local function sub(key) return Ex(E(e, key)) end
    if k == "num" then return V(F(e.v), "float") end
    if k == "str" then return V(Q(e.v), "string") end
    if k == "bool" then return V(e.v and "true" or "false", "bool") end
    if k == "color" then
      local h = S(e.v):gsub("#", "")
      local r, g, b = tonumber(h:sub(1, 2), 16) or 255, tonumber(h:sub(3, 4), 16) or 255, tonumber(h:sub(5, 6), 16) or 255
      return V(("new Color(%sf, %sf, %sf)"):format(string.format("%.3g", r / 255), string.format("%.3g", g / 255), string.format("%.3g", b / 255)), "Color")
    end
    if k == "var" then local n = localName(S(e.name)); if c.locals[n] then return V(n, c.locals[n]) end return V("0f", "float") end
    if k == "gvar" then return V("ForjaGlobals.Num(" .. Q(e.name) .. ")", "float") end
    if k == "self" then return V("gameObject", "GameObject") end
    if k == "param" then
      local n = PARAMS[S(e.name)] or "valor"
      local isObj = S(e.name) == "Colisionador" or S(e.name) == "Quién llama"
      if n ~= "gameObject" and not c.prms[n] then return isObj and V("null", "GameObject") or V("0f", "float") end
      return V(n, isObj and "GameObject" or "float")
    end
    if k == "player" then return V('GameObject.FindWithTag("Player")', "GameObject") end
    if k == "obj" then return V("GameObject.Find(" .. Q(e.name) .. ")", "GameObject") end
    if k == "findTag" then return V("GameObject.FindWithTag(" .. Q(e.tag) .. ")", "GameObject") end
    if k == "none" then return V("null", "GameObject") end
    if k == "prop" then return B.propGet(c, E(e, "target"), S(e.prop), { obj = obj, tr = tr, rb = rb, V = V }) end
    if k == "call" then return V(CallCode(e), "GameObject") end
    if k == "sysprop" then
      local p = S(e.prop)
      local m = { time = "Time.timeSinceLevelLoad", deltaTime = "Time.deltaTime", frame = "Time.frameCount", mouseX = "Input.mousePosition.x", mouseY = "Input.mousePosition.y",
        screenW = "Screen.width", screenH = "Screen.height", timeScale = "Time.timeScale", fps = "(1f / Time.smoothDeltaTime)" }
      if p == "scene" then return V("SceneManager.GetActiveScene().name", "string") end
      return V(m[p] or "0f", "float")
    end
    if k == "arith" then
      local a, b = sub("a"), sub("b"); local op = S(e.op); op = op == "×" and "*" or op == "÷" and "/" or op
      return V("(" .. a.c .. " " .. op .. " " .. b.c .. ")", ((a.t == "string" or b.t == "string") and op == "+") and "string" or "float")
    end
    if k == "mod" then return V("(" .. sub("a").c .. " % " .. sub("b").c .. ")", "float") end
    if k == "cmp" then
      local op = S(e.op); op = ({ ["="] = "==", ["≠"] = "!=", ["≥"] = ">=", ["≤"] = "<=" })[op] or op
      return V("(" .. sub("a").c .. " " .. op .. " " .. sub("b").c .. ")", "bool")
    end
    if k == "and" then return V("(" .. sub("a").c .. " && " .. sub("b").c .. ")", "bool") end
    if k == "or" then return V("(" .. sub("a").c .. " || " .. sub("b").c .. ")", "bool") end
    if k == "not" then return V("!" .. sub("a").c, "bool") end
    if k == "rand" then
      local ea, eb = E(e, "a"), E(e, "b")
      if ea and eb and S(ea.e) == "num" and S(eb.e) == "num" and N(ea.v) % 1 == 0 and N(eb.v) % 1 == 0 then return V(("Random.Range(%d, %d)"):format(N(ea.v), N(eb.v) + 1), "float") end
      return V("Random.Range(" .. sub("a").c .. ", " .. sub("b").c .. ")", "float")
    end
    if k == "chance" then return V("(Random.value * 100f < " .. sub("a").c .. ")", "bool") end
    if k == "cond" then return V("(" .. sub("c").c .. " ? " .. sub("a").c .. " : " .. sub("b").c .. ")", sub("a").t) end
    if k == "clamp" then return V("Mathf.Clamp(" .. sub("a").c .. ", " .. sub("b").c .. ", " .. sub("c").c .. ")", "float") end
    if k == "math" then
      local a = sub("a").c
      local m = { round = "Mathf.Round(%s)", floor = "Mathf.Floor(%s)", ceil = "Mathf.Ceil(%s)", abs = "Mathf.Abs(%s)", sqrt = "Mathf.Sqrt(%s)", sin = "Mathf.Sin(%s * Mathf.Deg2Rad)",
        cos = "Mathf.Cos(%s * Mathf.Deg2Rad)", tan = "Mathf.Tan(%s * Mathf.Deg2Rad)", sign = "Mathf.Sign(%s)", neg = "-%s" }
      return V((m[S(e.fn)] or "%s"):format(a), "float")
    end
    if k == "math2" then
      local a, b = sub("a").c, sub("b").c
      local fn = S(e.fn)
      if fn == "min" then return V("Mathf.Min(" .. a .. ", " .. b .. ")", "float") end
      if fn == "max" then return V("Mathf.Max(" .. a .. ", " .. b .. ")", "float") end
      if fn == "pow" then return V("Mathf.Pow(" .. a .. ", " .. b .. ")", "float") end
      if fn == "atan2" then return V("Mathf.Atan2(" .. a .. ", " .. b .. ") * Mathf.Rad2Deg", "float") end
      return V("Mathf.Sqrt(" .. a .. " * " .. a .. " + " .. b .. " * " .. b .. ")", "float")
    end
    if k == "keyDown" then return V(keyTest(e.key, "GetKey"), "bool") end
    if k == "keyPressed" then return V(keyTest(e.key, "GetKeyDown"), "bool") end
    if k == "axis" then return V("Input.GetAxisRaw(" .. Q(e.name) .. ")", "float") end
    if k == "dist" then return V("Vector3.Distance(" .. tr(E(e, "a")) .. ".position, " .. tr(E(e, "b")) .. ".position)", "float") end
    if k == "exists" then return V("(" .. sub("a").c .. " != null)", "bool") end
    if k == "isTeam" then return V("(" .. sub("a").c .. ".tag == " .. Q(e.team) .. ")", "bool") end
    if k == "toStr" then return V(sub("a").c .. ".ToString()", "string") end
    if k == "toNum" then return V("float.Parse(" .. sub("a").c .. ".ToString())", "float") end
    if k == "len" then return V(sub("a").c .. ".Length", "float") end
    if k == "callf" then local f = pascal(S(e.name)); if c.funcs[f] then return V(f .. "()", "float") end return V("0f", "float") end
    return V("0f", "float")
  end

  SetCode = function(s)
    local tg = E(s, "target"); local prop, op = S(s.prop), S(s.op); if op == "" then op = "=" end
    local v = Ex(E(s, "expr")); local ek = S(tg and tg.e)
    if prop == "" and ek == "gvar" then
      local n = S(tg.name)
      if op == "=" then return "ForjaGlobals.Set(" .. Q(n) .. ", " .. v.c .. ");" end
      if op == "+=" then return "ForjaGlobals.Add(" .. Q(n) .. ", " .. v.c .. ");" end
      if op == "-=" then return "ForjaGlobals.Add(" .. Q(n) .. ", -(" .. v.c .. "));" end
      return "ForjaGlobals.Set(" .. Q(n) .. ", ForjaGlobals.Num(" .. Q(n) .. ") " .. op:sub(1, 1) .. " " .. v.c .. ");"
    end
    if prop == "" and ek == "var" then
      local n = localName(S(tg.name))
      if not c.locals[n] then c.locals[n] = v.t; return (v.t == "GameObject" and "GameObject" or v.t) .. " " .. n .. " = " .. v.c .. ";" end
      return n .. " " .. op .. " " .. v.c .. ";"
    end
    local key = prop:find("%.") and (prop:find("^Var%.") and prop or prop:sub(prop:find("%.") + 1)) or prop
    if key:find("^Var%.") then
      local fld = ident(key:sub(5))
      if isSelf(tg) then if not c.objFields[fld] then c.objFields[fld] = v.t == "string" and "string" or "float"; c.objOrder[#c.objOrder + 1] = fld end return fld .. " " .. op .. " " .. v.c .. ";" end
      return "ForjaVM.SetVar(" .. obj(tg) .. ", " .. Q(fld) .. ", " .. Q(op) .. ", " .. v.c .. ");"
    end
    local trn = tr(tg)
    local function vec(field, comp) c.tmp = c.tmp + 1; local t = "p" .. c.tmp; return "{ Vector3 " .. t .. " = " .. field .. "; " .. t .. "." .. comp .. " " .. op .. " " .. v.c .. "; " .. field .. " = " .. t .. "; }" end
    if key == "x" or key == "y" or key == "z" then return vec(trn .. ".position", key) end
    if key == "rotX" then return vec(trn .. ".eulerAngles", "x") end
    if key == "rotY" then return vec(trn .. ".eulerAngles", "y") end
    if key == "rotZ" or key == "angle" then return vec(trn .. ".eulerAngles", "z") end
    if key == "scale" then if op == "=" then return trn .. ".localScale = Vector3.one * " .. v.c .. ";" end return "ForjaVM.ScaleBy(" .. trn .. ", " .. Q(op) .. ", " .. v.c .. ");" end
    if key == "velX" or key == "vx" or key == "velY" or key == "vy" or key == "velZ" then
      local comp = (key == "velX" or key == "vx") and "x" or (key == "velZ") and "z" or "y"
      local r = rb(tg)
      if c.is2D then c.tmp = c.tmp + 1; local t = "vel" .. c.tmp; return "{ Vector2 " .. t .. " = " .. r .. ".velocity; " .. t .. "." .. comp .. " " .. op .. " " .. v.c .. "; " .. r .. ".velocity = " .. t .. "; }" end
      return vec(r .. ".velocity", comp)
    end
    if key == "active" then return obj(tg) .. ".SetActive(" .. v.c .. ");" end
    if key == "name" then return obj(tg) .. ".name = " .. v.c .. ";" end
    if key == "tag" then return obj(tg) .. ".tag = " .. v.c .. ";" end
    if key == "visible" then return "ForjaVM.SetVisible(" .. obj(tg) .. ", " .. v.c .. ");" end
    if key == "color" then return "ForjaVM.SetColor(" .. obj(tg) .. ", " .. v.c .. ");" end
    if key == "text" then return "ForjaVM.SetText(" .. obj(tg) .. ", " .. v.c .. ");" end
    return "// (cambiar \"" .. key .. "\" no se usa en Forja 3D)"
  end

  CallCode = function(s)
    local fn = S(s.fn); local tg = E(s, "target"); local args = L(s, "args")
    local name = fn:find("%.") and fn:sub(fn:find("%.") + 1) or fn
    local function A(i) local a = args[i + 1]; if a then return Ex(a).c end return "0f" end
    local function AS(i) local a = args[i + 1]; if a then return Ex(a).c end return '""' end
    local trn, ob = tr(tg), obj(tg)
    if fn:find("^System%.") then
      if name == "broadcast" then return "ForjaVM.Broadcast(" .. AS(0) .. ")" end
      if name == "scene" then return "SceneManager.LoadScene(" .. AS(0) .. ")" end
      if name == "restart" then return "SceneManager.LoadScene(SceneManager.GetActiveScene().name)" end
      if name == "timeScale" then return "Time.timeScale = " .. A(0) end
      if name == "shake" then return "ForjaVM.Shake(" .. A(0) .. ", " .. A(1) .. ")" end
      return "// (\"" .. fn .. "\" no se usa en Forja 3D)"
    end
    if name == "move" then return trn .. ".position += new Vector3(" .. A(0) .. ", " .. A(1) .. ", " .. A(2) .. ")" end
    if name == "rotate" then return trn .. ".Rotate(" .. A(0) .. ", " .. A(1) .. ", " .. A(2) .. ")" end
    if name == "moveTo" then return trn .. ".position = new Vector3(" .. A(0) .. ", " .. A(1) .. ", " .. A(2) .. ")" end
    if name == "moveToward" then return trn .. ".position = Vector3.MoveTowards(" .. trn .. ".position, " .. A(0) .. ".transform.position, " .. A(1) .. " * Time.deltaTime)" end
    if name == "lookAt" then
      if c.is2D then c.tmp = c.tmp + 1; local d = "dir" .. c.tmp; return "{ Vector3 " .. d .. " = " .. A(0) .. ".transform.position - " .. trn .. ".position; " .. trn .. ".eulerAngles = new Vector3(0, 0, Mathf.Atan2(" .. d .. ".y, " .. d .. ".x) * Mathf.Rad2Deg); }" end
      return trn .. ".LookAt(" .. A(0) .. ".transform)"
    end
    if name == "jump" then local r = rb(tg); if c.is2D then return r .. ".velocity = new Vector2(" .. r .. ".velocity.x, " .. A(0) .. ")" end return r .. ".AddForce(Vector3.up * " .. A(0) .. ", ForceMode.VelocityChange)" end
    if name == "push" then local r = rb(tg); if c.is2D then return r .. ".AddForce(new Vector2(" .. A(0) .. ", " .. A(1) .. "), ForceMode2D.Impulse)" end return r .. ".AddForce(new Vector3(" .. A(0) .. ", " .. A(1) .. ", " .. A(2) .. "), ForceMode.Impulse)" end
    if name == "velocity" then local r = rb(tg); if c.is2D then return r .. ".velocity = new Vector2(" .. A(0) .. ", " .. A(1) .. ")" end return r .. ".velocity = new Vector3(" .. A(0) .. ", " .. A(1) .. ", " .. A(2) .. ")" end
    if name == "walk" then
      local r = rb(tg)
      if c.is2D then return "{ float h = Input.GetAxisRaw(\"Horizontal\"); " .. r .. ".velocity = new Vector2(h * " .. A(0) .. ", " .. r .. ".velocity.y); }" end
      return "{ Vector3 dir = new Vector3(Input.GetAxisRaw(\"Horizontal\"), 0, Input.GetAxisRaw(\"Vertical\")).normalized; " .. r .. ".velocity = new Vector3(dir.x * " .. A(0) .. ", " .. r .. ".velocity.y, dir.z * " .. A(0) .. "); }"
    end
    local function animOf() if isSelf(tg) then c.needAnim = true; return "anim" end return ob .. ".GetComponentInChildren<Animator>()" end
    if name == "anim" then return animOf() .. ".Play(" .. AS(0) .. ")" end
    if name == "animTrigger" then return animOf() .. ".SetTrigger(" .. AS(0) .. ")" end
    if name == "animBool" then return animOf() .. ".SetBool(" .. AS(0) .. ", " .. A(1) .. ")" end
    if name == "animFloat" then return animOf() .. ".SetFloat(" .. AS(0) .. ", " .. A(1) .. ")" end
    if name == "sound" then return "ForjaVM.PlaySound(gameObject, " .. AS(0) .. ", " .. A(1) .. ")" end
    if name == "spawn" then return "Instantiate(" .. AS(0) .. ", " .. trn .. ".position + new Vector3(" .. A(1) .. ", " .. A(2) .. ", " .. A(3) .. "), " .. trn .. ".rotation)" end
    if name == "destroy" then return "Destroy(" .. ob .. ", " .. A(0) .. ")" end
    if name == "setActive" then return ob .. ".SetActive(" .. A(0) .. ")" end
    if name == "color" then return "ForjaVM.SetColor(" .. ob .. ", " .. A(0) .. ")" end
    if name == "scale" then return trn .. ".localScale = Vector3.one * " .. A(0) end
    if name == "say" then return "Debug.Log(" .. ob .. ".name + \" dice: \" + ForjaVM.Interp(" .. AS(0) .. "))" end
    if name == "text" then return "ForjaVM.SetText(" .. ob .. ", ForjaVM.Interp(" .. AS(0) .. "))" end
    if name == "message" then return ob .. ".SendMessage(" .. AS(0) .. ", " .. A(1) .. ")" end
    return "// (\"" .. fn .. "\" no se usa en Forja 3D)"
  end

  local function stmt(s, ind, o)
    local I = string.rep("    ", ind); local t = S(s.t)
    local function block(list, extraLast, loop)
      o[#o + 1] = I .. "{"
      if loop then c.loops = c.loops + 1 end
      Stmts(list, ind + 1, o)
      if loop then c.loops = c.loops - 1 end
      if extraLast then o[#o + 1] = I .. "    " .. extraLast end
      o[#o + 1] = I .. "}"
    end
    if t == "let" then
      local n = localName(S(s.name)); local v = Ex(E(s, "expr"))
      if c.locals[n] then o[#o + 1] = I .. n .. " = " .. v.c .. ";" else c.locals[n] = v.t; o[#o + 1] = I .. (v.t == "GameObject" and "GameObject" or v.t) .. " " .. n .. " = " .. v.c .. ";" end
    elseif t == "set" then o[#o + 1] = I .. SetCode(s)
    elseif t == "call" then local cc = CallCode(s); o[#o + 1] = I .. cc .. ((cc:find("^{") or cc:find("^//")) and "" or ";")
    elseif t == "if" then
      local first = true
      for _, br in ipairs(L(s, "branches")) do
        if br.cond then o[#o + 1] = I .. (first and "if (" or "else if (") .. Ex(br.cond).c .. ")" else o[#o + 1] = I .. "else" end
        first = false
        block(L(br, "body"))
      end
    elseif t == "repeat" then c.tmp = c.tmp + 1; local v = "i" .. c.tmp; o[#o + 1] = I .. "for (int " .. v .. " = 0; " .. v .. " < " .. Ex(E(s, "n")).c .. "; " .. v .. "++)"; block(L(s, "body"), nil, true)
    elseif t == "forVar" then local n = localName(S(s.name)); c.locals[n] = "float"; o[#o + 1] = I .. "for (float " .. n .. " = " .. Ex(E(s, "from")).c .. "; " .. n .. " <= " .. Ex(E(s, "to")).c .. "; " .. n .. "++)"; block(L(s, "body"), nil, true)
    elseif t == "forever" then o[#o + 1] = I .. "while (true)"; block(L(s, "body"), "yield return null;", true)
    elseif t == "while" then o[#o + 1] = I .. "while (" .. Ex(E(s, "cond")).c .. ")"; block(L(s, "body"), (not s.noWait) and "yield return null;" or nil, true)
    elseif t == "until" then o[#o + 1] = I .. "while (!(" .. Ex(E(s, "cond")).c .. "))"; block(L(s, "body"), "yield return null;", true)
    elseif t == "forEach" then local n = ident(S(s.name), "objeto"); c.locals[n] = "GameObject"; o[#o + 1] = I .. "foreach (GameObject " .. n .. " in GameObject.FindGameObjectsWithTag(" .. Q(s.value) .. "))"; block(L(s, "body"), nil, true)
    elseif t == "forList" then local n = ident(S(s.name), "elemento"); c.locals[n] = "object"; o[#o + 1] = I .. "foreach (var " .. n .. " in " .. Ex(E(s, "l")).c .. ")"; block(L(s, "body"), nil, true)
    elseif t == "wait" then o[#o + 1] = I .. "yield return new WaitForSeconds(" .. Ex(E(s, "secs")).c .. ");"
    elseif t == "waitUntil" then o[#o + 1] = I .. "yield return new WaitUntil(() => " .. Ex(E(s, "cond")).c .. ");"
    elseif t == "log" then o[#o + 1] = I .. "Debug.Log(" .. Ex(E(s, "expr")).c .. ");"
    elseif t == "break" then o[#o + 1] = I .. (c.loops > 0 and "break;" or "// (Salir del ciclo fuera de un ciclo)")
    elseif t == "continue" then o[#o + 1] = I .. (c.loops > 0 and "continue;" or "// (Siguiente vuelta fuera de un ciclo)")
    elseif t == "return" then o[#o + 1] = I .. (c.coroutine and "yield break;" or (s.expr and ("return " .. Ex(E(s, "expr")).c .. ";") or "return;"))
    elseif t == "callFunc" then
      local f = pascal(S(s.name)); local tg = E(s, "target"); local a = {}
      for _, k in ipairs({ "arg", "arg2", "arg3" }) do if s[k] then a[#a + 1] = Ex(E(s, k)).c end end
      if isSelf(tg) and c.funcs[f] then o[#o + 1] = I .. f .. "(" .. table.concat(a, ", ") .. ");"
      elseif isSelf(tg) then o[#o + 1] = I .. "SendMessage(" .. Q(f) .. (a[1] and (", " .. a[1]) or "") .. ");"
      else o[#o + 1] = I .. Ex(tg).c .. ".SendMessage(" .. Q(f) .. (a[1] and (", " .. a[1]) or "") .. ");" end
    elseif t == "region" then Stmts(L(s, "body"), ind, o)
    else o[#o + 1] = I .. "// (el bloque \"" .. t .. "\" no se usa en Forja 3D)" end
  end
  Stmts = function(list, ind, o) for _, x in ipairs(list) do if type(x) == "table" and not x.off then stmt(x, ind, o) end end end

  local function method(name, body, prms, isFunc)
    c.locals = {}; c.coroutine = needsCo(body); c.loops = 0; c.prms = {}
    if prms then for p in prms:gmatch("[^,]+") do local w = p:match("^%s*%S+%s+([%w_]+)"); if w then c.prms[w] = true end end end
    local lines = {}
    Stmts(body, 2, lines)
    local ret = "void"
    if c.coroutine then ret = "IEnumerator" elseif isFunc and hasReturnValue(body) then ret = "float" end
    if c.coroutine and #lines == 0 then lines[1] = "        yield break;" end
    if ret == "float" and not (lines[#lines] or ""):match("^%s*return") then lines[#lines + 1] = "        return 0;" end
    c.methods[#c.methods + 1] = { name = name, co = c.coroutine, code = "    " .. (isFunc and "public " or "") .. ret .. " " .. name .. "(" .. (prms or "") .. ")\n    {\n" .. table.concat(lines, "\n") .. (#lines > 0 and "\n" or "") .. "    }" }
    return name
  end
  local function isCo(name) for _, m in ipairs(c.methods) do if m.name == name then return m.co end end return false end
  local function callM(name, args) if isCo(name) then return "StartCoroutine(" .. name .. "(" .. (args or "") .. "));" end return name .. "(" .. (args or "") .. ");" end
  local busy = {}
  local function busyCall(name) if not isCo(name) then return name .. "();" end busy[#busy + 1] = name; return "if (!" .. name .. "Ocupado) StartCoroutine(" .. name .. "Una());" end

  local start, update, extra, awake = {}, {}, {}, {}
  local triggers = L(doc, "triggers")
  for _, t in ipairs(triggers) do if S(t.trig) == "func" then c.funcs[pascal(S(t.fname))] = true end end
  local n = 0
  for _, t in ipairs(triggers) do
    if not t.off then
      n = n + 1
      local trig, body = S(t.trig), L(t, "body")
      if trig == "start" then start[#start + 1] = callM(method("AlEmpezar" .. n, body))
      elseif trig == "update" then update[#update + 1] = busyCall(method("CadaCuadro" .. n, body))
      elseif trig == "keydown" then local m = method("AlPulsar" .. ident(prettyKey(t.key), "Tecla") .. n, body); update[#update + 1] = "if (" .. keyTest(t.key, "GetKeyDown") .. ") " .. callM(m)
      elseif trig == "keyup" then local m = method("AlSoltar" .. ident(prettyKey(t.key), "Tecla") .. n, body); update[#update + 1] = "if (" .. keyTest(t.key, "GetKeyUp") .. ") " .. callM(m)
      elseif trig == "keyhold" then local m = method("MientrasPulsa" .. ident(prettyKey(t.key), "Tecla") .. n, body); update[#update + 1] = "if (" .. keyTest(t.key, "GetKey") .. ") " .. busyCall(m)
      elseif trig == "keynothold" then local m = method("MientrasNoPulsa" .. n, body); update[#update + 1] = "if (!" .. keyTest(t.key, "GetKey") .. ") " .. busyCall(m)
      elseif trig == "every" then
        local m = method("Cada" .. n, body); local sec = math.max(0.02, N(t.sec ~= nil and t.sec or 1))
        if isCo(m) then start[#start + 1] = "StartCoroutine(Repetir(" .. F(sec) .. ", " .. Q(m) .. "));"; c.helpers.repetir = true
        else start[#start + 1] = "InvokeRepeating(" .. Q(m) .. ", " .. F(sec) .. ", " .. F(sec) .. ");" end
      elseif trig == "touch" or trig == "untouch" then
        local m = method((trig == "touch" and "AlTocar" or "AlDejarDeTocar") .. n, body, "GameObject otro")
        local filter = S(t.filter)
        local cond = (filter == "" or filter == "*") and "" or ("if (otro.tag == " .. Q(filter) .. " || otro.name == " .. Q(filter) .. ") ")
        local call = cond .. callM(m, "otro")
        local sfx = c.is2D and "2D" or ""
        local ev = trig == "touch" and "Enter" or "Exit"
        extra[#extra + 1] = "    void OnCollision" .. ev .. sfx .. "(Collision" .. sfx .. " choque)\n    {\n        GameObject otro = choque.gameObject;\n        " .. call .. "\n    }"
        extra[#extra + 1] = "    void OnTrigger" .. ev .. sfx .. "(Collider" .. sfx .. " col)\n    {\n        GameObject otro = col.gameObject;\n        " .. call .. "\n    }"
      elseif trig == "tap" then local m = method("AlHacerClic" .. n, body); extra[#extra + 1] = "    void OnPointerClick(object e)\n    {\n        " .. callM(m) .. "\n    }"
      elseif trig == "broadcast" then method("AlRecibir_" .. ident(S(t.msg), "mensaje"), body, "object valor")
      elseif trig == "func" then method(pascal(S(t.fname)), body, "float valor = 0, float valor2 = 0, float valor3 = 0", true)
      elseif trig == "destroy" then local m = method("AlDestruirse" .. n, body); extra[#extra + 1] = "    void OnDestroy()\n    {\n        " .. m .. "();\n    }" end
    end
  end
  if c.needRb then addField(c.is2D and "    Rigidbody2D rb;" or "    Rigidbody rb;"); awake[#awake + 1] = c.is2D and "rb = GetComponent<Rigidbody2D>();" or "rb = GetComponent<Rigidbody>();" end
  if c.needAnim then addField("    Animator anim;"); awake[#awake + 1] = "anim = GetComponentInChildren<Animator>();" end
  local o = {}
  local function A(s) o[#o + 1] = s end
  A("// Generado por Forja 3D desde los bloques de " .. className .. ". Es C# estilo Unity: puedes copiarlo a un .cs y seguir en código.")
  A("using UnityEngine;")
  A("using System.Collections;")
  A("")
  A("public class " .. className .. " : MonoBehaviour")
  A("{")
  for _, f in ipairs(c.fieldOrder) do A(f) end
  for _, f in ipairs(c.objOrder) do A("    public " .. c.objFields[f] .. " " .. f .. (c.objFields[f] == "string" and ' = "";' or " = 0f;")) end
  for _, b in ipairs(busy) do A("    bool " .. b .. "Ocupado;") end
  if #c.fieldOrder + #c.objOrder + #busy > 0 then A("") end
  local function section(name, list) if #list > 0 then A("    void " .. name .. "()"); A("    {"); for _, l in ipairs(list) do A("        " .. l) end A("    }"); A("") end end
  section("Awake", awake); section("Start", start); section("Update", update)
  for _, x in ipairs(extra) do A(x); A("") end
  for _, m in ipairs(c.methods) do A(m.code); A("") end
  for _, b in ipairs(busy) do A("    IEnumerator " .. b .. "Una()"); A("    {"); A("        " .. b .. "Ocupado = true;"); A("        yield return StartCoroutine(" .. b .. "());"); A("        " .. b .. "Ocupado = false;"); A("    }"); A("") end
  if c.helpers.repetir then A("    IEnumerator Repetir(float s, string metodo)"); A("    {"); A("        while (true) { yield return new WaitForSeconds(s); StartCoroutine(metodo); }"); A("    }"); A("") end
  A("}")
  return table.concat(o, "\n") .. "\n"
end

function B.propGet(c, tg, prop, h)
  local key = prop:find("%.") and (prop:find("^Var%.") and prop or prop:sub(prop:find("%.") + 1)) or prop
  local V, tr, obj, rb = h.V, h.tr, h.obj, h.rb
  if key:find("^Var%.") then
    local fld = ident(key:sub(5))
    if tg == nil or S(tg.e) == "self" then if not c.objFields[fld] then c.objFields[fld] = "float"; c.objOrder[#c.objOrder + 1] = fld end return V(fld, c.objFields[fld]) end
    return V("ForjaVM.GetVar(" .. obj(tg) .. ", " .. Q(fld) .. ")", "float")
  end
  local trn = tr(tg)
  local m = { x = trn .. ".position.x", y = trn .. ".position.y", z = trn .. ".position.z", rotX = trn .. ".eulerAngles.x", rotY = trn .. ".eulerAngles.y", rotZ = trn .. ".eulerAngles.z",
    angle = trn .. ".eulerAngles.z", scale = trn .. ".localScale.x" }
  if m[key] then return V(m[key], "float") end
  if key == "velX" or key == "vx" then return V(rb(tg) .. ".velocity.x", "float") end
  if key == "velY" or key == "vy" then return V(rb(tg) .. ".velocity.y", "float") end
  if key == "velZ" then return V(rb(tg) .. ".velocity.z", "float") end
  if key == "speed" then return V(rb(tg) .. ".velocity.magnitude", "float") end
  if key == "active" then return V(obj(tg) .. ".activeSelf", "bool") end
  if key == "name" then return V(obj(tg) .. ".name", "string") end
  if key == "tag" then return V(obj(tg) .. ".tag", "string") end
  if key == "visible" then return V("ForjaVM.IsVisible(" .. obj(tg) .. ")", "bool") end
  if key == "grounded" then return V("ForjaVM.Grounded(" .. obj(tg) .. ")", "bool") end
  return V('""', "string")
end
M.blocks = B

-- bloques (texto JSON) -> C#
function M.blocksToCSharp(jsonText, className)
  local ok, res = pcall(function()
    local doc = J.decode(jsonText)
    if type(doc) ~= "table" then error("el archivo no tiene bloques") end
    return B.toCSharp(doc, className or "Bloques")
  end)
  if ok then return res end
  return nil, { line = 0, message = "Bloques: " .. tostring(res):gsub("^[^:]*:%d+: ", "") }
end

function M.compile(src, lang, className)
  lang = (lang or "cs"):lower()
  if lang == "bloques-cs" then return M.blocksToCSharp(src, className) end
  if lang == "bloques" or lang == "blocks" then
    local cs, err = M.blocksToCSharp(src, className)
    if not cs then return nil, err end
    local lua, err2 = M.compile(cs, "cs", className)
    if not lua then return nil, { line = 0, message = "Bloques -> C# línea " .. tostring(err2.line) .. ": " .. err2.message } end
    return (lua:gsub("^%-%- Generado por Forja 3D desde [^\n]*", "-- Generado por Forja 3D desde " .. tostring(className) .. ".bloques. No lo edites: cambia los bloques."))
  end
  if lang == "c#" or lang == "csharp" then lang = "cs" elseif lang == "python" then lang = "py" elseif lang == "c++" or lang == "cc" or lang == "hpp" or lang == "h" then lang = "cpp" end
  local ok, res = pcall(function()
    local unit = M.parse(src:gsub("\r\n", "\n"), lang)
    local main
    for _, c in ipairs(unit) do if c.t == "class" and isBehaviour(c) and (not className or c.name == className) then main = c end end
    if not main then for _, c in ipairs(unit) do if c.t == "class" and isBehaviour(c) then main = c end end end
    if not main then
      if className then for _, c in ipairs(unit) do if c.name == className then main = c end end end
      if not main then fail(1, "No hay ninguna clase que herede de MonoBehaviour (por ejemplo: " .. ({ cs = "public class Jugador : MonoBehaviour { }", py = "class Jugador(MonoBehaviour):", java = "public class Jugador extends MonoBehaviour { }", cpp = "class Jugador : public MonoBehaviour { };" })[lang] .. ")") end
    end
    if className and main.name ~= className then fail(main.line, ("La clase se llama '%s' pero el archivo es '%s': ponles el mismo nombre"):format(main.name, className)) end
    local E = emitBehaviour(main, lang, unit)
    local others = {}
    for _, c in ipairs(unit) do if c ~= main and c.t == "class" then others[#others + 1] = c end end
    for _, c in ipairs(main.classes or {}) do others[#others + 1] = c end
    for _, c in ipairs(others) do emitPlainClass(c, lang, unit, E) end
    E.out[#E.out + 1] = "return " .. main.name
    return table.concat(E.out, "\n") .. "\n"
  end)
  if ok then return res end
  if type(res) == "table" and res.forja then return nil, { line = res.line, message = res.message } end
  return nil, { line = 0, message = "Error interno de Forja al convertir: " .. tostring(res) }
end

M.lowerFirst = lowerFirst
return M

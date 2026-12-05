package.path = "../../editor/resources/forja/?.lua;" .. package.path
local L = require("ForjaLang")
local cases = {
  { "cs", "public class A : MonoBehaviour {\n void Update() {\n  int x = 5\n  x++;\n }\n}" },
  { "py", "class A(MonoBehaviour):\n    def update(self)\n        pass\n" },
  { "py", "class A(MonoBehaviour):\n    def update(self):\n        if True:\n      pass\n" },
  { "java", "public class A extends MonoBehaviour {\n void Update() {\n  String s = \"hola;\n }\n}" },
  { "cpp", "class B : public MonoBehaviour {\npublic:\n void Update() override { }\n};" },
  { "cs", "public class A {\n}" },
}
for _, c in ipairs(cases) do local r, e = L.compile(c[2], c[1], "A"); print(c[1], r and "OK" or (e.line .. ": " .. e.message)) end

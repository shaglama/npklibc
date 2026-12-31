-- Run with -l helper from the isolated module directory.
assert(arg[1] == "input.bin" and arg[2] == "copy.bin")
assert(helper == require("helper"))
for _, name in ipairs{"_G", "package", "coroutine", "table", "io", "os",
                       "string", "math", "utf8", "debug"} do
  assert(type(_G[name]) == "table" and require(name) == _G[name], name)
end
local symbol, message, where = package.loadlib("unused.so", "luaopen_unused")
assert(not symbol and message and where == "absent")
assert(os.setlocale() == "C")
assert(os.date("%Y-%m-%d %H:%M:%S", 0) == "1970-01-01 00:00:00")
assert(os.date("!%Y-%m-%d %H:%M:%S", 2147483648) == "2038-01-19 03:14:08")

local input = assert(io.open(arg[1], "rb"))
local output = assert(io.open(arg[2], "wb"))
local transform = assert(load(string.dump(helper), "transform", "b"))
for _, size in ipairs{2047, 2048, 2049, 16384} do
  local line = assert(input:read("L"))
  assert(#line == size and line:sub(-1) == "\n")
  assert(output:write(transform(line)))
end
assert(input:read(1) == nil and input:close())
assert(output:close())

local pipe = assert(io.popen("printf '12.5 -3 0xff'"))
local x, y, z = pipe:read("n", "n", "n")
local ok, why, code = pipe:close()
assert(ok and why == "exit" and code == 0)
print(("%.2f"):format(x * y + z))

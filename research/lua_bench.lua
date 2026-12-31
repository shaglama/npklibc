-- Time only work inside the same interpreter. Report microseconds and a
-- result for each batch. Host checks these and rotates the library order.
local function sample(name, n, reps, work)
  collectgarbage()
  local start = os.clock()
  local result = work(reps)
  local elapsed = os.clock() - start
  print(("sample %s %d %d %.0f %d"):format(name, n, reps, elapsed * 1e6, result))
end

for _, size in ipairs{2047, 2048, 2049} do
  local prefix = ("abcd"):rep(511)
  local parts = {prefix, ("z"):rep(size - #prefix)}
  sample("concat", size, 50000, function(reps)
    local sum = 0
    for i = 1, reps do
      local s = table.concat(parts)
      sum = sum + #s + s:byte(-1)
    end
    return sum
  end)
end

local file = assert(io.tmpfile())
for i = 1, 100000 do file:write("123.5\n") end
assert(file:seek("set"))
sample("read-number", 6, 100000, function(reps)
  local sum = 0
  for i = 1, reps do sum = sum + file:read("n") end
  return sum
end)
assert(file:close())

-- Upstream checks each generated expression and emits an OK after all pass.
-- The seed selects the constant branch in constructs.lua.
_port = true
math.randomseed(4, 0)
sample("constructs", 0, 1, function()
  dofile("build/lua/testes/constructs.lua")
  return 1
end)

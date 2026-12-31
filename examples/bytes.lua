-- Print the frequency of each byte in standard input, in hexadecimal order.
local counts, total = {}, 0
while true do
  local chunk, err = io.read(16384)
  if not chunk then
    assert(not err, err)
    break
  end
  for i = 1, #chunk do
    local byte = chunk:byte(i)
    counts[byte] = (counts[byte] or 0) + 1
  end
  total = total + #chunk
end
for byte = 0, 255 do
  if counts[byte] then
    assert(io.write(("%02X\t%d\n"):format(byte, counts[byte])))
  end
end
assert(io.write(("total\t%d\n"):format(total)))
assert(io.flush())

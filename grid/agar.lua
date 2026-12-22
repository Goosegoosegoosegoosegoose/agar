-- agar.lua: the grid as keys and lights for the Agar plugin on the iPad.
-- Runs in iii mode on a FREEPOET Grid. Per-key color needs the RGB firmware
-- from the Petri repository; without it you get brightness only.
-- The grid decides nothing: it sends every key press and shows the colors it is sent.
--
--   grid -> iPad  AD key 7F / AD key 00   key down / up (key = row*16 + column, 0-127)
--   iPad -> grid  AF key color            color of one key, held back until SHOW
--   both          AE cmd val              1 show, 2 clear, 3 hello, 4 ping, 5 alive
-- All of it is key pressure, which makes no sound on a synth that hears the grid by accident.
-- (Version 1 sent its keys as notes, and synths played them.)

local VERSION = 2
local KEY, COLOR, CMD = 0xAD, 0xAF, 0xAE
local LEVEL = {6, 12, 22, 36, 58, 90, 140, 210}
local rgb = grid_led_rgb

local R, G, B = {}, {}, {}
for c = 0, 127 do
  local hue, v = c // 8, LEVEL[c % 8 + 1]
  local r, g, b = 0, 0, 0
  if c == 0 then                               -- off
  elseif hue == 0 then r = v * 2 // 3; g = r; b = r
  else
    local h = (hue - 1) * 24
    local s, up = h // 60, v * (h % 60) // 60
    local down = v - up
    if s == 0 then r, g = v, up
    elseif s == 1 then r, g = down, v
    elseif s == 2 then g, b = v, up
    elseif s == 3 then g, b = down, v
    elseif s == 4 then r, b = up, v
    else r, b = v, down end
  end
  R[c], G[c], B[c] = r, g, b
end

local wait_k, wait_c, waiting = {}, {}, 0      -- colors held back until SHOW
local quiet = 99                               -- seconds since the iPad last spoke
local blink = false

local function show()
  for i = 1, waiting do
    local k, c = wait_k[i], wait_c[i]
    local x, y = k % 16 + 1, k // 16 + 1
    if rgb then rgb(x, y, R[c], G[c], B[c])
    else grid_led(x, y, c == 0 and 0 or (c % 8) * 2 + 1) end
  end
  waiting = 0
  grid_refresh()
end

local function hello() midi_tx(CMD, 3, VERSION + (rgb and 64 or 0)) end

function event_midi(s, a, b)
  if s == COLOR then
    if waiting < 256 then
      waiting = waiting + 1
      wait_k[waiting], wait_c[waiting] = a, b
    end
  elseif s == CMD then
    local back = quiet >= 4                    -- the iPad is back: clear the waiting light
    quiet = 0
    if back then waiting = 0; grid_led_all(0); grid_refresh(); hello() end
    if a == 1 then show()
    elseif a == 2 then waiting = 0; grid_led_all(0); grid_refresh()
    elseif a == 3 then hello()
    elseif a == 4 then midi_tx(CMD, 4, b) end
  end
end

function event_grid(x, y, z)
  midi_tx(KEY, (y - 1) * 16 + x - 1, z == 1 and 127 or 0)
end

local function tick()                          -- once a second
  quiet = quiet + 1
  if quiet < 4 then return end
  if quiet == 4 then grid_led_all(0) end
  blink = not blink                            -- alone: one key blinks at the bottom right
  if rgb then rgb(16, 8, blink and 40 or 6, blink and 12 or 2, 0)
  else grid_led(16, 8, blink and 8 or 2) end
  grid_refresh()
  hello()
end

grid_led_all(0)
grid_refresh()
agar_metro = metro.init(tick, 1)
agar_metro:start()
hello()
print("agar: waiting for the iPad, per-key color " .. (rgb and "on" or "off"))

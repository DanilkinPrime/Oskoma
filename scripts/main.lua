-- Coin Hop: collect every coin. Edit and save this file while the game runs.
-- Controls: WASD move, Space jump, Left/Right arrows or right-drag turn, R restart.

local SPEED, JUMP = 7, 10
local player, coins, total, cam_yaw, time

local function platform(x, y, z, w, d, color)
  spawn{ pos = {x, y, z}, size = {w, 0.5, d}, color = color or {120, 130, 145} }
end

local function coin(x, y, z)
  local c = spawn{ shape = "sphere", pos = {x, y, z}, size = {0.6, 0.6, 0.6},
                   color = {255, 200, 30}, body = "none", solid = false, tag = "coin" }
  coins[#coins + 1] = { e = c, y = y }
  total = total + 1
end

local function spawn_coins()
  for _, e in ipairs(find("coin")) do e:destroy() end
  coins, total, time = {}, 0, 0
  coin(0, 0.8, -5)
  coin(5, 2.2, -3)
  coin(2, 3.4, -7)
  coin(-3, 4.6, -7)
  coin(-6, 3.0, 3)
  coin(7, 0.8, 6)
end

function start()
  cam_yaw = 0
  set_sky(150, 200, 240)

  platform(0, -0.25, 0, 24, 24, {90, 170, 90})   -- ground
  platform(5, 1.0, -3, 3, 3)
  platform(2, 2.2, -7, 3, 3)
  platform(-3, 3.4, -7, 3, 3)
  spawn{ pos = {-6, 1, 3}, size = {2, 2, 2}, color = {180, 110, 70} }   -- crate

  spawn_coins()

  player = spawn{ pos = {0, 1, 4}, size = {0.8, 1.2, 0.8},
                  color = {60, 110, 220}, body = "dynamic", tag = "player" }
end

function update(dt)
  time = time + dt
  if key_pressed("r") then
    player:set_pos(0, 1, 4)
    player:set_velocity(0, 0, 0)
    spawn_coins()
  end

  -- turn the camera
  if key_down("left") then cam_yaw = cam_yaw - 2 * dt end
  if key_down("right") then cam_yaw = cam_yaw + 2 * dt end
  if mouse_down(2) then cam_yaw = cam_yaw + mouse_delta() * 0.005 end

  -- move relative to the camera
  local fx, fz = math.sin(cam_yaw), -math.cos(cam_yaw)
  local mx, mz = 0, 0
  if key_down("w") then mx, mz = mx + fx, mz + fz end
  if key_down("s") then mx, mz = mx - fx, mz - fz end
  if key_down("d") then mx, mz = mx - fz, mz + fx end
  if key_down("a") then mx, mz = mx + fz, mz - fx end

  local len = math.sqrt(mx * mx + mz * mz)
  if len > 0 then
    mx, mz = mx / len, mz / len
    player:set_yaw(math.deg(math.atan(mx, mz)))
  end

  local _, vy = player:velocity()
  if key_pressed("space") and player:on_ground() then vy = JUMP end
  player:set_velocity(mx * SPEED, vy, mz * SPEED)

  local x, y, z = player:pos()
  if y < -10 then
    player:set_pos(0, 1, 4)
    player:set_velocity(0, 0, 0)
  end

  camera(x - fx * 9, y + 6, z - fz * 9, x, y, z)

  -- float and collect coins (walk the list backwards while removing)
  for i = #coins, 1, -1 do
    local c = coins[i]
    local cx, _, cz = c.e:pos()
    c.e:set_pos(cx, c.y + math.sin(time * 3 + i) * 0.15, cz)
    if player:touching(c.e) then
      c.e:destroy()
      table.remove(coins, i)
    end
  end
end

function draw_ui()
  draw_text(("Coins: %d / %d"):format(total - #coins, total), 20, 20, 30)
  draw_text("WASD move   Space jump   Arrows turn   R restart   F5 reload", 20, 58, 18)
  if #coins == 0 then draw_text("YOU WIN!  Press R to play again", 360, 300, 36) end
end

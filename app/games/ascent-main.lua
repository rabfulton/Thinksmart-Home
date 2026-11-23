-- ThinkSmart Home LÖVE adapter, MIT. Game files retain their original notices.
-- Keep upstream diagnostic logging off disk; settings/progress still persist.
local write, append = love.filesystem.write, love.filesystem.append
function love.filesystem.write(name, ...)
    if name == "log.txt" then return true end
    return write(name, ...)
end
function love.filesystem.append(name, ...)
    if name == "log.txt" then return true end
    return append(name, ...)
end

require("game_main")
local load = love.load
function love.load(...)
    load(...)
    love.window.setFullscreen(true, "desktop")
    love.window.setVSync(1)
    love.mouse.setVisible(false)
end

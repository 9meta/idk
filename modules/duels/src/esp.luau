--!nonstrict
local Players = game:GetService("Players")
local Workspace = game:GetService("Workspace")

local Esp = {}
local pool = {}
local running = false

local function shapesFor()
	return {
		box = DrawingLib.new("Square"),
		healthBack = DrawingLib.new("Square"),
		healthFill = DrawingLib.new("Square"),
		name = DrawingLib.new("Text"),
		distance = DrawingLib.new("Text"),
		tracer = DrawingLib.new("Line"),
	}
end

local function hide(entry)
	for _, shape in pairs(entry) do
		if shape then shape:set({ Visible = false }) end
	end
end

local function entryFor(player)
	local entry = pool[player]
	if not entry then
		entry = shapesFor()
		pool[player] = entry
		if entry.name then
			entry.name:set({ Center = true, Outline = true, Size = 14 })
		end
		if entry.distance then
			entry.distance:set({ Center = true, Outline = true, Size = 13 })
		end
	end
	return entry
end

function Esp.clear()
	for player, entry in pairs(pool) do
		for _, shape in pairs(entry) do
			if shape then shape:remove() end
		end
		pool[player] = nil
	end
end

local function prune(seen)
	for player, entry in pairs(pool) do
		if not seen[player] then
			for _, shape in pairs(entry) do
				if shape then shape:remove() end
			end
			pool[player] = nil
		end
	end
end

function Esp.update()
	if not DrawingLib.supported() then return end
	local camera = Workspace.CurrentCamera
	local localPlayer = Players.LocalPlayer
	local localRoot = Util.localRoot()
	if not camera or not localRoot then return end
	running = true

	local settings = Config.data.esp
	local fallbackColor = Util.color(settings.color)
	local viewport = camera.ViewportSize
	local seen = {}
	local centerBottom = Vector2.new(viewport.X * 0.5, viewport.Y)

	for _, player in ipairs(Players:GetPlayers()) do
		if player ~= localPlayer then
			seen[player] = true
			local entry = pool[player]
			if Util.alive(player) then
				local character = player.Character
				local root = Util.rootOf(character)
				local head = character:FindFirstChild("Head") or root
				if head and root then
					local distance = (root.Position - localRoot.Position).Magnitude
					local top = Util.screenPoint(camera, head.Position + Vector3.new(0, 0.6, 0))
					local bottom = Util.screenPoint(camera, root.Position - Vector3.new(0, 2.6, 0))

					if top and bottom and distance <= settings.maxDistance then
						entry = entryFor(player)
						local teamColor = (settings.teamColors and player.Team and player.Team.TeamColor.Color)
							or fallbackColor
						local height = math.abs(bottom.Y - top.Y)
						local width = math.max(height * 0.55, 8)
						local x = (top.X + bottom.X) * 0.5 - width * 0.5

						if entry.box then
							entry.box:set({
								Visible = settings.box, Filled = false, Thickness = 1,
								Color = teamColor, Position = Vector2.new(x, top.Y),
								Size = Vector2.new(width, height),
							})
						end

						local humanoid = Util.humanoidOf(character)
						local ratio = humanoid
							and math.clamp(humanoid.Health / math.max(humanoid.MaxHealth, 1), 0, 1)
							or 1

						if entry.healthBack then
							entry.healthBack:set({
								Visible = settings.health, Filled = true, Thickness = 1,
								Color = Color3.new(0, 0, 0), Position = Vector2.new(x - 4, top.Y),
								Size = Vector2.new(2, height),
							})
						end
						if entry.healthFill then
							entry.healthFill:set({
								Visible = settings.health, Filled = true, Thickness = 1,
								Color = Color3.fromRGB(40, 220, 90),
								Position = Vector2.new(x - 4, top.Y + height * (1 - ratio)),
								Size = Vector2.new(2, height * ratio),
							})
						end
						if entry.name then
							local role = (settings.role and player.Team and (" [" .. player.Team.Name .. "]")) or ""
							entry.name:set({
								Visible = settings.name, Color = teamColor,
								Text = player.Name .. role,
								Position = Vector2.new(x + width * 0.5, top.Y - 14),
							})
						end
						if entry.distance then
							entry.distance:set({
								Visible = settings.distance, Color = teamColor,
								Text = string.format("%d m", math.floor(distance)),
								Position = Vector2.new(x + width * 0.5, bottom.Y + 2),
							})
						end
						if entry.tracer then
							entry.tracer:set({
								Visible = settings.tracer, Thickness = 1, Color = teamColor,
								From = centerBottom,
								To = Vector2.new(x + width * 0.5, bottom.Y),
							})
						end
					elseif entry then
						hide(entry)
					end
				elseif entry then
					hide(entry)
				end
			elseif entry then
				hide(entry)
			end
		end
	end

	prune(seen)
end

function Esp.cleanup()
	if running then
		Esp.clear()
		running = false
	end
end

return Esp

--!nonstrict
local Players = game:GetService("Players")

local Hitbox = {}
local applied = {}
local lastCheck = 0
local lastSignature = ""
local INTERVAL = 0.4

local function collect(character)
	local folder = character:FindFirstChild("Hitbox")
	if folder then
		local list = {}
		for _, part in ipairs(folder:GetDescendants()) do
			if part:IsA("BasePart") then list[#list + 1] = part end
		end
		if #list > 0 then return list end
	end

	local list = {}
	local names = {}
	for _, name in ipairs(Config.data.hitbox.parts) do names[name] = true end
	for _, part in ipairs(character:GetDescendants()) do
		if part:IsA("BasePart") and names[part.Name] then list[#list + 1] = part end
	end
	return list
end

function Hitbox.applyCharacter(character)
	local list = collect(character)
	if #list == 0 then return end
	local records = {}
	for _, part in ipairs(list) do
		records[part] = { size = part.Size, collide = part.CanCollide }
		part.Size = part.Size * Config.data.hitbox.scale
		if Config.data.hitbox.noCollide then part.CanCollide = false end
	end
	applied[character] = records
end

function Hitbox.restoreCharacter(character)
	local records = applied[character]
	if not records then return end
	for part, record in pairs(records) do
		if part.Parent then
			part.Size = record.size
			part.CanCollide = record.collide
		end
	end
	applied[character] = nil
end

function Hitbox.restore()
	local victims = {}
	for character in pairs(applied) do victims[#victims + 1] = character end
	for _, character in ipairs(victims) do
		Hitbox.restoreCharacter(character)
	end
	table.clear(applied)
	lastSignature = ""
end

function Hitbox.update()
	local now = os.clock()
	if now - lastCheck < INTERVAL then return end
	lastCheck = now

	local settings = Config.data.hitbox
	local localPlayer = Players.LocalPlayer

	local players = {}
	if settings.target ~= "enemy" and localPlayer then players[#players + 1] = localPlayer end
	if settings.target ~= "local" then
		for _, player in ipairs(Players:GetPlayers()) do
			if player ~= localPlayer then players[#players + 1] = player end
		end
	end

	local signature = table.concat(settings.parts, ",")
		.. "|" .. settings.target
		.. "|" .. tostring(settings.scale)
		.. "|" .. tostring(settings.noCollide)
	local characters = {}
	for _, player in ipairs(players) do
		local character = player.Character
		if character then
			characters[#characters + 1] = character
			signature = signature .. "|" .. tostring(character) .. ":" .. tostring(#character:GetChildren())
		end
	end
	if signature == lastSignature then return end
	lastSignature = signature

	for character in pairs(applied) do
		Hitbox.restoreCharacter(character)
	end
	for _, character in ipairs(characters) do
		Hitbox.applyCharacter(character)
	end
end

return Hitbox

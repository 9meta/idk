--!nonstrict

local HttpService = game:GetService("HttpService")

local Config = {}
local FOLDER = "Worship"
local FILE = FOLDER .. "/duels.json"
local SAVE_DELAY = 0.75
local pending = false

Config.data = {
	esp = {
		enabled = true, box = true, name = true, health = true,
		distance = true, tracer = false, role = true, teamColors = true,
		maxDistance = 400, color = { 0, 200, 255 },
	},
	aim = {
		enabled = false, fov = 90, smooth = 0.25, maxDistance = 250,
		bone = "Head", visibleOnly = false, ignoreTeam = true,
		teamFallback = false, lockMouse = true, autoEquip = true,
		autoAttack = false, attackDelay = 0.35,
	},
	hitbox = {
		enabled = false, target = "enemy", scale = 1.35, noCollide = false,
		parts = { "Head", "HumanoidRootPart" },
	},
	ui = { keybind = "RightShift" },
}

local function merge(target, source)
	for key, value in pairs(source) do
		if type(value) == "table" and type(target[key]) == "table" then
			merge(target[key], value)
		elseif target[key] ~= nil then
			target[key] = value
		end
	end
end

function Config.save()
	if pending then return end
	pending = true
	task.delay(SAVE_DELAY, function()
		pending = false
		pcall(function()
			if makefolder and not isfolder(FOLDER) then makefolder(FOLDER) end
			if writefile then writefile(FILE, HttpService:JSONEncode(Config.data)) end
		end)
	end)
end

local function sanitize()
	if not Enum.KeyCode[Config.data.ui.keybind] then
		Config.data.ui.keybind = "RightShift"
	end
	if type(Config.data.hitbox.parts) ~= "table" or #Config.data.hitbox.parts == 0 then
		Config.data.hitbox.parts = { "Head", "HumanoidRootPart" }
	end

	local aim = Config.data.aim
	aim.fov = math.clamp(tonumber(aim.fov) or 90, 20, 400)
	aim.smooth = math.clamp(tonumber(aim.smooth) or 0.25, 0, 0.9)
	aim.maxDistance = math.clamp(tonumber(aim.maxDistance) or 250, 10, 500)
	aim.attackDelay = math.clamp(tonumber(aim.attackDelay) or 0.35, 0.05, 1.2)
	if not table.find({ "Head", "HumanoidRootPart", "UpperTorso" }, aim.bone) then
		aim.bone = "Head"
	end

	Config.data.hitbox.scale = math.clamp(tonumber(Config.data.hitbox.scale) or 1.35, 1, 3)
	if not table.find({ "enemy", "local", "both" }, Config.data.hitbox.target) then
		Config.data.hitbox.target = "enemy"
	end
	Config.data.esp.maxDistance = math.clamp(tonumber(Config.data.esp.maxDistance) or 400, 20, 2000)
end

function Config.load()
	pcall(function()
		if isfile and isfile(FILE) then
			merge(Config.data, HttpService:JSONDecode(readfile(FILE)))
		end
	end)
	sanitize()
end

return Config

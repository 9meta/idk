--!nonstrict
local Players = game:GetService("Players")
local RunService = game:GetService("RunService")

local previous = getgenv().WORSHIP_DUELS or getgenv().VNC_DUELS
if type(previous) == "table" and type(previous.unload) == "function" then
	pcall(previous.unload)
end

local state = { unload = nil }
getgenv().WORSHIP_DUELS = state
getgenv().VNC_DUELS = state

Config.load()

local key = Env.key()
local valid, reason = License.verify(key)
if not valid then
	UI.build()
	UI.notify("License rejected: " .. tostring(reason))
	state.unload = UI.destroy
	return
end

UI.build()

local espOn, aimOn, hitboxOn = false, false, false
local frameConnection, characterConnection, deathConnection

local function hookCharacter()
	Hitbox.restore()
	hitboxOn = false
	if deathConnection then
		deathConnection:Disconnect()
		deathConnection = nil
	end
	local lp = Players.LocalPlayer
	local character = lp and lp.Character
	local humanoid = character and character:FindFirstChildOfClass("Humanoid")
	if humanoid then
		deathConnection = humanoid.Died:Connect(function()
			Hitbox.restore()
			hitboxOn = false
		end)
	end
end

local function unload()
	if frameConnection then frameConnection:Disconnect() frameConnection = nil end
	if characterConnection then characterConnection:Disconnect() characterConnection = nil end
	if deathConnection then deathConnection:Disconnect() deathConnection = nil end
	Esp.cleanup()
	Aim.cleanup()
	Hitbox.restore()
	UI.destroy()
	state.unload = nil
	getgenv().WORSHIP_DUELS = nil
	getgenv().VNC_DUELS = nil
end

state.unload = unload

hookCharacter()
local lp = Players.LocalPlayer
if lp then
	characterConnection = lp.CharacterAdded:Connect(function()
		hookCharacter()
	end)
end

frameConnection = RunService.RenderStepped:Connect(function(delta)
	local ok, err = pcall(function()
		if Config.data.hitbox.enabled then
			hitboxOn = true
			Hitbox.update()
		elseif hitboxOn then
			Hitbox.restore()
			hitboxOn = false
		end

		if Config.data.esp.enabled then
			espOn = true
			Esp.update()
		elseif espOn then
			Esp.cleanup()
			espOn = false
		end

		if Config.data.aim.enabled then
			aimOn = true
			Aim.update(delta)
		elseif aimOn then
			Aim.cleanup()
			aimOn = false
		end
	end)
	if not ok then
		warn("[Worship] " .. tostring(err))
	end
end)

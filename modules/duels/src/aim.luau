--!nonstrict
local Players = game:GetService("Players")
local Workspace = game:GetService("Workspace")
local UserInputService = game:GetService("UserInputService")
local VirtualInputManager = game:GetService("VirtualInputManager")

local Aim = {}
local circle = nil
local lastAttack = 0
local lastEquip = 0
local previousMouse = nil
local rayParams = RaycastParams.new()

rayParams.FilterType = Enum.RaycastFilterType.Exclude
rayParams.RespectCanCollide = true
rayParams.IgnoreWater = true

local function sameTeam(player, localPlayer)
	local mine, theirs = localPlayer.Team, player.Team
	return mine ~= nil and theirs ~= nil and mine == theirs
end

local function anchorOf(character)
	return character:FindFirstChild(Config.data.aim.bone)
		or character:FindFirstChild("Head")
		or Util.rootOf(character)
end

local function visible(camera, target, character, localCharacter)
	rayParams.FilterDescendantsInstances = { character, localCharacter }
	local origin = camera.CFrame.Position
	local result = Workspace:Raycast(origin, target - origin, rayParams)
	if result == nil then return true end
	return result.Instance:IsDescendantOf(character)
end

function Aim.best()
	local camera = Workspace.CurrentCamera
	local localPlayer = Players.LocalPlayer
	local localRoot = Util.localRoot()
	if not camera or not localRoot then return nil end

	local settings = Config.data.aim
	local center = camera.ViewportSize * 0.5
	local cross, crossScore = nil, math.huge
	local fallback, fallbackScore = nil, math.huge

	for _, player in ipairs(Players:GetPlayers()) do
		if player ~= localPlayer and Util.alive(player) then
			local character = player.Character
			local root = Util.rootOf(character)
			local anchor = character and anchorOf(character)
			local distance = root and (root.Position - localRoot.Position).Magnitude
			if anchor and distance and distance <= settings.maxDistance then
				local screen = Util.screenPoint(camera, anchor.Position)
				if screen then
					local offset = (screen - center).Magnitude
					if offset <= settings.fov then
						local teammate = settings.ignoreTeam and sameTeam(player, localPlayer)
						local reachable = not settings.visibleOnly
							or visible(camera, anchor.Position, character, localPlayer.Character)
						if reachable then
							local candidate = { player = player, position = anchor.Position }
							if teammate then
								if offset < fallbackScore then fallback, fallbackScore = candidate, offset end
							elseif offset < crossScore then
								cross, crossScore = candidate, offset
							end
						end
					end
				end
			end
		end
	end

	if cross then return cross end
	if settings.teamFallback then return fallback end
	return nil
end

local function equip()
	local lp = Players.LocalPlayer
	local character = lp and lp.Character
	if not character or character:FindFirstChildOfClass("Tool") then return end
	local backpack = lp:FindFirstChildOfClass("Backpack")
	local tool = backpack and backpack:FindFirstChildOfClass("Tool")
	local humanoid = Util.humanoidOf(character)
	if tool and humanoid then
		pcall(function() humanoid:EquipTool(tool) end)
	end
end

local function attack()
	if mouse1click then
		pcall(mouse1click)
		return
	end
	local camera = Workspace.CurrentCamera
	if not camera then return end
	local center = camera.ViewportSize * 0.5
	pcall(function()
		VirtualInputManager:SendMouseButtonEvent(center.X, center.Y, 0, true, game, 0)
		VirtualInputManager:SendMouseButtonEvent(center.X, center.Y, 0, false, game, 0)
	end)
end

local function lockMouse(locked)
	if not Config.data.aim.lockMouse then return end
	pcall(function()
		if locked then
			if previousMouse == nil then
				previousMouse = UserInputService.MouseBehavior
			end
			UserInputService.MouseBehavior = Enum.MouseBehavior.LockCenter
		elseif previousMouse ~= nil then
			UserInputService.MouseBehavior = previousMouse
			previousMouse = nil
		end
	end)
end

function Aim.update(delta)
	local camera = Workspace.CurrentCamera
	if not camera then return end
	local settings = Config.data.aim

	if settings.autoEquip and os.clock() - lastEquip > 1 then
		lastEquip = os.clock()
		equip()
	end

	if DrawingLib.supported() then
		if not circle then
			circle = DrawingLib.new("Circle")
			if circle then
				circle:set({ Filled = false, Thickness = 1, Transparency = 0.6 })
			end
		end
		if circle then
			circle:set({
				Visible = true, Color = Util.color(Config.data.esp.color),
				Position = camera.ViewportSize * 0.5, Radius = settings.fov,
			})
		end
	end

	local target = Aim.best()
	if not target then
		lockMouse(false)
		return
	end

	lockMouse(true)
	local alpha = math.clamp(delta * 30 * (1 - settings.smooth) + 0.02, 0, 1)
	camera.CFrame = camera.CFrame:Lerp(
		CFrame.new(camera.CFrame.Position, target.position), alpha)

	if settings.autoAttack and os.clock() - lastAttack >= settings.attackDelay then
		lastAttack = os.clock()
		attack()
	end
end

function Aim.cleanup()
	lockMouse(false)
	if circle then
		circle:remove()
		circle = nil
	end
end

return Aim

--!nonstrict
local Players = game:GetService("Players")

local Util = {}

function Util.localPlayer()
	return Players.LocalPlayer
end

function Util.rootOf(character)
	if not character then return nil end
	return character:FindFirstChild("HumanoidRootPart")
		or character:FindFirstChild("UpperTorso")
end

function Util.humanoidOf(character)
	if not character then return nil end
	return character:FindFirstChildOfClass("Humanoid")
end

function Util.localRoot()
	local lp = Players.LocalPlayer
	return lp and Util.rootOf(lp.Character) or nil
end

function Util.alive(player)
	local character = player.Character
	if not character then return false end
	local humanoid = Util.humanoidOf(character)
	return humanoid ~= nil and humanoid.Health > 0 and Util.rootOf(character) ~= nil
end

function Util.screenPoint(camera, position)
	local point, onScreen = camera:WorldToViewportPoint(position)
	if not onScreen or point.Z <= 0 then return nil end
	return Vector2.new(point.X, point.Y), point.Z
end

function Util.color(array)
	return Color3.fromRGB(array[1] or 0, array[2] or 0, array[3] or 0)
end

function Util.alive3(list)
	for _, value in ipairs(list) do
		if value ~= nil then return true end
	end
	return false
end

return Util

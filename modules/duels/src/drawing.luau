--!nonstrict

local DrawingLib = {}
local Shape = {}
Shape.__index = Shape

function DrawingLib.supported()
	return Drawing ~= nil
end

function DrawingLib.new(kind)
	if not Drawing then return nil end
	local ok, object = pcall(function() return Drawing.new(kind) end)
	if not ok or not object then return nil end
	return setmetatable({ object = object, alive = true }, Shape)
end

function Shape:set(properties)
	if not self.alive then return end
	for key, value in pairs(properties) do
		pcall(function() self.object[key] = value end)
	end
end

function Shape:remove()
	if not self.alive then return end
	self.alive = false
	pcall(function() self.object:Remove() end)
end

return DrawingLib

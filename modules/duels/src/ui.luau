--!nonstrict
local UserInputService = game:GetService("UserInputService")
local Players = game:GetService("Players")

local UI = {}
local gui, frame, body
local connections = {}

local function track(connection)
	connections[#connections + 1] = connection
	return connection
end

local function label(parent, text)
	local element = Instance.new("TextLabel")
	element.BackgroundTransparency = 1
	element.Size = UDim2.new(1, 0, 0, 18)
	element.Font = Enum.Font.Gotham
	element.TextSize = 13
	element.TextXAlignment = Enum.TextXAlignment.Left
	element.TextColor3 = Color3.fromRGB(200, 205, 215)
	element.Text = text
	element.Parent = parent
	return element
end

local function button(parent, text)
	local row = Instance.new("TextButton")
	row.Size = UDim2.new(1, 0, 0, 22)
	row.BackgroundColor3 = Color3.fromRGB(28, 31, 38)
	row.BorderSizePixel = 0
	row.Font = Enum.Font.Gotham
	row.TextSize = 13
	row.TextXAlignment = Enum.TextXAlignment.Left
	row.Text = text
	row.Parent = parent
	return row
end

local function toggle(parent, text, key)
	local row = button(parent, "")
	local function render()
		local on = Config.data[key[1]][key[2]]
		row.TextColor3 = on and Color3.fromRGB(80, 220, 140) or Color3.fromRGB(150, 155, 165)
		row.Text = (on and "  [x] " or "  [ ] ") .. text
	end

	track(row.MouseButton1Click:Connect(function()
		Config.data[key[1]][key[2]] = not Config.data[key[1]][key[2]]
		render()
		Config.save()
	end))
	render()
end

local function togglePart(parent, partName)
	local row = button(parent, "")
	local function selected()
		return table.find(Config.data.hitbox.parts, partName) ~= nil
	end

	local function render()
		local on = selected()
		row.TextColor3 = on and Color3.fromRGB(80, 220, 140) or Color3.fromRGB(150, 155, 165)
		row.Text = (on and "  [x] Part: " or "  [ ] Part: ") .. partName
	end

	track(row.MouseButton1Click:Connect(function()
		local parts = Config.data.hitbox.parts
		local index = table.find(parts, partName)
		if index then
			if #parts > 1 then table.remove(parts, index) end
		elseif #parts < 4 then
			parts[#parts + 1] = partName
		end
		render()
		Config.save()
	end))
	render()
end

local function slider(parent, text, key, min, max, step)
	local holder = Instance.new("Frame")
	holder.Size = UDim2.new(1, 0, 0, 38)
	holder.BackgroundTransparency = 1
	holder.Parent = parent
	local caption = label(holder, "")
	caption.Position = UDim2.new(0, 0, 0, 0)

	local bar = Instance.new("TextButton")
	bar.Size = UDim2.new(1, -8, 0, 14)
	bar.Position = UDim2.new(0, 4, 0, 20)
	bar.BackgroundColor3 = Color3.fromRGB(36, 40, 48)
	bar.BorderSizePixel = 0
	bar.Text = ""
	bar.Parent = holder

	local fill = Instance.new("Frame")
	fill.Size = UDim2.new(0, 0, 1, 0)
	fill.BackgroundColor3 = Color3.fromRGB(70, 130, 220)
	fill.BorderSizePixel = 0
	fill.Parent = bar

	local function render()
		local value = Config.data[key[1]][key[2]]
		local shown = step < 1 and string.format("%.2f", value) or tostring(math.floor(value + 0.5))
		caption.Text = string.format("%s: %s", text, shown)
		fill.Size = UDim2.new(math.clamp((value - min) / (max - min), 0, 1), 0, 1, 0)
	end

	local dragging = false
	track(bar.InputBegan:Connect(function(input)
		if input.UserInputType == Enum.UserInputType.MouseButton1 then dragging = true end
	end))
	track(UserInputService.InputEnded:Connect(function(input)
		if input.UserInputType == Enum.UserInputType.MouseButton1 and dragging then
			dragging = false
			Config.save()
		end
	end))
	track(UserInputService.InputChanged:Connect(function(input)
		if dragging and input.UserInputType == Enum.UserInputType.MouseMovement then
			local ratio = math.clamp((input.Position.X - bar.AbsolutePosition.X)
				/ math.max(bar.AbsoluteSize.X, 1), 0, 1)
			local value = math.clamp(min + ratio * (max - min), min, max)
			Config.data[key[1]][key[2]] = math.floor(value / step + 0.5) * step
			render()
		end
	end))
	render()
end

local function choiceRow(parent, text, key, options)
	local row = button(parent, "")
	row.TextColor3 = Color3.fromRGB(230, 233, 240)

	local function render()
		row.Text = "  " .. text .. ": " .. tostring(Config.data[key[1]][key[2]])
	end

	track(row.MouseButton1Click:Connect(function()
		local index = table.find(options, Config.data[key[1]][key[2]]) or 0
		Config.data[key[1]][key[2]] = options[(index % #options) + 1]
		render()
		Config.save()
	end))
	render()
end

local function keybindRow(parent, text, key)
	local row = button(parent, "")
	row.TextColor3 = Color3.fromRGB(230, 233, 240)
	local listening = false

	local function render()
		row.Text = "  " .. text .. ": " .. Config.data[key[1]][key[2]]
	end

	track(row.MouseButton1Click:Connect(function()
		listening = true
		row.Text = "  " .. text .. ": press a key"
	end))
	track(UserInputService.InputBegan:Connect(function(input)
		if not listening or input.UserInputType ~= Enum.UserInputType.Keyboard then return end
		if input.KeyCode == Enum.KeyCode.Unknown then return end
		Config.data[key[1]][key[2]] = input.KeyCode.Name
		listening = false
		render()
		Config.save()
	end))
	render()
end

local function makeDraggable(handle, target)
	local dragging, start, origin = false, nil, nil
	track(handle.InputBegan:Connect(function(input)
		if input.UserInputType == Enum.UserInputType.MouseButton1 then
			dragging = true
			start = input.Position
			origin = target.Position
		end
	end))
	track(UserInputService.InputEnded:Connect(function(input)
		if input.UserInputType == Enum.UserInputType.MouseButton1 then dragging = false end
	end))
	track(UserInputService.InputChanged:Connect(function(input)
		if dragging and input.UserInputType == Enum.UserInputType.MouseMovement then
			target.Position = UDim2.new(
				origin.X.Scale, origin.X.Offset + (input.Position.X - start.X),
				origin.Y.Scale, origin.Y.Offset + (input.Position.Y - start.Y))
		end
	end))
end

function UI.build()
	UI.destroy()

	local parent = (gethui and gethui()) or Players.LocalPlayer:WaitForChild("PlayerGui")
	gui = Instance.new("ScreenGui")
	gui.Name = "WorshipDuels"
	gui.ResetOnSpawn = false
	gui.IgnoreGuiInset = true
	gui.Parent = parent

	frame = Instance.new("Frame")
	frame.Size = UDim2.new(0, 240, 0, 470)
	frame.Position = UDim2.new(0, 40, 0, 100)
	frame.BackgroundColor3 = Color3.fromRGB(18, 20, 25)
	frame.BorderSizePixel = 0
	frame.Parent = gui

	local header = Instance.new("Frame")
	header.Size = UDim2.new(1, 0, 0, 30)
	header.BackgroundColor3 = Color3.fromRGB(26, 29, 36)
	header.BorderSizePixel = 0
	header.Parent = frame

	local title = label(header, "  WORSHIP · DUELS")
	title.TextColor3 = Color3.fromRGB(120, 190, 255)
	title.Size = UDim2.new(0.6, 0, 1, 0)
	local version = label(header, "v" .. Env.VERSION .. "  ")
	version.TextColor3 = Color3.fromRGB(120, 125, 140)
	version.TextXAlignment = Enum.TextXAlignment.Right
	version.Size = UDim2.new(0.4, 0, 1, 0)

	body = Instance.new("ScrollingFrame")
	body.Size = UDim2.new(1, -12, 1, -42)
	body.Position = UDim2.new(0, 6, 0, 36)
	body.BackgroundTransparency = 1
	body.BorderSizePixel = 0
	body.ScrollBarThickness = 3
	body.AutomaticCanvasSize = Enum.AutomaticSize.Y
	body.CanvasSize = UDim2.new(0, 0, 0, 0)
	body.Parent = frame

	local layout = Instance.new("UIListLayout")
	layout.Padding = UDim.new(0, 4)
	layout.Parent = body

	makeDraggable(header, frame)

	toggle(body, "ESP", { "esp", "enabled" })
	toggle(body, "Boxes", { "esp", "box" })
	toggle(body, "Names", { "esp", "name" })
	toggle(body, "Role / Team", { "esp", "role" })
	toggle(body, "Team colors", { "esp", "teamColors" })
	toggle(body, "Health", { "esp", "health" })
	toggle(body, "Distance", { "esp", "distance" })
	toggle(body, "Tracers", { "esp", "tracer" })
	slider(body, "ESP range", { "esp", "maxDistance" }, 20, 2000, 10)

	toggle(body, "Aim assist", { "aim", "enabled" })
	toggle(body, "Auto attack", { "aim", "autoAttack" })
	toggle(body, "Auto equip", { "aim", "autoEquip" })
	toggle(body, "Visible only", { "aim", "visibleOnly" })
	toggle(body, "Ignore team", { "aim", "ignoreTeam" })
	toggle(body, "Lock mouse", { "aim", "lockMouse" })
	choiceRow(body, "Bone", { "aim", "bone" }, { "Head", "HumanoidRootPart", "UpperTorso" })
	slider(body, "FOV", { "aim", "fov" }, 20, 400, 5)
	slider(body, "Smoothing", { "aim", "smooth" }, 0, 0.9, 0.05)
	slider(body, "Aim range", { "aim", "maxDistance" }, 10, 500, 10)
	slider(body, "Attack delay", { "aim", "attackDelay" }, 0.05, 1.2, 0.05)

	toggle(body, "Hitbox", { "hitbox", "enabled" })
	togglePart(body, "Head")
	togglePart(body, "HumanoidRootPart")
	togglePart(body, "UpperTorso")
	slider(body, "Hitbox scale", { "hitbox", "scale" }, 1, 3, 0.05)
	choiceRow(body, "Hitbox target", { "hitbox", "target" }, { "enemy", "local", "both" })
	toggle(body, "Disable collision", { "hitbox", "noCollide" })

	keybindRow(body, "UI key", { "ui", "keybind" })

	track(UserInputService.InputBegan:Connect(function(input, processed)
		if processed then return end
		local key = Enum.KeyCode[Config.data.ui.keybind]
		if key and input.KeyCode == key then
			frame.Visible = not frame.Visible
		end
	end))
end

function UI.notify(text, seconds)
	local parent = gui or Players.LocalPlayer:WaitForChild("PlayerGui")
	local box = Instance.new("TextLabel")
	box.Size = UDim2.new(0, 320, 0, 44)
	box.Position = UDim2.new(0.5, -160, 0, 40)
	box.BackgroundColor3 = Color3.fromRGB(150, 40, 40)
	box.BorderSizePixel = 0
	box.Font = Enum.Font.Gotham
	box.TextSize = 13
	box.TextWrapped = true
	box.TextColor3 = Color3.new(1, 1, 1)
	box.Text = "  " .. tostring(text)
	box.Parent = parent
	task.delay(seconds or 5, function()
		pcall(function() box:Destroy() end)
	end)
end

function UI.destroy()
	for _, connection in ipairs(connections) do
		pcall(function() connection:Disconnect() end)
	end
	table.clear(connections)
	if gui then
		pcall(function() gui:Destroy() end)
		gui = nil
		frame = nil
		body = nil
	end
end

return UI

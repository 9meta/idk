--!nonstrict

local Env = {
	VERSION = "1.1.0",
	SCRIPT_ID = "duels_mvs",
	API_URL = "https://tu-servidor.example/api/verify",
	SCRIPTS_URL = "https://tu-servidor.example/scripts/",
}

local function globals()
	return getgenv and getgenv() or _G
end

function Env.key()
	local g = globals()
	return g.WORSHIP_KEY or g.VNC_KEY or ""
end

function Env.hardwareId()
	if gethwid then
		local ok, value = pcall(gethwid)
		if ok and type(value) == "string" then return value end
	end
	return ""
end

function Env.loaderUrl()
	return Env.SCRIPTS_URL .. Env.SCRIPT_ID .. ".luau"
end

return Env

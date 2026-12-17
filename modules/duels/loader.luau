local URL = "https://tu-servidor.example/scripts/duels.luau"
local KEY = "TEST-KEY"
local EXPECTED_SHA256 = ""

getgenv().WORSHIP_KEY = getgenv().WORSHIP_KEY or KEY

local ok, source = pcall(function()
	return game:HttpGet(URL)
end)
if not ok or type(source) ~= "string" or source == "" then
	return warn("[Worship] could not download the module: " .. tostring(source))
end

if EXPECTED_SHA256 ~= "" then
	local hash
	if type(sha256) == "function" then
		hash = sha256(source)
	elseif type(syn) == "table" and type(syn.crypt) == "table" and syn.crypt.hash then
		hash = syn.crypt.hash(source)
	end
	if hash and string.lower(hash) ~= string.lower(EXPECTED_SHA256) then
		return warn("[Worship] bundle hash mismatch")
	end
end

local chunk, loadError = loadstring(source)
if not chunk then
	return warn("[Worship] bundle syntax error: " .. tostring(loadError))
end

local ran, runtimeError = pcall(chunk)
if not ran then
	warn("[Worship] runtime error: " .. tostring(runtimeError))
end

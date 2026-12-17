--!nonstrict

local License = {}
local ATTEMPTS = 2

local function escape(value)
	return (tostring(value or ""):gsub('[%c\\"]', function(ch)
		if ch == '"' then return '\\"' end
		if ch == "\\" then return "\\\\" end
		if ch == "\n" then return "\\n" end
		if ch == "\r" then return "\\r" end
		if ch == "\t" then return "\\t" end
		return string.format("\\u%04x", ch:byte())
	end))
end

local function http(url, body)
	local payload = {
		Url = url,
		Method = "POST",
		Body = body,
		Headers = { ["Content-Type"] = "application/json" },
	}
	if request then return request(payload) end
	if syn and syn.request then return syn.request(payload) end
	if http_request then return http_request(payload) end
	return nil
end

function License.verify(key)
	if type(key) ~= "string" or key == "" then return false, "empty key" end

	local body = string.format('{"key":"%s","hwid":"%s","script":"%s"}', escape(key),
		escape(Env.hardwareId()), escape(Env.SCRIPT_ID))

	local lastReason = "no connection to the license server"
	for _ = 1, ATTEMPTS do
		local response = http(Env.API_URL, body)
		if response then
			if response.StatusCode ~= 200 then
				lastReason = "HTTP " .. tostring(response.StatusCode)
			else
				local ok, decoded = pcall(function()
					return game:GetService("HttpService"):JSONDecode(response.Body)
				end)
				if not ok or type(decoded) ~= "table" then
					lastReason = "unreadable response"
				else
					return decoded.valid == true, tostring(decoded.reason or "")
				end
			end
		end
		if _ < ATTEMPTS then task.wait(0.4) end
	end
	return false, lastReason
end

return License

-- GT1 ROGUELIKE v0.1  (BizHawk Lua script for Gran Turismo, PS1, Simulation Mode)
-- Load with: Tools > Lua Console > open this file.  See README.txt.

local SAVE_FILE = "gt1_roguelike_save.lua"
local RAM_SIZE = 0x200000
local MAX_MONEY = 999999999

-- Wallet addresses (MainRAM offsets) taken from published US cheat codes.
-- Any other disc is found by the RAM search in calibrate().
local KNOWN = {
  { name = "US v1.0", addr = 0x09B864 },
  { name = "US v1.1", addr = 0x09B8F4 },
}

---------------------------------------------------------------- game data
local EVENTS = {
  [1] = { -- B licence
    { name = "Sunday Cup", need = "any car", open = true,
      tracks = { "Autumn Ring Mini", "High Speed Ring", "Grand Valley East" } },
    { name = "FF Challenge", need = "front-wheel drive",
      tracks = { "Deep Forest (reverse)", "Grand Valley East", "SS Route 11" } },
    { name = "FR Challenge", need = "front engine, rear drive",
      tracks = { "Grand Valley East (reverse)", "Deep Forest", "Grand Valley (reverse)" } },
    { name = "4WD Challenge", need = "four-wheel drive",
      tracks = { "Trial Mountain (reverse)", "Grand Valley", "SS Route 5 (reverse)" } },
    { name = "Lightweight Sports Battle", need = "lightweight car",
      tracks = { "Autumn Ring Mini (reverse)", "Clubman Stage R5", "Deep Forest (reverse)" } },
  },
  [2] = { -- A licence
    { name = "Clubman Cup", need = "any car", open = true,
      tracks = { "Autumn Ring", "Clubman Stage R5", "Trial Mountain" } },
    { name = "Gran Turismo Cup", need = "any car", open = true,
      tracks = { "Grand Valley", "Deep Forest", "SS Route 5", "Trial Mountain" } },
    { name = "Megaspeed Cup", need = "any car", open = true,
      tracks = { "High Speed Ring", "Test Course", "High Speed Ring (reverse)" } },
    { name = "US-Japan Championship", need = "American or Japanese car",
      tracks = { "Trial Mountain (reverse)", "SS Route 5", "High Speed Ring" } },
    { name = "UK-Japan Championship", need = "British or Japanese car",
      tracks = { "Trial Mountain (reverse)", "SS Route 5", "High Speed Ring" } },
    { name = "UK-US Championship", need = "British or American car",
      tracks = { "Trial Mountain (reverse)", "SS Route 5", "High Speed Ring" } },
    { name = "Normal Car World Speed", need = "untuned car",
      tracks = { "Autumn Ring Mini (reverse)", "Grand Valley East (reverse)", "SS Route 11 (reverse)" } },
  },
  [3] = { -- International A
    { name = "GT World Cup", need = "any car", open = true,
      tracks = { "High Speed Ring", "Trial Mountain", "Grand Valley", "SS Route 5",
                 "Deep Forest", "SS Route 11" } },
    { name = "Hard-Tuned Car Contest", need = "no race-modified or special cars",
      tracks = { "High Speed Ring (reverse)", "Grand Valley (reverse)", "Autumn Ring (reverse)" } },
  },
}
local BOSSES = { [1] = "Sunday Cup", [2] = "Gran Turismo Cup", [3] = "GT World Cup" }

local function R(t) return { tier = t } end
local function B(t) return { tier = t, boss = true } end
local PLANS = {
  B  = { R(1), R(1), B(1), R(1), R(1), B(1) },
  A  = { R(1), R(1), R(1), B(1), R(2), R(2), R(2), B(2) },
  IA = { R(1), R(1), R(1), B(1), R(2), R(2), B(2), R(3), R(3), B(3) },
}

local DRIVERS = {
  { name = "Privateer", money = 12000, lives = 3 },
  { name = "Trust Fund", money = 25000, lives = 2 },
  { name = "Scrapper", money = 8000, lives = 4 },
}
local MAKERS = { "Toyota", "Nissan", "Honda", "Mazda", "Mitsubishi", "Subaru" }

-- screen = drawn by the script; fee = taken by the script; others are on your honour
local CURSES = {
  mirror  = { name = "Smashed Mirror", text = "top centre of screen blacked out", mult = 1.2, screen = true },
  dash    = { name = "Dead Dashboard", text = "bottom of screen blacked out", mult = 1.5, screen = true },
  tunnel  = { name = "Tunnel Vision", text = "screen sides blacked out", mult = 1.6, screen = true },
  fog     = { name = "Fog Bank", text = "haze across the horizon", mult = 1.8, screen = true },
  roof    = { name = "Low Roof", text = "top 30% blacked out", mult = 1.7, screen = true },
  chase   = { name = "TV Contract", text = "[honour] chase camera only", mult = 1.1 },
  bumper  = { name = "Helmet Cam", text = "[honour] in-car camera only", mult = 1.2 },
  handb   = { name = "Cut Cable", text = "[honour] no handbrake", mult = 1.1 },
  noparts = { name = "Parts Strike", text = "[honour] buy no parts before this race", mult = 1.4 },
  fee     = { name = "Entry Fee", text = "pay 1,000 x tier to start", mult = 1.5, fee = true },
}
local CURSE_IDS = { "mirror", "dash", "tunnel", "fog", "roof", "chase", "bumper", "handb", "noparts", "fee" }

local RELICS = {
  spare     = { name = "Spare Chassis", text = "+1 life" },
  sponsor   = { name = "Title Sponsor", text = "+25% win bonus (stacks)" },
  insurance = { name = "Insurance Policy", text = "repair bills halved", unique = true },
  tow       = { name = "Tow Truck", text = "next lost race costs no life" },
  wipe      = { name = "Visor Tear-off", text = "remove screen curses for one race" },
  reroll    = { name = "Scout Report", text = "reroll one set of offers" },
  bank      = { name = "Savings Account", text = "5% interest per race survived (max 2,000)", unique = true },
  waiver    = { name = "Fee Waiver", text = "entry fees are free", unique = true },
  cash      = { name = "Cash Drop", text = "+5,000 credits now" },
}
local RELIC_IDS = { "spare", "sponsor", "insurance", "tow", "wipe", "reroll", "bank", "waiver", "cash" }
local BASE_BONUS = { 3000, 7000, 12000 }

---------------------------------------------------------------- state
local S = { phase = "calibrate", best = 0, note = "" }
local candidates, scans, confirm_abandon = nil, 0, false
local form, label, box, buttons, handlers = nil, nil, nil, {}, {}
local running = true

local function serialize(v)
  if type(v) == "table" then
    local out = {}
    for k, x in pairs(v) do
      local key = type(k) == "number" and ("[" .. k .. "]") or ("[" .. string.format("%q", k) .. "]")
      out[#out + 1] = key .. "=" .. serialize(x)
    end
    return "{" .. table.concat(out, ",") .. "}"
  elseif type(v) == "string" then
    return string.format("%q", v)
  end
  return tostring(v)
end

local function save()
  local f = io.open(SAVE_FILE, "w")
  if f then f:write("return " .. serialize(S)); f:close() end
end

local function load_save()
  local f = io.open(SAVE_FILE, "r")
  if not f then return end
  local src = f:read("*a"); f:close()
  local chunk = load(src, "save", "t", {})
  if not chunk then return end
  local ok, data = pcall(chunk)
  if ok and type(data) == "table" and data.phase then S = data end
end

local function rand(n)
  S.rng = (S.rng * 48271) % 2147483647
  return S.rng % n + 1
end

local function shuffled(list)
  local t = {}
  for i, v in ipairs(list) do t[i] = v end
  for i = #t, 2, -1 do
    local j = rand(i); t[i], t[j] = t[j], t[i]
  end
  return t
end

local function fmt(n)
  local s = tostring(math.floor(n))
  local out = s:reverse():gsub("(%d%d%d)", "%1,"):reverse()
  return (out:gsub("^,", ""))
end

---------------------------------------------------------------- wallet
local function wallet()
  if not S.addrs then return 0 end
  return mainmemory.read_u32_le(S.addrs[1])
end

local function set_wallet(v)
  v = math.floor(math.max(0, math.min(MAX_MONEY, v)))
  for _, a in ipairs(S.addrs or {}) do mainmemory.write_u32_le(a, v) end
end

local function add_money(d) set_wallet(wallet() + d) end

local function found(addrs, how)
  S.addrs, S.phase, S.note = addrs, "licence", "Wallet found (" .. how .. ")."
  candidates, scans = nil, 0
end

local function calibrate()
  local value = tonumber((forms.gettext(box):gsub("[^%d]", "")))
  if not value or value <= 0 or value > MAX_MONEY then
    S.note = "Type the credits the game shows right now (must be above 0)."
    return
  end
  if not candidates then
    for _, k in ipairs(KNOWN) do
      if mainmemory.read_u32_le(k.addr) == value then return found({ k.addr }, k.name) end
    end
  end
  local hits = {}
  if candidates then
    for _, a in ipairs(candidates) do
      if mainmemory.read_u32_le(a) == value then hits[#hits + 1] = a end
    end
  else
    for a = 0, RAM_SIZE - 4, 4 do
      if mainmemory.read_u32_le(a) == value then hits[#hits + 1] = a end
    end
  end
  scans = scans + 1
  if #hits == 0 then
    candidates, scans = nil, 0
    S.note = "No match. Check the number and try again from the GT mode menu."
  elseif #hits == 1 or (scans >= 3 and #hits <= 4) then
    found(hits, "RAM search")
  else
    candidates = hits
    S.note = #hits .. " possible spots. Change your credits (buy or sell something),\n" ..
             "type the new amount and press the button again."
  end
end

---------------------------------------------------------------- run logic
local function floor_info() return PLANS[S.plan][S.floor] end

local function make_offer(event, track, curses, info)
  local mult = 1
  for _, id in ipairs(curses) do mult = mult * CURSES[id].mult end
  local bonus = BASE_BONUS[info.tier] * mult * (info.boss and 3 or 1)
  return { event = event.name, need = event.need, track = track, curses = curses,
           bonus = math.floor(bonus / 100 + 0.5) * 100 }
end

local function make_offers()
  local info = floor_info()
  local curses = shuffled(CURSE_IDS)
  S.offers = {}
  if info.boss then
    local event = { name = BOSSES[info.tier], need = "any car" }
    local final = S.floor == #PLANS[S.plan]
    for i = 1, 3 do
      local c = final and { curses[i * 2 - 1], curses[i * 2] } or { curses[i] }
      S.offers[i] = make_offer(event, "FULL CHAMPIONSHIP", c, info)
    end
    return
  end
  local open, all = {}, {}
  for _, e in ipairs(EVENTS[info.tier]) do
    for _, t in ipairs(e.tracks) do
      all[#all + 1] = { e, t }
      if e.open then open[#open + 1] = { e, t } end
    end
  end
  -- at least one offer is always open to any car, so a run cannot soft-lock
  local picks = { shuffled(open)[1] }
  for _, p in ipairs(shuffled(all)) do
    if #picks == 3 then break end
    if p[1] ~= picks[1][1] or p[2] ~= picks[1][2] then picks[#picks + 1] = p end
  end
  for i, p in ipairs(shuffled(picks)) do
    S.offers[i] = make_offer(p[1], p[2], { curses[i] }, info)
  end
end

local function to_draft()
  make_offers()
  S.phase, S.pick, S.wiped = "draft", nil, false
end

local function new_run(driver)
  S.lives, S.floor = driver.lives, 1
  S.relics = { sponsor = 0, tow = 0, wipe = 0, reroll = 0 }
  S.maker = MAKERS[rand(#MAKERS)]
  set_wallet(driver.money)
  to_draft()
  S.note = driver.name .. ". First car: a used " .. S.maker ..
           " (any used car if you cannot afford one)."
end

local function has_curse(offer, key)
  for _, id in ipairs(offer.curses) do
    if CURSES[id][key] then return true end
  end
  return false
end

local function start_race()
  local o = S.offers[S.pick]
  S.phase, S.note = "racing", "Curses are live. Report the result after the race."
  if has_curse(o, "fee") and not S.relics.waiver then
    local fee = 1000 * floor_info().tier
    add_money(-fee)
    S.note = "Entry fee paid: " .. fmt(fee) .. ". Report the result after the race."
  end
end

local function interest()
  if S.relics.bank then add_money(math.min(2000, math.floor(wallet() * 0.05))) end
end

local function offer_relics()
  local pool = {}
  for _, id in ipairs(RELIC_IDS) do
    if not (RELICS[id].unique and S.relics[id]) then pool[#pool + 1] = id end
  end
  pool = shuffled(pool)
  S.relic_offer = { pool[1], pool[2], pool[3] }
  S.phase = "relic"
end

local function result(place)
  local info, o = floor_info(), S.offers[S.pick]
  S.best = math.max(S.best or 0, S.floor)
  S.wiped = false
  if place == 1 then
    local bonus = math.floor(o.bonus * (1 + 0.25 * S.relics.sponsor))
    add_money(bonus); interest()
    if S.floor == #PLANS[S.plan] then
      S.phase, S.note = "victory", "RUN COMPLETE with " .. fmt(wallet()) .. " credits."
    else
      offer_relics()
      S.note = "Win bonus +" .. fmt(bonus) .. ". Take one relic."
    end
  elseif place == 2 and not info.boss then
    interest()
    S.floor = S.floor + 1
    to_draft()
    S.note = "Podium. You survive, but no bonus and no relic."
  else
    local bill = math.floor(wallet() * (S.relics.insurance and 0.10 or 0.20))
    add_money(-bill)
    local saved = S.relics.tow > 0
    if saved then S.relics.tow = S.relics.tow - 1 else S.lives = S.lives - 1 end
    if S.lives <= 0 then
      set_wallet(0)
      S.phase, S.note = "over", "Out of lives on floor " .. S.floor .. ". Wallet wiped."
    else
      to_draft()
      S.note = "Failed. Repair bill " .. fmt(bill) ..
               (saved and ". Tow Truck saved your life." or ". You lost a life.")
    end
  end
end

local function take_relic(i)
  local id = S.relic_offer[i]
  if id == "spare" then S.lives = S.lives + 1
  elseif id == "cash" then add_money(5000)
  elseif RELICS[id].unique then S.relics[id] = true
  else S.relics[id] = S.relics[id] + 1 end
  S.floor = S.floor + 1
  to_draft()
  S.note = "Got " .. RELICS[id].name .. "."
end

---------------------------------------------------------------- UI
local function curse_lines(o)
  local t = {}
  for _, id in ipairs(o.curses) do
    t[#t + 1] = "   " .. CURSES[id].name .. ": " .. CURSES[id].text
  end
  return table.concat(t, "\n")
end

local function offer_text(i, o)
  return i .. ") " .. o.event .. " - " .. o.track .. "\n   Car: " .. o.need ..
         "   Win bonus: " .. fmt(o.bonus) .. "\n" .. curse_lines(o)
end

local function render()
  local lines, caps = {}, {}
  handlers = {}
  local function add(s) lines[#lines + 1] = s end
  local function button(i, caption, fn) caps[i], handlers[i] = caption, fn end

  if S.relics and S.phase ~= "calibrate" and S.phase ~= "licence" and S.phase ~= "driver" then
    add("FLOOR " .. S.floor .. "/" .. #PLANS[S.plan] .. (floor_info().boss and " (BOSS)" or "") ..
        "   LIVES " .. S.lives .. "   WALLET " .. fmt(wallet()))
    local held = {}
    for _, id in ipairs(RELIC_IDS) do
      local n = S.relics[id]
      if n == true then held[#held + 1] = RELICS[id].name
      elseif type(n) == "number" and n > 0 then held[#held + 1] = RELICS[id].name .. " x" .. n end
    end
    if #held > 0 then add("Relics: " .. table.concat(held, ", ")) end
  end
  add(S.note or "")
  add("")

  if S.phase == "calibrate" then
    add("Open Simulation (GT) mode, then type the credits\nthe game shows into the box below.")
    button(1, "Find my wallet", calibrate)
  elseif S.phase == "licence" then
    add("Which licences does this save have?\nOptional: type a seed number in the box first.")
    local function pick(plan)
      return function()
        local seed = tonumber((forms.gettext(box):gsub("[^%d]", ""))) or os.time()
        S.seed = seed % 2147483646 + 1
        S.rng, S.plan, S.phase = S.seed, plan, "driver"
        S.note = "Seed " .. seed
      end
    end
    button(1, "B only (6 floors)", pick("B"))
    button(2, "B + A (8 floors)", pick("A"))
    button(3, "B + A + International A (10 floors)", pick("IA"))
    button(4, "Search for the wallet again", function()
      S.addrs, S.phase, S.note = nil, "calibrate", ""
    end)
  elseif S.phase == "driver" then
    add("Pick your driver. Your wallet will be overwritten.")
    for i, d in ipairs(DRIVERS) do
      button(i, d.name .. ": " .. fmt(d.money) .. " credits, " .. d.lives .. " lives",
             function() new_run(d) end)
    end
  elseif S.phase == "draft" then
    for i, o in ipairs(S.offers) do
      add(offer_text(i, o))
      button(i, "Take " .. i .. ": " .. o.event, function()
        S.pick, S.phase = i, "briefing"
        S.note = "Set up this race in the game."
      end)
    end
    if S.relics.reroll > 0 then
      button(4, "Use Scout Report (reroll)", function()
        S.relics.reroll = S.relics.reroll - 1
        make_offers()
      end)
    end
  elseif S.phase == "briefing" then
    add(offer_text(S.pick, S.offers[S.pick]))
    add("\nPress LOCK IN just before you start the race.")
    button(1, "LOCK IN", start_race)
  elseif S.phase == "racing" then
    add(offer_text(S.pick, S.offers[S.pick]))
    button(1, "I finished 1st", function() result(1) end)
    button(2, floor_info().boss and "2nd or 3rd (counts as a loss here)" or "2nd or 3rd",
           function() result(2) end)
    button(3, "4th or worse, or I quit", function() result(4) end)
    if S.relics.wipe > 0 and not S.wiped and has_curse(S.offers[S.pick], "screen") then
      button(4, "Use Visor Tear-off", function()
        S.relics.wipe, S.wiped = S.relics.wipe - 1, true
      end)
    end
  elseif S.phase == "relic" then
    for i, id in ipairs(S.relic_offer) do
      add(i .. ") " .. RELICS[id].name .. ": " .. RELICS[id].text)
      button(i, "Take " .. RELICS[id].name, function() take_relic(i) end)
    end
  else -- over / victory
    add("Best floor so far: " .. (S.best or 0))
    add("Load your clean savestate, then start a new run.")
    button(1, "New run", function() S.phase, S.note = "licence", "" end)
  end

  if S.phase == "draft" or S.phase == "briefing" or S.phase == "racing" or S.phase == "relic" then
    button(5, confirm_abandon and "Really abandon? Press again" or "Abandon run", function()
      if confirm_abandon then
        S.phase, S.note, confirm_abandon = "licence", "Run abandoned.", false
      else
        confirm_abandon = true
      end
    end)
  end

  forms.settext(label, table.concat(lines, "\n"))
  for i = 1, 5 do
    if caps[i] then forms.settext(buttons[i], caps[i]) end
    forms.setproperty(buttons[i], "Visible", caps[i] ~= nil)
  end
  forms.setproperty(box, "Visible", S.phase == "calibrate" or S.phase == "licence")
end

local function click(i)
  local fn = handlers[i]
  if not fn then return end
  local ok, err = pcall(function()
    if i ~= 5 then confirm_abandon = false end
    local before = S.phase
    fn()
    if S.phase ~= before then forms.settext(box, "") end
    save()
    render()
  end)
  if not ok then forms.settext(label, "SCRIPT ERROR: " .. tostring(err)) end
end

---------------------------------------------------------------- drawing
local function draw()
  if not S.relics then return end
  local w, h = client.bufferwidth(), client.bufferheight()
  local function area(x1, y1, x2, y2, colour)
    gui.drawBox(math.floor(w * x1), math.floor(h * y1), math.floor(w * x2), math.floor(h * y2),
                colour or 0xFF000000, colour or 0xFF000000)
  end
  if S.phase == "racing" and not S.wiped then
    for _, id in ipairs(S.offers[S.pick].curses) do
      if id == "mirror" then area(0.28, 0, 0.72, 0.20)
      elseif id == "dash" then area(0, 0.76, 1, 1)
      elseif id == "tunnel" then area(0, 0, 0.18, 1); area(0.82, 0, 1, 1)
      elseif id == "fog" then area(0, 0.32, 1, 0.50, 0xB0C8C8C8)
      elseif id == "roof" then area(0, 0, 1, 0.30)
      end
    end
  end
  if S.phase == "racing" or S.phase == "draft" or S.phase == "briefing" or S.phase == "relic" then
    gui.drawText(2, 2, "F" .. S.floor .. "/" .. #PLANS[S.plan] .. " LIVES " .. S.lives,
                 0xFFFFFF00, 0xC0000000, 10)
  elseif S.phase == "over" then
    gui.drawText(math.floor(w * 0.3), math.floor(h * 0.45), "RUN OVER", 0xFFFF3030, 0xFF000000, 24)
  end
end

---------------------------------------------------------------- main
load_save()
form = forms.newform(520, 560, "GT1 Roguelike", function() running = false end)
label = forms.label(form, "", 10, 8, 490, 280)
box = forms.textbox(form, "", 200, 24)
forms.setproperty(box, "Left", 12)
forms.setproperty(box, "Top", 295)
for i = 1, 5 do
  buttons[i] = forms.button(form, "", function() click(i) end, 10, 325 + (i - 1) * 36, 485, 32)
end
event.onexit(function() save(); forms.destroy(form) end)
render()

local frame = 0
while running do
  draw()
  frame = frame + 1
  if frame % 60 == 0 and S.phase ~= "calibrate" then render() end
  emu.frameadvance()
end

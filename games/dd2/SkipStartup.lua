-- Shorten the game's startup image slideshow using its normal skip operation.
-- The title menu, save initialization and gameplay movies use other components.
local startup = sdk.find_type_definition("app.GUIStartUp")
local imageSlide = sdk.find_type_definition("via.gui.ImageSlide")
local update = startup and startup:get_method("update")
local skip = imageSlide and imageSlide:get_method("skip()")
local nextIndex = imageSlide and imageSlide:get_method("get_NextIndex")
if not update or not skip or not nextIndex then
    return
end

local lastSlide, lastIndex
sdk.hook(update, function(args)
    local gui = sdk.to_managed_object(args[2])
    local slide = gui and gui:get_field("ImageSlide")
    if not slide then return end
    local index = nextIndex:call(slide)
    local count = gui:get_field("TextureCount")
    if type(index) ~= "number" or type(count) ~= "number" or count < 1 or index >= count then
        return
    end
    local address = slide:get_address()
    if address == lastSlide and index == lastIndex then return end
    lastSlide, lastIndex = address, index
    skip:call(slide)
    log.info("[PicoHub] Startup logo skipped, slide " .. index)
end, function(result)
    return result
end)

-- Follow the normal title-to-menu transition once the title is accepting input.
-- Leave the game's first-run checks and all later menus under player control.
local title = sdk.find_type_definition("app.ui030201")
local flow = sdk.find_type_definition("app.ui030201.FlowId")
local base = sdk.find_type_definition("app.GUIBase")
local updateTitle = title and title:get_method("update")
local nextFlow = title and title:get_method("setFlowId")
local canInput = base and base:get_method("get_IsGuiEnableInput")
local function phase(name)
    local field = flow and flow:get_field(name)
    return field and tonumber(field:get_data(nil))
end
local titlePhase, menuPhase = phase("Title"), phase("SelectMenu")
if not updateTitle or not nextFlow or not canInput or not titlePhase or not menuPhase then return end

local acknowledged = false
sdk.hook(updateTitle, function(args)
    if not acknowledged then thread.get_hook_storage().gui = sdk.to_managed_object(args[2]) end
end, function(result)
    local gui = not acknowledged and thread.get_hook_storage().gui
    if gui and tonumber(gui:get_field("FlowNow")) == titlePhase
        and not gui:get_field("IsWaitFadeIn") and not gui:get_field("NeedCheckUseSkipFlow")
        and canInput:call(gui) then
        acknowledged = true
        nextFlow:call(gui, menuPhase, true)
        log.info("[PicoHub] Opened the title's main menu")
    end
    return result
end)

-- DD2 restores the system slot after parsing config.ini. Wait until the
-- title's first update, before gameplay, and change the preset at most once.
-- Never reapply it on loading, opening Options or returning to the title.
local up = sdk.find_type_definition("via.render.UpscalingInterface")
local kind = sdk.find_type_definition("via.render.UpscalingInterface.UpscalingAlgorithm")
local function applyStereoQuality()
    if not up or not kind then return end
    local config = json.load_file("PicoHub_Stereo41.json")
    if config and config.keepGamePreset then return end
    local alg = up:get_method("getUpscalingAlgorithm"):call(nil)
    local dlss = kind:get_field("DLSS")
    if not dlss or alg ~= dlss:get_data(nil) then
        log.info("[Stereo41] Non-DLSS or unknown algorithm, preset unchanged: " .. tostring(alg))
        return
    end
    if not up:get_method("get_UpscalingReady"):call(nil)
        or up:get_method("get_UpscalingQualityCount"):call(nil) ~= 7 then return end
    local quality = up:get_method("get_UpscalingQuality")
    local before = quality:call(nil)
    if before ~= 1 and before ~= 2 then return end
    up:get_method("set_UpscalingQuality"):call(nil, 3)
    log.info("[Stereo41] Title DLSS request " .. before .. " -> " .. tostring(quality:call(nil)))
end
local seenTitle, attempted = false, false
sdk.hook(updateTitle, function(args)
    if attempted then return end
    local obj = sdk.to_managed_object(args[2])
    local id = obj and tonumber(obj:get_field("FlowNow"))
    seenTitle = id ~= nil and id >= 1 and id <= titlePhase
    if id == menuPhase then attempted = true end
end, function(result) return result end)
re.on_frame(function()
    if not seenTitle or attempted then return end
    attempted = true
    local ok, why = pcall(applyStereoQuality)
    if not ok then log.warn("[Stereo41] Skipped DLSS setup: " .. tostring(why)) end
end)

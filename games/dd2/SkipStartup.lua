-- Quality is independent from the optional logo and title-flow shortcuts.
-- A missed UI hook or a short wait for the upscaler must not silently force
-- performance mode for the remainder of the session.
local up=sdk.find_type_definition("via.render.UpscalingInterface")
local kind=sdk.find_type_definition("via.render.UpscalingInterface.UpscalingAlgorithm")
local quality=up and up:get_method("get_UpscalingQuality")
local setQuality=up and up:get_method("set_UpscalingQuality")
local ready=up and up:get_method("get_UpscalingReady")
local count=up and up:get_method("get_UpscalingQualityCount")
local algorithm=up and up:get_method("getUpscalingAlgorithm")
local dlss=kind and kind:get_field("DLSS")
local active,armed,first=false,false,false
local untilTime,nextCheck,attempts=0,0,0
local function arm(reason)
    untilTime=os.clock()+18
    nextCheck=0
    attempts=0
    log.info("[Space44] Check VR quality at "..reason)
end
local function read()
    if not (quality and setQuality and ready and count and algorithm and dlss) then return end
    if not ready:call(nil) or count:call(nil)~=7 or algorithm:call(nil)~=dlss:get_data(nil) then return end
    return tonumber(quality:call(nil))
end
local function apply()
    local before=read()
    if not before then return end
    local config=json.load_file("PicoHub_Stereo41.json")
    if not config or config.keepGamePreset~=false then untilTime=0;active=false;return end
    if before==3 then
        active=true
        if attempts>0 then untilTime=0 end
        return
    end
    if before~=1 and before~=2 then active=false;untilTime=0;return end
    if attempts>=2 then
        untilTime=0
        log.warn("[Space44] Quality not retained after two attempts, leaving game in control")
        return
    end
    attempts=attempts+1
    setQuality:call(nil,3)
    nextCheck=os.clock()+1
    local readback=read()
    active=readback==3
    log.info("[Space44] DLSS "..before.." -> "..tostring(readback).." (confirm raster in dd2vr.log)")
end
local function onMenu(gui)
    local open=gui and (gui:get_field("IsWaitInput") or gui:get_field("IsPause"))
    if open then
        if not armed and active and read()==3 then arm("reload menu");armed=true end
        if armed then untilTime=os.clock()+18 end
    elseif armed then armed=false end
end
local function install()
    local t=sdk.find_type_definition("app.ui030201")
    local update=t and t:get_method("update")
    if update then
        sdk.hook(update,function(args)
            if not first then
                first=true;arm("title")
            end
        end,function(ret)return ret end)
    end
    local menu=sdk.find_type_definition("app.ui023401")
    local tick=menu and menu:get_method("update")
    if tick then
        sdk.hook(tick,function(args)
            if active or armed then pcall(onMenu,sdk.to_managed_object(args[2])) end
        end,function(ret)return ret end)
    end
    re.on_frame(function()
        if untilTime==0 then return end
        local now=os.clock()
        if now>untilTime then untilTime=0;armed=false;return end
        if now<nextCheck then return end
        nextCheck=now+.5
        local ok,err=pcall(apply)
        if not ok then
            untilTime=0;active=false;armed=false
            log.warn("[Space44] Quality check inactive: "..tostring(err))
        end
    end)
end
local qualityOk,qualityErr=pcall(install)
if not qualityOk then log.warn("[Space44] Quality hook inactive: "..tostring(qualityErr)) end


-- Shorten the game's startup image slideshow using its normal skip operation.
-- The title menu, save initialization and gameplay movies use other components.
do
local startup = sdk.find_type_definition("app.GUIStartUp")
local imageSlide = sdk.find_type_definition("via.gui.ImageSlide")
local update = startup and startup:get_method("update")
local skip = imageSlide and imageSlide:get_method("skip()")
local nextIndex = imageSlide and imageSlide:get_method("get_NextIndex")
if update and skip and nextIndex then
local lastSlide, lastIndex, tries = nil, nil, 0
sdk.hook(update, function(args)
    local gui = sdk.to_managed_object(args[2])
    local slide = gui and gui:get_field("ImageSlide")
    if not slide then return end
    local index = nextIndex:call(slide)
    local count = gui:get_field("TextureCount")
    if type(index) ~= "number" or type(count) ~= "number" or count < 1 or index < 0 or index > count then
        return
    end
    local address = slide:get_address()
    if address ~= lastSlide or index ~= lastIndex then
        lastSlide, lastIndex, tries = address, index, 0
    end
    tries = tries + 1
    -- NextIndex can already equal TextureCount while the last image is visible.
    -- Retry native skip if the slideshow was still fading in on its first tick.
    if tries > 240 or (tries - 1) % 6 ~= 0 then return end
    local ok = pcall(function() skip:call(slide) end)
    if tries == 1 or tries == 61 then
        log.info("[PicoHub] Startup skip request, next " .. index .. "/" .. count .. ", tick " .. tries .. ", call " .. tostring(ok))
    end
end, function(result)
    return result
end)

end
end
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

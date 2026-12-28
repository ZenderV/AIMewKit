"""Player-only integration with the pinned RoomCatList host. No stock or night service."""
from pathlib import Path
import re
import sys


def customize(name, body):
    def once(old, new):
        nonlocal body
        if body.count(old)!=1:
            raise ValueError((name,old,body.count(old)))
        body=body.replace(old,new)
    if name=='game_reader.hpp':
        once('bool ReadNarrowString(', 'bool ReadSaveString(std::uintptr_t address, std::string& result);\nbool ReadNarrowString(')
    if name=='game_reader.cpp':
        once('EngineString& s, std::uintptr_t& data) {','EngineString& s, std::uintptr_t& data, std::size_t limit=kMaxString) {')
        once('s.size > kMaxString ||','s.size > limit ||')
        once('bool ReadNarrowString(',r"""bool ReadSaveString(std::uintptr_t address, std::string& result) {
    result.clear();
    EngineString s{};
    std::uintptr_t data=0;
    if(!StringStorage(address,false,s,data,8192)||!s.size)return false;
    std::string text(s.size,'\0');
    if(!ReadBytes(data,text.data(),text.size())||text.find('\0')!=std::string::npos)return false;
    result.swap(text);
    return true;
}
bool ReadNarrowString(""")
    if name=='mod.cpp':
        once('#include <filesystem>', '#include <filesystem>\n#include "player_daily.hpp"')
        start=body.index('void Log(const std::string& message) {')
        end=body.index('void PublishMouseCapture()',start)
        body=body[:start]+'void Log(const std::string& message) { player_daily::event(message); }\n\n'+body[end:]
        once('g_ini_path=(mewkit::lab::uiFolder(mkAssetDir)', 'player_daily::folder=mkAssetDir;\n    g_ini_path=(mewkit::lab::uiFolder(mkAssetDir)')
        once('if(!probe)MKScan(tracking);',
             'if(!probe)MKScan(tracking);\n            if(!probe && g_has_house && !g_view.screening && !g_view.IsParents()) mkDailyPoll();')
        # Use the destination PC's own Chinese font on a clean install.
        once('const auto font_path=', 'auto font_path=')
        once('Log("Native UI font cache is missing; apply the DLL and assets together."); return false;',
             'font_path=std::string(windows_path.data())+"\\\\Fonts\\\\msyh.ttc";\n        if(!std::filesystem::is_regular_file(std::filesystem::u8path(font_path),font_error))return false;')
        once('if(std::filesystem::is_regular_file(std::filesystem::u8path(fallback),font_error))',
             'if(font_path!=fallback&&std::filesystem::is_regular_file(std::filesystem::u8path(fallback),font_error))')
        once('#include "night_panel.inl"', '#include "player_hud.inl"')
        once('g_mouse.SetPanel(g_open &&', 'g_mouse.SetPanel((g_open || g_mouse.Hud()) &&')
        once('g_failed || !g_open || !g_has_house', 'g_failed || (!g_open && !g_mouse.Hud()) || !g_has_house')
        once('if (mewkit::lab::needsHousePoll(g_open || controller.enabled() || mk.running || mkResume)) PollRoom(false);',
             'PollRoom(false);')
        once('const bool tracking=mewkit::lab::needsHousePoll(g_open || controller.enabled() || mk.running || mkResume);',
             'const bool tracking=true;')
        once('mkAutoMorning(g_open);', 'if(!g_has_house || probe || g_open) g_mouse.ClearHud();')
        once('if (!g_open && !g_was_open && !MKShowing()', 'if (!g_has_house && !g_open && !g_was_open && !MKShowing()')
        once('MKToast();','MKToast(); playerHud();')
        # Never inherit the previous diagnostic window's size or an off-screen position.
        lo=body.index('    const float height = std::min(780.0f')
        hi=body.index('        const auto position = ImGui::GetWindowPos();',lo)
        body=body[:lo]+"""
    const float width=std::min(1190.f,io.DisplaySize.x*.94f);
    const float height=std::min(812.f,io.DisplaySize.y*.90f);
    ImGui::SetNextWindowSize({width,height});
    ImGui::SetNextWindowPos({io.DisplaySize.x*.5f,io.DisplaySize.y*.5f},ImGuiCond_Always,{.5f,.5f});
    if(ImGui::Begin("猫舍管理###PlayerHouse",&g_open,ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoCollapse|
        ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings)){
        ImGui::SetWindowFontScale(std::clamp(std::min(width/940.f,height/635.f),.58f,1.f));
        roomcats::ui::WindowPaper(true,false,"猫舍管理");
"""+body[hi:]
        once('g_font_glyphs.AddBasicLatin();','g_font_glyphs.AddText("猫舍管理…→·");g_font_glyphs.AddBasicLatin();')
        rooms = Path(__file__).resolve().parents[2] / "rooms"
        files = [rooms / name for name in (
            "core/targets.inl", "player/player_panel.inl", "player/player_hud.inl",
            "player/player_plan.inl", "house/today.inl", "ui/today_ui.inl",
            "house/care/remains.inl", "house/delivery/surplus.inl", "player/player_decor.inl")]
        for group in ("house/daily", "ui/views"):
            files.extend(sorted((rooms / group).glob("*.inl")))
        if "--shared-preview" in sys.argv or "--shared-player" in sys.argv:
            files.append(rooms / "player/player_px_settings.inl")
        if "--shared-player" in sys.argv:
            files.append(rooms / "player/player_px_flow.inl")
            files.append(rooms / "player/player_px_dispatch.hpp")
            files.append(rooms / "player/player_pf_apply.inl")
            files.append(rooms / "player/player_status.hpp")
        glyphs = "".join(path.read_text("utf8") for path in files)
        once('g_font_glyphs.AddBasicLatin();','g_font_glyphs.AddBasicLatin();g_font_glyphs.AddText("'+
             ''.join(sorted(set(re.findall('[一-鿿]', glyphs))))+'");')
    if name=='mouse_router.hpp':
        once('    void SetPanel(','''    MouseRect hud[2]{};
    bool Hud()const noexcept{return hud[0].right||hud[1].right;}
    void ClearHud()noexcept{hud[0]={};hud[1]={};}
    void SetPanel(''')
        once('tooltip_.Contains(x_, y_)','tooltip_.Contains(x_, y_) || hud[0].Contains(x_,y_) || hud[1].Contains(x_,y_)')
    return body

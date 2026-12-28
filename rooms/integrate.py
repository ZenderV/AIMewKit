"""Build an isolated translation unit against the pinned host, without changing its sources."""

import sys
from pathlib import Path
if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from rooms.source_tree import headers
from rooms.generators.assets import host
import re
from sim.home.core.catalog import DATA
from rooms.generators.skills import generate
from rooms.generators.traits import generate as generate_traits
from rooms.generators.routes import generate as generate_routes

src=host/'src'
out=host/'build'
def emit(name,body):
    dest=out/name
    if not dest.exists() or dest.read_text(encoding='utf8')!=body:
        dest.write_text(body,encoding='utf8')
# Preserve native manual actions. Only tagged automatic remains deliveries need
# the stronger eligibility check, both on pipe entry and at the actual click.
actions=(src/'native_actions.cpp').read_text(encoding='utf8')
for old,new in [
    ('#include "native_actions.hpp"', '#include "native_actions.hpp"\n#include "remains_guard.hpp"'),
    ('bool DeliveryAvailable(', '#include "native_remains.inl"\n\nbool DeliveryAvailable('),
    ('    if (a.npc < 0 || a.npc > kDiscardDestination) return false;',
     '''    if (a.npc < 0 || a.npc > kDiscardDestination) return false;
    if (a.kind==CatActionKind::Donate && a.marker.compare(0,8,"surplus:")==0 &&
        !VerifySurplusAction(a)) {
        reason=roomcats::Tx("猫身份或接收条件变化，取消操作"); return false;
    }
    if (a.kind==CatActionKind::Donate && a.marker.compare(0,8,"remains:")==0 &&
        !VerifyRemainsAction(a)) {
        reason=roomcats::Tx("遗体身份或接收条件变化，取消操作"); return false;
    }''')
]:
    if actions.count(old)!=1:raise RuntimeError(old)
    actions=actions.replace(old,new)
emit('mk_actions.cpp',actions)
# Capture IDs before upstream reclassifies some Disorders as positive mutations.
# Only extend the private cache. The host CatDetails ABI remains unchanged.
reader=(src/'cat_details.cpp').read_text(encoding='utf8')
for old,new in [
 ('#include "cat_details.hpp"', '#include "cat_details.hpp"\n#include "breeding.hpp"\nnamespace roomcats { int MateCharm(std::uintptr_t) noexcept; }'),
 ('    CatDetails details;', '    CatDetails details;\n    mewkit::Genes genes;'),
 ('    CatDetails out;', '    CatDetails out;\n    mewkit::Genes g;'),
 ('    out.real = native.real;', '''    out.real = native.real;
    g.seed=Field<std::uint64_t>(bytes,0); // v19 serializer at 22F46B..22F477
    g.banned = (Field<unsigned>(bytes,0xBF8)&(1u<<21))!=0;
    g.fertility = Field<double>(bytes,0xBF0);
    g.libido = Field<double>(bytes,0xBB8);
    g.lover = Field<std::int64_t>(bytes,0xBC8);
    g.affection = Field<double>(bytes,0xBD0);
#ifdef MK_PF_LIVE
    g.rival=Field<std::int64_t>(bytes,0xBD8);
    g.hostility=Field<double>(bytes,0xBE0);
    g.aggression=Field<double>(bytes,0xBE8);
    g.hungry=(Field<unsigned>(bytes,0xBF8)&4)!=0;
    for(int i=0;i<14;++i)g.pfParts[i+1]=Field<int>(bytes,0x90+i*0x54);
#endif
    g.preferenceSex = Field<int>(bytes,0x5C);
    g.mateCharm = MateCharm(data);
    g.retired = (Field<unsigned>(bytes,0xBF8)&2)!=0;
    g.dead = Field<unsigned char>(bytes,0x7AC)!=0 || death!=-1;
    // 1EDC69 / 1EDD0F, serialized at 22FE85 after the adventure history.
    g.aging = Field<int>(bytes,0xC34);
    g.act=Field<unsigned char>(bytes,0xC08);
    g.chapter=Field<unsigned char>(bytes,0xC09);
    g.difficulty=Field<unsigned char>(bytes,0xC0A);
    g.complete=g.aging>=0&&g.aging<=2;
    // 738AE3..73911C and 22EF5D..22F01D, +4 is the part frame.
    const int parts[]={0,1,2,3,5,13};
    for(int i=0;i<6;++i)g.appearance[i]=Field<int>(bytes,0x90+parts[i]*0x54);
    std::string origin;
#ifdef MK_BETA_PURE
    const auto founderFlags=Field<std::uint64_t>(bytes,0xbf8);
    const bool ordinary=(founderFlags==0||founderFlags==1||founderFlags==3)&&
       ReadNarrowString(data+0x38,out.marker)&&ReadNarrowString(data+0xc10,out.collar)&&
       ReadNarrowString(data+0xb90,origin)&&origin=="None"&&out.collar=="Colorless"&&
       (out.marker.empty()||out.marker=="None");
    g.classifyFounder(founderFlags,ordinary);
#else
    g.founderMetadata=Field<std::uint64_t>(bytes,0xbf8)==0&&
       ReadNarrowString(data+0x38,out.marker)&&ReadNarrowString(data+0xc10,out.collar)&&
       ReadNarrowString(data+0xb90,origin)&&origin=="None"&&out.collar=="Colorless";
#endif
    // 22FD28..22FD73 and 22D41F. Empty v5 records can retain an old name.
    for(int slot=0;slot<5;++slot){
        const int off=0x9b0+slot*0x60;
        if(Field<std::int64_t>(bytes,off)==-1||!Field<std::uint64_t>(bytes,off+0x18))continue;
        std::string id;
        if(!ReadNarrowString(data+off+8,id)||id.empty()||id.size()>150)g.gearKnown=false;
        else{
            g.worn.push_back(id);
            g.itemChapter[id]=Field<signed char>(bytes,off+0x58);
        }
    }
    for(int i=0;i<16;++i){
        int n=Field<int>(bytes,0x744+i*4);
        if(n<0||n>10000)g.complete=false;else g.injuries+=n;
    }
    const auto count=Field<unsigned>(bytes,0xC);
    const auto log=Field<std::uintptr_t>(bytes,0x10);
    if(count>4096||count>Field<unsigned>(bytes,8))g.complete=false;
    else if(count){
        std::vector<unsigned char> records(count);
        if(!log||!ReadBytes(log,records.data(),count))g.complete=false;
        else for(auto kind:records)if(kind<9)g.defended=true;
    }
    for(int slot=0;slot<6;++slot){
        const int off=slot<4?0x810+slot*0x20:0x910+(slot-4)*0x28;
        std::string skill;
        if(!ReadNarrowString(data+off,skill)||skill.size()>150){g.complete=false;continue;}
        if(skill.empty()||skill=="None")continue;
        const auto level=slot<4?1:Field<int>(bytes,off+0x20);
        if(level<0||level>1000){g.complete=false;continue;}
        for(auto& ch:skill)if(ch>='a'&&ch<='z')ch-='a'-'A';
        auto key=std::string(slot<4?"A/":"P/")+skill;
        g.skills[key]=int(level);
        g.keys.insert(key);
    }'''),
 ('        (bad ? out.bad', '''        const auto mkPart=NormalizePart(unsigned(key));
#ifdef MK_PF_LIVE
        if(mkPart==10)g.pfParts[0]=std::int32_t(key>>32);
#endif
        g.markPart(std::string("M/")+Category(mkPart)+"/"+std::to_string(std::int32_t(key>>32)),mkPart);
        (bad ? out.bad'''),
 ('            bool positive_mutation = false;', '''            ++g.slots;
            g.keys.insert("D/"+disorder);
            bool positive_mutation = false;'''),
 ('{bytes, game_day, out};','{bytes, game_day, out, std::move(g)};')]:
    if reader.count(old)!=1: raise RuntimeError(old)
    reader=reader.replace(old,new)
reader+='''
const mewkit::Genes* mewkit::genes(Id id,Id revision){
    auto i=roomcats::g_cache.find(id);
    if(i==roomcats::g_cache.end()||i->second.details.revision!=revision)return nullptr;
    return &i->second.genes;
}
'''
emit('mk_details.cpp',reader)
pools=(DATA/'passive_pools.gon').read_text(encoding='utf8')
ids=re.search(r'(?m)^diseases\s*\[([^\]]+)\]',re.sub(r'//[^\n]*','',pools)).group(1).split()
if len(set(ids))!=22 or not all(re.fullmatch(r'\w+',i) for i in ids):raise RuntimeError("disease pool changed")
emit("diseases.inl",','.join('"'+key+'"' for key in ids))
generate(emit, player=True)
generate_traits(emit)
generate_routes(emit, player=True)
from rooms.generators.furniture import catalog as furniture_catalog, load_shapes, grids
import json
fittings=[]
shapes=load_shapes()
for key,(title,stats,rare) in sorted(furniture_catalog().items()):
    vector=','.join(str(stats[i]) for i in (0,1,2,3,4,6,7))
    name=json.dumps(title,ensure_ascii=False)
    shape=''.join(chr(65+x)+chr(65+y)+str(t) for x,y,t in shapes[key] if t in (1,2,3))
    fittings.append('{"%s",{%s,{%s},%s,%s,"%s"}},'%(key,name,vector,str(rare).lower(),str(bool(stats[5])).lower(),shape))
emit('fittings.inl','\n'.join(fittings))
maps=[]
for grid in grids():
    width=max(x for x,y in grid)+1
    height=max(y for x,y in grid)+1
    tiles=''.join(str(grid[x,y]) for y in range(height) for x in range(width))
    maps.append('{%d,%d,"%s"},'%(width,height,tiles))
emit('grids.inl','\n'.join(maps))
from rooms.generators.favor_tables import generate_favor
for name,body in generate_favor(DATA/'npc_favor_unlocks.gon',beta=True).items():
    emit(name,body)
sidebar=(src/'native_sidebar.cpp').read_text(encoding='utf8')
for old,new in [
    ('#include "native_args.hpp"', '#include "startup.hpp"'),
    ('args = AddOwnModPath(', 'args = mewkit::startup::registerPath('),
]:
    assert sidebar.count(old)==1,old
    sidebar=sidebar.replace(old,new)
site='    auto* scene = MewUI_GetSceneBindingScene(&g_house);'
assert sidebar.count(site)==1
sidebar=sidebar.replace('namespace roomcats {', '#include "cleaning.hpp"\n#include "clean_native.inl"\nnamespace roomcats {',1)
sidebar+='''
namespace roomcats {
// Match D2974..D2986. Reuse the verified house reader's calculator,
// but omit the display-specific final flag. Called on cache misses only.
int MateCharm(std::uintptr_t cat) noexcept {
    using Calculate=Stats* (__fastcall*)(void*,Stats*,const Stats*,std::uint8_t,std::uint8_t);
    alignas(16) const Stats defaults{-1,-1,-1,-1,-1,-1,-1};
    alignas(16) Stats result{};
    __try {
        const auto image=g_api.GetGameBase();
        auto p=reinterpret_cast<Calculate>(image+0xC1820)(reinterpret_cast<void*>(cat),&result,&defaults,1,0);
        if(p==&result&&result[5]>=-100000&&result[5]<=100000)return result[5];
    } __except(EXCEPTION_EXECUTE_HANDLER) {}
    return -100001;
}
}
'''
tick='void __cdecl UiTick(void*) {'
assert sidebar.count(tick)==1
sidebar='#include "auto_night.hpp"\n'+sidebar.replace(tick,'#include "night_native.inl"\n'+tick)
emit('mk_sidebar.cpp',sidebar.replace(site,site+'\n    if(!mewkit::overnight::run.finished()&&!mewkit::overnight::run.held)mewkit::clean::tick(g_api.GetGameBase(),reinterpret_cast<std::uintptr_t>(scene));\n    if(mkNightTick(scene))return;'))
mod=(src/'mod.cpp').read_text(encoding='utf8')
mod='#include "cleaning.hpp"\n#include "auto_night.hpp"\n'+mod
view=(src/'list_ui.inl').read_text(encoding='utf8')
a=view.index('        if (g_view.IsParents() || g_view.screening) {',view.index("void DrawUi()"))
b=view.index('    ImGui::End();',a)
view=view[:a]+'        DrawMK();\n    }\n'+view[b:]
view=view.replace('roomcats::Tx("猫咪列表###RoomCatsPanel")','"猫舍分房###RoomCatsPanel"').replace('roomcats::Tx("猫咪列表")','"猫舍分房"')
glyphs=''.join(sorted({ch for p in [*headers(),out/'skills.inl',out/'equipment.inl',out/'roles.inl',out/'destinations.inl',out/'routes.inl',out/'fittings.inl',out/'reward_info.inl',src/'trait_catalog.generated.hpp'] for ch in p.read_text(encoding='utf8') if ord(ch)>127}))+'猫舍分房'
for old,new in [
 ('std::string g_ini_path;', 'std::string g_ini_path;\nstd::filesystem::path mkAssetDir;'),
 ('std::filesystem::u8path(g_ini_path).parent_path()/"assets"', 'mkAssetDir/"assets"'),
 ('g_ini_path = (std::filesystem::path(module_path.data()).parent_path() / L"ui-state.ini").u8string();',
  'mkAssetDir=std::filesystem::path(module_path.data()).parent_path();\n    g_ini_path=(mewkit::lab::uiFolder(mkAssetDir)/L"ui-state.ini").u8string();'),
 ('g_font_glyphs.AddText(kUiText);','g_font_glyphs.AddText(kUiText); g_font_glyphs.AddText("'+glyphs+'");'),
 ('roomcats::ReadFocusedRoom(image,g_open || force);','roomcats::ReadFocusedRoom(image,true,true);'),
 ('#include "list_ui.inl"', '#include "panel.inl"\n#include "night_panel.inl"\n'+view),
 ('g_move_feedback = move_result.message;','mk.result(move_result); g_move_feedback = move_result.message;'),
 ('g_move_feedback = action_result.message;','mkReceive(action_result); g_move_feedback = action_result.message;'),
 ('if (g_open) PollRoom(false);','if (mewkit::lab::needsHousePoll(g_open || controller.enabled() || mk.running || mkResume)) PollRoom(false);'),
 ('void PollRoom(bool force) {','void PollRoom(bool force) {\n    roomcats::SetLanguage(roomcats::Language::Chinese);'),
 ('down && g_mouse.PopupOpen() &&','down && (g_mouse.PopupOpen() || (g_open && ImGui::GetIO().WantTextInput)) &&'),
 ('message == WM_CHAR && g_mouse.PopupOpen()', 'message == WM_CHAR && (g_mouse.PopupOpen() || (g_open && ImGui::GetIO().WantTextInput))'),
 ('    HandleScreeningRequests();','''    const bool tracking=mewkit::lab::needsHousePoll(g_open || controller.enabled() || mk.running || mkResume);
            const bool probe=mkLabProbe();
            if(!probe)MKScan(tracking);
            if(tracking)mkResume=false;
            if (!probe && tracking && g_has_house) { MKObserve(); mkCycle(g_open); }
            else {
                if(controller.enabled() && !g_has_house) {
                    controller.stableSince=0;
                    if(!g_snapshot.in_house){
                        if(delivery.pending||(delivery.armed&&(!delivery.follow||delivery.generation!=mewkit::clean::menuGeneration)))
                            delivery.stop("已离开家园，停止投送");
                        if(executing==MKBatch::None)controller={};
                    }
                }
                MKReset();
            }
            mkAutoMorning(g_open);'''),
 ('if (!g_open && !g_was_open) {','if (!g_open && !g_was_open && !MKShowing() && !mewkit::lab::diagnostic()) {'),
 ('                ImGui::Render();','                MKToast();\n                ImGui::Render();')
]:
    if mod.count(old)!=1:raise RuntimeError(old)
    mod=mod.replace(old,new)
(host/'build/mod.cpp').write_text(mod,encoding='utf8')

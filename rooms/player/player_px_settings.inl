#include "player_version.hpp"
#ifdef MK_PX_LIVE
#include "player_px_picker.inl"
#endif
// The read-only preview and the player build share the observation panel.
void mkPxSettings(){
    using mewkit::px::Observation;
    auto& study=mkStudy;
    const auto& s=g_snapshot;
    const auto& r=study.record;
#ifdef MK_PX_LIVE
    ImGui::TextColored({.16f,.32f,.29f,1},"繁育目标    " MK_PLAYER_VERSION);
    ImGui::TextWrapped("一键布置使用 pureX 分房和留种，启用自动摆家具时由 pureF 规划。选猫出征采用 pureX 名单，缺员时借用亲本须单独确认。");
#else
    ImGui::TextColored({.16f,.32f,.29f,1},"繁育预览    " MK_PLAYER_VERSION);
    ImGui::TextWrapped("目标仅用于对照，实际布置和出征仍按原设置执行。");
#endif
    const bool current=s.valid&&s.in_house&&!s.suspended&&profileDb==s.cat_database&&
        study.owner==s.cat_database&&study.slot==slotName&&profileMenu==study.menu&&
        study.menu==mewkit::clean::menuGeneration.load()&&study.observedDay==s.game_day&&mkPrefsValid;
    auto status=current?study.status:Observation::Waiting;
    ImGui::BeginDisabled(mk.running||clickRun.mode||delivery.pending||mkRemains.id||mewkit::furniture::busy());
    if(mkDate.paused())ImGui::TextWrapped("日期记录暂停，确认当前进度后再继续。");
    else if(status==Observation::Damaged)ImGui::TextWrapped("繁育记录读取失败，已保留原文件。请检查后重新读档。");
    else if(status==Observation::WriteFailed)ImGui::TextWrapped("繁育记录保存失败，请检查目录权限后重新读档。");
    else if(status==Observation::Rewind){
        ImGui::TextWrapped("繁育记录已到第 %d 天。按当前猫群重建会清除原里程碑，保留目标。",r.day);
        if(ImGui::Button("按当前进度重建繁育记录"))study.restart();
    }else if(status==Observation::Waiting)ImGui::TextWrapped("等待家园资料稳定。");
    else{
        if(status==Observation::Temporary)ImGui::TextWrapped("存档身份待核实。当前仅展示猫群，无法保存繁育进度、执行一键布置或自动选猫。");
        else{
#ifdef MK_PX_LIVE
            mkTargetPicker();
#else
            if(ImGui::RadioButton("仅合格全 7",!r.twins))study.select(false);
            ImGui::SameLine();
            if(ImGui::RadioButton("合格全 7 + 双头",r.twins))study.select(true);
            if(r.twins)ImGui::TextWrapped("切回仅全 7 会清除双头观察记录。");
#endif
        }
        ImGui::TextWrapped("阶段    %s    当前合格低亲缘配对    %s",
            r.pair>=0?"已进入稳定期":r.first>=0?"寻找合格配对":"开荒",
            study.facts.current.established?"有":"无");
        if(status==Observation::Ready){
            if(r.first>=0)ImGui::Text("首次观察到合格全 7    第 %d 天",r.first);
            if(r.pair>=0)ImGui::Text("首次观察到合格配对    第 %d 天",r.pair);
            if(r.twins){
                ImGui::Text("家中双头    %d 只",study.facts.carriers);
                if(!study.facts.carriers)ImGui::TextWrapped("缺少双头供体，暂按仅全 7 规划。");
                if(r.seen>=0)ImGui::Text("首次观察到双头    第 %d 天",r.seen);
                if(r.inherited>=0)ImGui::Text("首次观察到双头传承    第 %d 天",r.inherited);
                else ImGui::TextWrapped("尚未观察到双头传承。");
            }
        }
    }
    ImGui::EndDisabled();
#ifdef MK_PX_LIVE
    if(current&&mkRecent.visible(slotName,s.cat_database,profileMenu)){
        ImGui::Spacing();
        ImGui::TextColored({.16f,.32f,.29f,1},"最近一次操作 · 第 %d 天",mkRecent.day);
        ImGui::TextWrapped("%s",mkRecent.text.c_str());
    }
#endif
    ImGui::Spacing();ImGui::Separator();ImGui::Spacing();
}

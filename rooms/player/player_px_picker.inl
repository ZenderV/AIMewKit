bool mkSaveTargets(const mewkit::px2::Goals& goals, bool explore) {
    if (!mkStudy.choose(g_snapshot, profiles, goals, explore)) return false;
    mkLastRooms = {};
    mkAvailability = {};
    controller.updated = controller.stableSince = 0;
    return true;
}

// The combo uses a body group as its ImGui ID. Both leg groups share catalog keys.
void mkTargetPicker() {
    using namespace mewkit;
    static const char* groups[] = {"毛色", "身体", "头部", "尾巴", "前腿",
                                   "后腿", "眼睛", "眉毛", "耳朵", "嘴巴"};
    const auto& s = g_snapshot;
    auto& h = mkStudy.record.history;
    auto& p = playerPanel;
    auto goals = p.setup ? p.goals : h.targets.goals;
    bool explore = p.setup ? p.explore : h.explore;
    auto found = px2::inventory(s, profiles);
    if (p.setup) {
        ImGui::Text("家中可选变异共 %d 项", int(found.size()));
        for (const auto& [part, ids] : found) {
            px2::Target t{part.first, part.second};
            ImGui::TextWrapped("%s · %s（%d 只）", groups[t.slot], MKTitle(t.key()).c_str(), int(ids.size()));
        }
    }
    int alive = 0, peak = 0, qualified = 0;
    for (auto t : goals) alive += found.count({t.slot, t.id});
    for (auto& c : s.cats)
        if (home(c.location_key)) {
            auto p = profiles.find(c.id);
            if (p == profiles.end() || !p->second.complete || p->second.dead) continue;
            const auto& v = p->second;
            int matches = 0;
            for (auto t : goals) matches += px2::completeSides(v, {t});
            peak = std::max(peak, matches);
            qualified += matches == int(goals.size()) && genetic7(c) == 7 && px2::acceptable(v) &&
                         c.details.inbreeding >= 0 && c.details.inbreeding <= .10;
        }
    ImGui::TextWrapped("%s    有来源 %d / %d    单猫最多命中 %d    符合遗传条件 %d",
                       p.setup ? "当前选择" : workflow::target(mkStudy).c_str(), alive, int(goals.size()), peak, qualified);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("符合遗传条件要求完整命中、健康全 7 和近交不超过 10%%，不代表已有配偶。");
    if (alive < int(goals.size())) ImGui::TextWrapped("缺失部位可改选，暂时没有替代时可选“不指定”，其余目标保留。");
    ImGui::Checkbox("持续探索新变异（满十后继续）", &explore);
    ImGui::TextWrapped("%s", !h.active ? "首次出现合格配对、至少四间房且总容量达到 36 后，开始组合繁育。此前保护选定来源，满配提示只看合格全 7。"
                             : explore ? "一键布置时按期检查进化家具。单侧可供种，成品要求两侧都符合。"
                                       : "保留当前目标。下次自动摆家具时收回可安全取回的探索家具。");
    for (int n = 0; n < 10; ++n) {
        ImGui::PushID(n);
        auto it = std::find_if(goals.begin(), goals.end(), [&](auto t) { return t.slot == n; });
        auto name = [&](px2::Target t) {
            auto p = found.find({n, t.id});
            return (t.slot == 2 && t.id == 759 ? std::string("双头 #759") : MKTitle(t.key())) +
                   (p == found.end() ? "  缺失" : "  " + std::to_string(p->second.size()) + " 只");
        };
        std::string text = it == goals.end() ? "未指定" : name(*it);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(groups[n]);
        ImGui::SameLine(5 * ImGui::GetFontSize());
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##goal", text.c_str())) {
            int pick = -1;
            if (ImGui::Selectable("不指定", it == goals.end())) pick = 0;
            for (const auto& [part, ids] : found)
                if (part.first == n) {
                    px2::Target t{n, part.second};
                    ImGui::PushID(t.id);
                    if (ImGui::Selectable(name(t).c_str(), it != goals.end() && *it == t)) pick = t.id;
                    if (ImGui::IsItemHovered() && catalog.count(t.key()))
                        ImGui::SetTooltip("%s", catalog.at(t.key()).effect.c_str());
                    ImGui::PopID();
                }
            if (pick == 0 && it != goals.end()) goals.erase(it);
            if (pick > 0) {
                if (it == goals.end())
                    goals.push_back({n, pick});
                else
                    *it = {n, pick};
            }
            ImGui::EndCombo();
        }
        ImGui::PopID();
    }
    if (!goals.empty() && ImGui::Button("清空指定变异")) {
        if (alive < int(goals.size())) ImGui::OpenPopup("清空全部目标");
        else goals.clear();
    }
    if (ImGui::BeginPopupModal("清空全部目标", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("有目标已无来源，清空后要等再次出现才能选回。");
        if (ImGui::Button("取消")) ImGui::CloseCurrentPopup();
        ImGui::SameLine();
        if (ImGui::Button("确认清空")) { goals.clear(); ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }
    if (p.setup) {
        p.goals = std::move(goals);
        p.explore = explore;
    } else if (goals != h.targets.goals || explore != h.explore) {
        mkSaveTargets(goals, explore);
    }
}

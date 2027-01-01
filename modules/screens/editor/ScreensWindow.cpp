// Vendored copy of module-screens 0.5.2; change it in that repo (tools\module.ps1 update), not here.
// The Screens window: which file each screen comes from, a copy of it to restyle, and the module's text beside the project's.
#include "mealkit/editor/ModuleDemo.h"

#include "mealkit/platform/Paths.h"

#include <map>

namespace {

struct ScreenFile {
    const char* name;
    const char* about;
};
constexpr ScreenFile kFiles[] = {{"title", "the first screen, press any key"},        {"menu", "name, solo, host, join, settings"},    {"join", "rooms on this network, an address"},
                                 {"lobby", "players, ready, one choice, chat"},       {"players", "block, report, remove"},  {"loading", "until everyone has loaded"},        {"pause", "Escape during a match"},
                                 {"results", "ranking, then back to the lobby"},      {"message", "why the connection ended"}};

using Lines = std::map<std::string, std::string>;
Lines readStrings(const std::string& path) { // "key = text"
    Lines out;
    std::string text;
    if (!mealkit::fileExists(path) || !mealkit::readTextFile(path, text)) return out;
    for (size_t start = 0; start < text.size();) {
        const size_t end = std::min(text.find('\n', start), text.size());
        const std::string line = text.substr(start, end - start);
        start = end + 1;
        const size_t sign = line.find(" = ");
        if (line.empty() || line[0] == '#' || line[0] == '@' || sign == std::string::npos) continue;
        out[line.substr(0, sign)] = line.substr(sign + 3);
    }
    return out;
}

} // namespace

MEALKIT_MODULE_WINDOW(screens_window, "screens", "Screens", "Which file each screen comes from, and your own copies to restyle") {
    using Demo = mealkit::editor::ModuleDemo;
    static double wait = 0.0;
    static bool mine[std::size(kFiles)] = {};
    static Lines module, project;
    static char search[64] = "";

    const std::string own = std::string(window.projectFolder) + "/assets", theirs = std::string(window.projectFolder) + "/modules/screens/assets";
    wait -= window.dt;
    if (wait <= 0.0) {
        wait = 1.0;
        for (size_t i = 0; i < std::size(kFiles); ++i) mine[i] = mealkit::fileExists(own + "/ui/" + kFiles[i].name + ".ui");
        module = readStrings(theirs + "/strings/en.txt");
        project = readStrings(own + "/strings/en.txt");
    }

    ImGui::SeparatorText("Screens");
    if (ImGui::BeginTable("##files", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("Screen");
        ImGui::TableSetupColumn("What it is", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("File");
        ImGui::TableSetupColumn("");
        ImGui::TableHeadersRow();
        for (size_t i = 0; i < std::size(kFiles); ++i) {
            const std::string file = std::string(kFiles[i].name) + ".ui";
            ImGui::PushID(kFiles[i].name);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(kFiles[i].name);
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", kFiles[i].about);
            ImGui::TableNextColumn();
            if (mine[i]) ImGui::Text("yours: assets/ui/%s", file.c_str());
            else ImGui::TextDisabled("the module's");
            ImGui::TableNextColumn();
            if (!mine[i] && Demo::button("Make my own copy")) {
                std::string text;
                if (mealkit::readTextFile(theirs + "/ui/" + file, text) && mealkit::createDirectories(own + "/ui") && !mealkit::fileExists(own + "/ui/" + file) &&
                    mealkit::writeTextFile(own + "/ui/" + file, text))
                    window.status = "Made assets/ui/" + file + ": the game uses it from now on";
                else window.status = "Couldn't copy " + file;
                wait = 0.0;
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::TextDisabled("Edit a copy in [Assets] > ui. Delete it and the module's screen is back.");

    ImGui::SeparatorText("Text (en)");
    mkkit::searchField("##search", "Search text", search, sizeof(search));
    if (ImGui::BeginTable("##text", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp, ImVec2(0.0f, 0.0f))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Key");
        ImGui::TableSetupColumn("The module's");
        ImGui::TableSetupColumn("Yours (the same key in assets/strings/en.txt)");
        ImGui::TableHeadersRow();
        for (const auto& [key, text] : module) {
            if (search[0] && key.find(search) == std::string::npos && text.find(search) == std::string::npos) continue;
            const auto found = project.find(key);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(key.c_str());
            ImGui::TableNextColumn();
            if (found == project.end()) ImGui::TextUnformatted(text.c_str());
            else ImGui::TextDisabled("%s", text.c_str());
            ImGui::TableNextColumn();
            if (found != project.end()) ImGui::TextUnformatted(found->second.c_str());
        }
        ImGui::EndTable();
    }
}

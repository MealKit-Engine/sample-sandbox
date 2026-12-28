// Vendored copy of module-quest 0.1.0; change it in that repo (tools\module.ps1 update), not here.
// Three quests with a camp to run: pick things up, light the beacon before the time is up.
#include "quest/sim/Quest.h"
#include "quest/view/QuestView.h"

#include "mealkit/editor/ModuleDemo.h"

namespace {

using mealkit::u32;
using namespace quest;

struct NoStrings {
    bool has(const std::string&) const { return false; }
    const std::string& get(const std::string& key) const { return key; }
};

mealkit::sim::Table<QuestRow> demoQuests(int logs, float beaconSeconds, bool inOrder) {
    mealkit::sim::Table<QuestRow> t;
    t.ids = {"gather_wood", "light_beacon", "mushrooms"};
    t.rows.resize(3);
    QuestRow& wood = t.rows[0];
    wood.title = "Gather firewood";
    wood.autoStart = true;
    wood.objective[0].text = "Pick up logs";
    wood.objective[0].count = static_cast<u32>(logs);
    wood.objective[1].text = "Find dry grass";
    wood.objective[1].count = 1;
    wood.objective[1].optional = true;
    QuestRow& beacon = t.rows[1];
    beacon.title = "Light the beacon";
    beacon.after = "gather_wood";
    beacon.autoStart = true;
    beacon.inOrder = inOrder;
    beacon.timeLimit = mealkit::Ticks::seconds(beaconSeconds);
    beacon.objective[0].text = "Climb the tower";
    beacon.objective[0].count = 1;
    beacon.objective[1].text = "Light the beacon";
    beacon.objective[1].count = 1;
    QuestRow& mushrooms = t.rows[2];
    mushrooms.title = "Mushrooms for the cook";
    mushrooms.objective[0].text = "Collect mushrooms";
    mushrooms.objective[0].count = 3;
    return t;
}

} // namespace

MEALKIT_MODULE_DEMO(quest_demo, "quest", "Finish three quests, one of them against the clock") {
    static mealkit::editor::ModuleDemo demo = mealkit::editor::ModuleDemo::atGameRate();
    static int logs = 5;
    static float beaconSeconds = 15.0f;
    static bool inOrder = true;
    static mealkit::sim::Table<QuestRow> table;
    static Book book;
    static Log log;

    const auto tell = [&](const Changes& changes) {
        for (const Change& c : changes) {
            const char* title = table[c.quest].title.c_str();
            switch (c.what) {
            case What::Unlocked: demo.event("%s: can be started", title); break;
            case What::Started: demo.event("%s: started", title); break;
            case What::Progress: demo.event("%s: %s, %u", title, table[c.quest].objective[c.objective].text.c_str(), log.quests[c.quest].progress[c.objective]); break;
            case What::ObjectiveDone: demo.event("%s: %s, done", title, table[c.quest].objective[c.objective].text.c_str()); break;
            case What::Completed: demo.event("%s: completed", title); break;
            case What::Failed: demo.event("%s: failed", title); break;
            }
        }
    };

    const u32 steps = demo.begin(window, "Quests with counted objectives. One can wait for another, start by itself and run out of time.");
    if (demo.restarted()) {
        table = demoQuests(logs, beaconSeconds, inOrder);
        std::vector<std::string> errors;
        compile(table, book, errors);
        tell(reset(log, book, demo.tick()));
    }
    for (u32 i = 0; i < steps; ++i) tell(quest::step(log, book, demo.nextTick()));

    demo.beginMain();
    for (u32 q = 0; q < book.count; ++q) {
        ImGui::PushID(static_cast<int>(q));
        demo.section(table[q].title.c_str());
        const Status now = status(log, q);
        static const char* const kWords[] = {"waits for the quest before it", "can be started", "active", "completed", "failed"};
        ImGui::TextDisabled("%s", kWords[static_cast<u32>(now)]);
        if (now == Status::Active && book.quest[q].timeLimit) {
            const u32 left = remaining(log, book, q, demo.tick());
            demo.bar(static_cast<float>(left) / static_cast<float>(book.quest[q].timeLimit), clockText(left, mealkit::reflect::tickRate()).c_str());
        }
        for (u32 o = 0; o < book.quest[q].objectiveCount; ++o) {
            const u32 have = log.quests[q].progress[o], need = book.quest[q].objective[o].count;
            char words[128];
            std::snprintf(words, sizeof(words), "%s%s  %u / %u", table[q].objective[o].text.c_str(), book.quest[q].objective[o].optional ? " (optional)" : "", have, need);
            demo.bar(static_cast<float>(have) / static_cast<float>(need), words);
        }
        ImGui::PopID();
    }
    demo.endMain();

    demo.beginSide();
    demo.section("Do something");
    const auto press = [&](const char* label, u32 q, u32 o) {
        if (demo.button(label, -FLT_MIN)) {
            const Changes changes = count(log, book, q, o, 1, demo.tick());
            if (!changes) demo.event("%s: doesn't count now", label);
            tell(changes);
        }
    };
    press("Pick up a log", 0, 0);
    press("Find dry grass", 0, 1);
    press("Climb the tower", 1, 0);
    press("Light the beacon", 1, 1);
    press("Pick a mushroom", 2, 0);
    if (demo.button("Drop a log", -FLT_MIN) && log.quests[0].progress[0] > 0) tell(setProgress(log, book, 0, 0, log.quests[0].progress[0] - 1, demo.tick()));
    if (demo.button("Take the mushroom quest", -FLT_MIN)) tell(start(log, book, 2, demo.tick()));
    if (demo.button("Try the beacon again", -FLT_MIN)) tell(start(log, book, 1, demo.tick()));
    demo.section("Settings (start over to use them)");
    ImGui::PushItemWidth(-FLT_MIN);
    ImGui::SliderInt("##logs", &logs, 1, 20, "%d logs");
    ImGui::SliderFloat("##time", &beaconSeconds, 0.0f, 60.0f, "%.0f s for the beacon (0: no limit)");
    ImGui::PopItemWidth();
    mkkit::checkbox("Objectives in order", &inOrder);
    demo.endSide();

    demo.lookFor({{"Pick up all the logs", "The quest is completed without the optional grass, and the beacon quest starts in the same tick."},
                  {"Light the beacon before climbing the tower", "In order: it doesn't count yet."},
                  {"Let the time run out, then try again", "The quest fails once; a new try begins from nothing with the whole time."},
                  {"Pick a mushroom before taking the quest", "Only active quests count."}});
    demo.events();
    demo.code("MEALKIT_FIELD(quest::Log, quests, {}, \"Quests\");                  // in WorldState: shared by everyone\n"
              "\n"
              "quest::compile(quests, book, errors);                             // at match start, then quest::reset(state.quests, book, tick)\n"
              "for (const quest::Change& c : quest::step(state.quests, book, tick)) onQuest(c);\n"
              "for (const quest::Change& c : quest::count(state.quests, book, kGatherWood, 0, 1, tick)) onQuest(c);");
}

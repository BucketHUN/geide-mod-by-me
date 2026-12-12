#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <array>
#include <string>

using namespace geode::prelude;

// ---- Ablakok: a két kattintás közti frame-távolság szerint ----
struct Window {
    const char* name;
    int lo, hi;
    ccColor3B color;
};

// fentről lefelé, mint a képen
static const std::array<Window, 7> WINDOWS = {{
    {"9-10:", 9, 10, {180, 120, 255}}, // lila
    {"7-8:",  7,  8, { 70, 150, 255}}, // kék
    {"5-6:",  5,  6, { 90, 255,  90}}, // zöld
    {"4:",    4,  4, {255, 255, 255}}, // fehér
    {"3:",    3,  3, {255, 235,  50}}, // sárga
    {"2:",    2,  2, {255, 140,  40}}, // narancs
    {"1:",    1,  1, {255,  60,  60}}, // piros
}};

struct State {
    std::array<int, 7> counts{};
    std::array<CCLabelBMFont*, 7> countLabels{};
    CCNode* root = nullptr;
    int frame = 0;
    int lastClick = -1;

    void clear() {
        counts.fill(0);
        frame = 0;
        lastClick = -1;
        refresh();
    }

    void refresh() {
        for (size_t i = 0; i < countLabels.size(); i++) {
            if (countLabels[i]) {
                countLabels[i]->setString(std::to_string(counts[i]).c_str());
            }
        }
    }
};

static State g;

// ---- Kattintás + frame számolás ----
class $modify(FWCBaseLayer, GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        if (!isHalfTick && typeinfo_cast<PlayLayer*>(this)) {
            g.frame++;
        }
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (!down || button != 1 || !g.root) return;
        if (!typeinfo_cast<PlayLayer*>(this)) return;

        if (g.lastClick >= 0) {
            int gap = g.frame - g.lastClick;
            for (size_t i = 0; i < WINDOWS.size(); i++) {
                if (gap >= WINDOWS[i].lo && gap <= WINDOWS[i].hi) {
                    g.counts[i]++;
                    g.refresh();
                    break;
                }
            }
        }
        g.lastClick = g.frame;
    }
};

// ---- Kijelző ----
class $modify(FWCPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        g = State{};
        float scale = static_cast<float>(Mod::get()->getSettingValue<double>("scale"));
        auto opacity = static_cast<GLubyte>(Mod::get()->getSettingValue<int64_t>("opacity"));
        std::string side = Mod::get()->getSettingValue<std::string>("side");

        auto root = CCNode::create();
        root->setID("frame-window-counter"_spr);
        root->setAnchorPoint({0.f, 0.5f});

        auto winSize = CCDirector::get()->getWinSize();
        float rowH = 32.f * scale;   // sorköz
        float colX = 175.f * scale;  // számok oszlopa

        for (size_t i = 0; i < WINDOWS.size(); i++) {
            float y = (WINDOWS.size() - 1 - i) * rowH;

            auto name = CCLabelBMFont::create(WINDOWS[i].name, "bigFont.fnt");
            name->setScale(scale);
            name->setColor(WINDOWS[i].color);
            name->setOpacity(opacity);
            name->setAnchorPoint({0.f, 0.5f});
            name->setPosition({0.f, y});
            root->addChild(name);

            auto cnt = CCLabelBMFont::create("0", "bigFont.fnt");
            cnt->setScale(scale);
            cnt->setColor({255, 255, 255});
            cnt->setOpacity(opacity);
            cnt->setAnchorPoint({0.f, 0.5f});
            cnt->setPosition({colX, y});
            root->addChild(cnt);
            g.countLabels[i] = cnt;
        }

        float totalWidth = colX + 45.f * scale;
        float x = (side == "Right") ? (winSize.width - totalWidth - 6.f) : 6.f;
        root->setPosition({x, winSize.height / 2.f});
        m_uiLayer->addChild(root, 100);
        g.root = root;
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (Mod::get()->getSettingValue<bool>("reset-on-death")) {
            g.clear();
        } else {
            g.lastClick = -1;
        }
    }

    void onQuit() {
        g.root = nullptr;
        g.countLabels.fill(nullptr);
        PlayLayer::onQuit();
    }
};

#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <array>
#include <cmath>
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

    // kattintás-jelzők a pálya alján (0 = bal / 1. játékos, 1 = jobb / 2. játékos)
    std::array<CCNode*, 2> slots{};
    std::array<CCDrawNode*, 2> rings{};
    std::array<CCLabelBMFont*, 2> gapLabels{};
    float ringRadius = 14.f;

    CCNode* root = nullptr;
    int frame = 0;
    std::array<int, 2> lastClick{{-1, -1}};

    void clear() {
        counts.fill(0);
        frame = 0;
        lastClick = {{-1, -1}};
        for (auto* s : slots) {
            if (s) s->setVisible(false);
        }
        refresh();
    }

    void refresh() {
        for (size_t i = 0; i < countLabels.size(); i++) {
            if (countLabels[i]) {
                countLabels[i]->setString(std::to_string(counts[i]).c_str());
            }
        }
    }

    void showMarker(int side, const Window& w, int gap) {
        if (!slots[side] || !rings[side] || !gapLabels[side]) return;

        constexpr int SEG = 32;
        CCPoint pts[SEG];
        for (int i = 0; i < SEG; i++) {
            float a = static_cast<float>(i) * 2.f * 3.14159265f / SEG;
            pts[i] = ccp(std::cos(a) * ringRadius, std::sin(a) * ringRadius);
        }
        ccColor4F border = ccc4f(w.color.r / 255.f, w.color.g / 255.f, w.color.b / 255.f, 1.f);
        ccColor4F fill = ccc4f(0.f, 0.f, 0.f, 0.f);

        rings[side]->clear();
        rings[side]->drawPolygon(pts, SEG, fill, 1.5f, border);

        gapLabels[side]->setString(std::to_string(gap).c_str());
        gapLabels[side]->setColor(w.color);

        slots[side]->stopAllActions();
        slots[side]->setVisible(true);
        slots[side]->runAction(CCSequence::create(
            CCDelayTime::create(0.6f),
            CCHide::create(),
            nullptr
        ));
    }
};

static State g;

// ---- Kattintás + frame számolás ----
class $modify(FWCBaseLayer, GJBaseGameLayer) {
    // Megjelenített (renderelt) frame-ek számolása, nem fizikai lépéseké.
    void update(float dt) {
        if (typeinfo_cast<PlayLayer*>(this)) {
            g.frame++;
        }
        GJBaseGameLayer::update(dt);
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (!down || button != 1 || !g.root) return;
        if (!typeinfo_cast<PlayLayer*>(this)) return;

        int side = isPlayer1 ? 0 : 1;

        if (g.lastClick[side] >= 0) {
            int gap = g.frame - g.lastClick[side];
            for (size_t i = 0; i < WINDOWS.size(); i++) {
                if (gap >= WINDOWS[i].lo && gap <= WINDOWS[i].hi) {
                    g.counts[i]++;
                    g.refresh();

                    if (Mod::get()->getSettingValue<bool>("markers")) {
                        g.showMarker(side, WINDOWS[i], gap);
                    }
                    if (Mod::get()->getSettingValue<bool>("sound")) {
                        FMODAudioEngine::sharedEngine()->playEffect("counter003.ogg");
                    }
                    break;
                }
            }
        }
        g.lastClick[side] = g.frame;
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

        // kattintás-jelzők: kör + szám a pálya alsó sarkaiban
        float u = scale / 0.4f;
        g.ringRadius = 14.f * u;
        for (int s = 0; s < 2; s++) {
            auto slot = CCNode::create();
            float sx = (s == 0) ? (30.f * u) : (winSize.width - 30.f * u);
            slot->setPosition({sx, 30.f * u});
            slot->setVisible(false);

            auto ring = CCDrawNode::create();
            slot->addChild(ring);

            auto lbl = CCLabelBMFont::create("1", "bigFont.fnt");
            lbl->setScale(scale);
            lbl->setPosition({0.f, g.ringRadius + 12.f * u});
            slot->addChild(lbl);

            m_uiLayer->addChild(slot, 100);
            g.slots[s] = slot;
            g.rings[s] = ring;
            g.gapLabels[s] = lbl;
        }
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (Mod::get()->getSettingValue<bool>("reset-on-death")) {
            g.clear();
        } else {
            g.lastClick = {{-1, -1}};
        }
    }

    void onQuit() {
        g.root = nullptr;
        g.countLabels.fill(nullptr);
        g.slots.fill(nullptr);
        g.rings.fill(nullptr);
        g.gapLabels.fill(nullptr);
        PlayLayer::onQuit();
    }
};

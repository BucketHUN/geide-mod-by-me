#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <array>
#include <chrono>
#include <cmath>
#include <string>

using namespace geode::prelude;

// ---- Ablakok: a két kattintás közti távolság frame-ekben ----
struct Window {
    const char* name;
    double lo, hi; // lo <= gap < hi
    ccColor3B color;
};

// fentről lefelé, mint a képen
static const std::array<Window, 9> WINDOWS = {{
    {"10+:",  10.0, 1e9, {255, 255, 255}}, // fehér
    {"8-10:",  8.0, 10.0, {180, 120, 255}}, // lila
    {"6-8:",   6.0,  8.0, { 70, 150, 255}}, // kék
    {"5-6:",   5.0,  6.0, { 90, 255,  90}}, // zöld
    {"4-5:",   4.0,  5.0, {170, 255, 120}}, // világoszöld
    {"3-4:",   3.0,  4.0, {255, 235,  50}}, // sárga
    {"2-3:",   2.0,  3.0, {255, 170,  40}}, // narancs
    {"1-2:",   1.0,  2.0, {255, 110,  40}}, // sötétnarancs
    {"0-1:",   0.0,  1.0, {255,  60,  60}}, // piros
}};

static double nowSec() {
    return std::chrono::duration<double>(
        std::chrono::steady_clock::now().time_since_epoch()
    ).count();
}

struct State {
    std::array<int, 9> counts{};
    std::array<CCLabelBMFont*, 9> countLabels{};

    CCNode* root = nullptr;        // a lista a képernyőn
    CCNode* markerLayer = nullptr; // a körök a pályán
    double lastClick = -1.0;       // utolsó kattintás ideje (mp), -1 = nincs

    void clear() {
        counts.fill(0);
        lastClick = -1.0;
        if (markerLayer) markerLayer->removeAllChildren();
        refresh();
    }

    void refresh() {
        for (size_t i = 0; i < countLabels.size(); i++) {
            if (countLabels[i]) {
                countLabels[i]->setString(std::to_string(counts[i]).c_str());
            }
        }
    }

    // kör + szám a pályán, a kattintás helyén
    void addMarker(CCPoint pos, const Window& w, double gap) {
        if (!markerLayer) return;

        auto node = CCNode::create();
        node->setPosition(pos);

        constexpr int SEG = 32;
        constexpr float R = 11.f;
        CCPoint pts[SEG];
        for (int i = 0; i < SEG; i++) {
            float a = static_cast<float>(i) * 2.f * 3.14159265f / SEG;
            pts[i] = ccp(std::cos(a) * R, std::sin(a) * R);
        }
        auto ring = CCDrawNode::create();
        ring->drawPolygon(
            pts, SEG,
            ccc4f(0.f, 0.f, 0.f, 0.f), 1.5f,
            ccc4f(w.color.r / 255.f, w.color.g / 255.f, w.color.b / 255.f, 1.f)
        );
        node->addChild(ring);

        std::string text = (gap >= 10.0)
            ? std::to_string(static_cast<int>(std::lround(gap)))
            : fmt::format("{:.2f}", gap);
        auto lbl = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        lbl->setScale(0.35f);
        lbl->setColor(w.color);
        lbl->setPosition({0.f, R + 11.f});
        node->addChild(lbl);

        markerLayer->addChild(node);

        // ne gyűljön fel végtelen sok kör
        while (markerLayer->getChildrenCount() > 80) {
            auto first = static_cast<CCNode*>(markerLayer->getChildren()->objectAtIndex(0));
            markerLayer->removeChild(first);
        }
    }
};

static State g;

// ---- Kattintás figyelése ----
class $modify(FWCPlayer, PlayerObject) {
    bool pushButton(PlayerButton button) {
        bool ret = PlayerObject::pushButton(button);

        if (button != PlayerButton::Jump || !g.root) return ret;
        auto pl = PlayLayer::get();
        if (!pl || this != pl->m_player1) return ret;

        double now = nowSec();
        if (g.lastClick >= 0.0) {
            double fps = static_cast<double>(Mod::get()->getSettingValue<int64_t>("fps"));
            double gap = (now - g.lastClick) * fps;

            for (size_t i = 0; i < WINDOWS.size(); i++) {
                if (gap >= WINDOWS[i].lo && gap < WINDOWS[i].hi) {
                    g.counts[i]++;
                    g.refresh();

                    if (Mod::get()->getSettingValue<bool>("markers") && pl->m_objectLayer) {
                        CCPoint p = this->getPosition();
                        if (auto par = this->getParent()) {
                            p = pl->m_objectLayer->convertToNodeSpace(
                                par->convertToWorldSpace(this->getPosition())
                            );
                        }
                        g.addMarker(p, WINDOWS[i], gap);
                    }
                    // csak a gyors kattintásoknál (10 frame alatt) szól a hang
                    if (gap < 10.0 && Mod::get()->getSettingValue<bool>("sound")) {
                        FMODAudioEngine::sharedEngine()->playEffect("counter003.ogg");
                    }
                    break;
                }
            }
        }
        g.lastClick = now;
        return ret;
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

        auto winSize = CCDirector::get()->getWinSize();
        float rowH = 60.f * scale;   // sorköz
        float colX = 150.f * scale;  // számok oszlopa

        for (size_t i = 0; i < WINDOWS.size(); i++) {
            float y = -static_cast<float>(i) * rowH; // fentről lefelé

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

        float totalWidth = colX + 60.f * scale;
        float x = (side == "Right") ? (winSize.width - totalWidth - 6.f) : 6.f;
        root->setPosition({x, winSize.height - 22.f});
        m_uiLayer->addChild(root, 100);
        g.root = root;

        // a körök a pályán (a világ koordinátáiban mozognak a pályával)
        if (m_objectLayer) {
            auto layer = CCNode::create();
            m_objectLayer->addChild(layer, 1000);
            g.markerLayer = layer;
        }
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (Mod::get()->getSettingValue<bool>("reset-on-death")) {
            g.clear();
        } else {
            g.lastClick = -1.0;
        }
    }

    void onQuit() {
        g.root = nullptr;
        g.markerLayer = nullptr;
        g.countLabels.fill(nullptr);
        PlayLayer::onQuit();
    }
};

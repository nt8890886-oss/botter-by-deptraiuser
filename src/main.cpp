#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;

// Nút giữ riêng: nuốt chạm trên nút để nhân vật không nhảy theo.
class HoldButton : public CCLayer {
    CCSprite* m_sprite = nullptr;
    bool m_held = false;
    bool m_repeating = false;
    float m_heldTime = 0.f;
    unsigned int m_lastStep = 0;
    bool m_hasLastStep = false;
    // Đếm để đối chiếu trong log
    int m_steps = 0;
    int m_placed = 0;
    unsigned int m_countBefore = 0;

    static bool canPlace() {
        auto pl = PlayLayer::get();
        return pl && pl->m_isPracticeMode && !pl->m_isPaused
            && !pl->m_hasCompletedLevel
            && pl->m_player1 && !pl->m_player1->m_isDead
            && !(pl->m_player2 && pl->m_player2->m_isDead);
    }

    // Tối đa một checkpoint cho mỗi physics step
    void placeOnce() {
        if (!canPlace()) return;
        auto pl = PlayLayer::get();
        unsigned int current = pl->m_gameState.m_currentProgress;
        if (m_hasLastStep && current == m_lastStep) return;
        m_hasLastStep = true;
        m_lastStep = current;
        ++m_steps;
        if (pl->markCheckpoint()) ++m_placed;
    }

    bool init() override {
        if (!CCLayer::init()) return false;
        m_sprite = CCSprite::createWithSpriteFrameName("GJ_checkpointBtn_001.png");
        if (!m_sprite) return false;
        auto size = CCDirector::get()->getWinSize();
        m_sprite->setPosition({ size.width - 45.f, size.height / 2 });
        m_sprite->setOpacity(160);
        this->addChild(m_sprite);

        this->setTouchMode(kCCTouchesOneByOne);
        this->setTouchPriority(-500);
        this->setTouchEnabled(true);
        return true;
    }

public:
    static HoldButton* create() {
        auto ret = new HoldButton();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    static inline HoldButton* s_current = nullptr;

    void onEnter() override {
        CCLayer::onEnter();
        s_current = this;
    }

    void onPhysicsStep() {
        if (m_held && m_repeating) this->placeOnce();
    }

    void stop() {
        auto pl = PlayLayer::get();
        if (m_repeating && pl && pl->m_checkpointArray) {
            log::info("steps={}, placed={}, list change={}", m_steps, m_placed,
                static_cast<int>(pl->m_checkpointArray->count()) - static_cast<int>(m_countBefore));
        }
        m_hasLastStep = false;
        m_steps = 0;
        m_placed = 0;
        m_held = false;
        m_repeating = false;
        m_heldTime = 0.f;
        if (m_sprite) m_sprite->setScale(1.f);
    }

    // Mỗi frame vẽ: chỉ đo thời gian giữ và ẩn/hiện nút
    void step(float dt) {
        auto pl = PlayLayer::get();
        this->setVisible(pl && pl->m_isPracticeMode);
        if (!m_held) return;
        if (!canPlace()) return this->stop();
        m_heldTime += dt;
        if (!m_repeating && m_heldTime >= 0.25f) {
            m_repeating = true;
            m_countBefore = pl->m_checkpointArray ? pl->m_checkpointArray->count() : 0;
        }
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (m_held || !this->isVisible() || !canPlace()) return false;
        auto point = this->convertTouchToNodeSpace(touch);
        if (!m_sprite->boundingBox().containsPoint(point)) return false;
        m_held = true;
        m_sprite->setScale(1.2f);
        return true;
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        // Nhấn một lần = một checkpoint
        if (m_held && !m_repeating) this->placeOnce();
        this->stop();
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override {
        this->stop();
    }

    void onExit() override {
        this->stop();
        if (s_current == this) s_current = nullptr;
        CCLayer::onExit();
    }
};

class $modify(GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        auto button = HoldButton::s_current;
        if (button && static_cast<GJBaseGameLayer*>(PlayLayer::get()) == this) {
            button->onPhysicsStep();
        }
    }
};

class $modify(HoldPlayLayer, PlayLayer) {
    struct Fields {
        HoldButton* m_button = nullptr;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        if (m_uiLayer) {
            if (auto button = HoldButton::create()) {
                button->setID("hold-button"_spr);
                button->setVisible(false);
                m_uiLayer->addChild(button, 100);
                m_fields->m_button = button;
            }
        }
        return true;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (m_fields->m_button) m_fields->m_button->step(dt);
    }

    void stopHold() {
        if (m_fields->m_button) m_fields->m_button->stop();
    }

    void resetLevel() {
        this->stopHold();
        PlayLayer::resetLevel();
    }

    void onQuit() {
        this->stopHold();
        PlayLayer::onQuit();
    }
};

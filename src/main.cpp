#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

// Nút giữ riêng: nuốt chạm trên nút để nhân vật không nhảy theo.
class HoldButton : public CCLayer {
    CCSprite* m_sprite = nullptr;
    bool m_held = false;
    bool m_repeating = false;
    float m_heldTime = 0.f;
    unsigned int m_lastFrame = 0;

    static bool canPlace() {
        auto pl = PlayLayer::get();
        return pl && pl->m_isPracticeMode && !pl->m_isPaused
            && !pl->m_hasCompletedLevel
            && pl->m_player1 && !pl->m_player1->m_isDead
            && !(pl->m_player2 && pl->m_player2->m_isDead);
    }

    void placeOnce() {
        auto frame = CCDirector::get()->getTotalFrames();
        if (frame == m_lastFrame || !canPlace()) return;
        m_lastFrame = frame;
        PlayLayer::get()->markCheckpoint();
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

    void stop() {
        m_held = false;
        m_repeating = false;
        m_heldTime = 0.f;
        if (m_sprite) m_sprite->setScale(1.f);
    }

    // Gọi một lần mỗi frame từ PlayLayer::postUpdate
    void step(float dt) {
        auto pl = PlayLayer::get();
        this->setVisible(pl && pl->m_isPracticeMode);
        if (!m_held) return;
        if (!canPlace()) return this->stop();
        m_heldTime += dt;
        if (m_heldTime >= 0.25f) m_repeating = true;
        if (m_repeating) this->placeOnce();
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
        CCLayer::onExit();
    }
};

class $modify(HoldPlayLayer, PlayLayer) {
    struct Fields {
        HoldButton* m_button = nullptr;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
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

#include "float-button.hpp"

#include <algorithm>
#include <modules/config/config.hpp>
#include <modules/utils/SingletonCache.hpp>

#include <Geode/Geode.hpp>
#include <Geode/modify/CCScene.hpp>

using namespace cocos2d;

namespace eclipse::gui {

    FloatingButton* FloatingButton::get() {
        static FloatingButton* instance = create();
        return instance;
    }

    void FloatingButton::setCallback(Function<void()>&& callback) {
        m_callback = std::move(callback);
    }

    void FloatingButton::setScale(float scale) {
#ifdef GEODE_IS_ANDROID
        scale = std::clamp(scale, 0.04f, 0.12f);
#endif
        m_baseScale = scale;

        if (m_sprite)
            m_sprite->setScale(scale);
    }

    void FloatingButton::reloadSprite() {
        this->removeChild(m_sprite, true);
        m_sprite = createSprite();
        this->addChild(m_sprite);
    }

    void FloatingButton::beginUnload() {
        m_reloading = this;
    }

    void FloatingButton::finishReload() {
        if (!this->getParent()) {
            geode::OverlayManager::get()->addChild(this);
            this->reloadSprite();
            this->scheduleUpdate();
        }

        m_reloading = nullptr;
    }

    bool FloatingButton::getOverlayInfo(
        CCPoint& center,
        float& radius,
        CCSprite*& sprite
    ) {
        if (!m_sprite || !this->isVisible() || shouldHide())
            return false;

        center = this->convertToWorldSpace(m_sprite->getPosition());
        radius = getRadius();
        sprite = m_sprite;
        return true;
    }

    bool FloatingButton::containsTouch(CCPoint const& worldPos) {
        if (!m_sprite || !this->isVisible() || shouldHide())
            return false;

        auto touchPos = this->convertToNodeSpace(worldPos);
        return ccpDistance(touchPos, m_sprite->getPosition()) <= getRadius();
    }

    FloatingButton* FloatingButton::create() {
        auto ret = new FloatingButton();

        if (ret->init()) {
            ret->autorelease();
            return ret;
        }

        delete ret;
        return nullptr;
    }

    cocos2d::CCSprite* FloatingButton::createSprite() const {
        auto spr = CCSprite::create("logo.png"_spr);

        if (!spr)
            return nullptr;

        float scale = config::get<float>("float-btn.scale", 0.10f);

#ifdef GEODE_IS_ANDROID
        scale = std::clamp(scale, 0.04f, 0.12f);
#endif

        spr->setScale(scale);
        spr->setOpacity(m_minOpacity * 255);

        spr->setPosition({
            config::get<float>("float-btn.x", 480.f),
            config::get<float>("float-btn.y", 200.f)
        });

        spr->setID("main-sprite");
        return spr;
    }

    bool FloatingButton::init() {
        if (!CCMenu::init())
            return false;

        m_baseScale = config::get<double>("float-btn.scale", 0.10f);

#ifdef GEODE_IS_ANDROID
        m_baseScale = std::clamp(m_baseScale, 0.04f, 0.12f);
#endif

        m_maxOpacity = config::get<double>("float-btn.max-opacity", 1.f);
        m_minOpacity = config::get<double>("float-btn.min-opacity", 0.5f);
        m_showInLevel = config::get<bool>("float-btn.show-in-level", true);
        m_showInEditor = config::get<bool>("float-btn.show-in-editor", true);

        config::addDelegate("float-btn.max-opacity", [this] {
            m_maxOpacity = config::get<double>("float-btn.max-opacity", 1.f);
        });

        config::addDelegate("float-btn.min-opacity", [this] {
            m_minOpacity = config::get<double>("float-btn.min-opacity", 0.5f);
        });

        config::addDelegate("float-btn.show-in-level", [this] {
            m_showInLevel = config::get<bool>("float-btn.show-in-level", true);
        });

        config::addDelegate("float-btn.show-in-editor", [this] {
            m_showInEditor = config::get<bool>("float-btn.show-in-editor", true);
        });

        config::addDelegate("float-btn.scale", [this] {
            this->setScale(config::get<double>("float-btn.scale", 0.10f));
        });

        this->setZOrder(256);
        this->setPosition({0, 0});
        this->setID("floating-button"_spr);
        this->scheduleUpdate();

        m_sprite = createSprite();

        if (m_sprite)
            this->addChild(m_sprite);

        return true;
    }

    void FloatingButton::update(float) {
        this->setVisible(!shouldHide());

        if (!m_sprite)
            return;

        auto dt = utils::get<CCDirector>()->getActualDeltaTime();

        if (m_haveReleased) {
            m_postClickTimer -= dt;

            if (m_postClickTimer <= 0) {
                m_postClickTimer = 0;
                m_haveReleased = false;
                this->fadeOut();
            }
        }

        auto currentPos = m_sprite->getPosition();
        auto radius = getRadius();
        auto winSize = utils::get<CCDirector>()->getWinSize();

        auto clampedPos = currentPos;

        clampedPos.x = std::clamp(
            currentPos.x, radius, winSize.width - radius
        );

        clampedPos.y = std::clamp(
            currentPos.y, radius, winSize.height - radius
        );

        if (currentPos.x != clampedPos.x || currentPos.y != clampedPos.y) {
            m_sprite->setPosition(clampedPos);
            config::set<float>("float-btn.x", clampedPos.x);
            config::set<float>("float-btn.y", clampedPos.y);
            currentPos = clampedPos;
        }

        if (!m_shouldMove)
            return;

        if (ccpDistance(currentPos, m_holdPosition) < SNAP_MARGIN * 10.f)
            dt *= 2.f;

        auto newPoint = ccpLerp(
            currentPos,
            m_holdPosition,
            MOVE_SPEED * dt
        );

        if (ccpDistance(newPoint, m_holdPosition) < SNAP_MARGIN) {
            newPoint = m_holdPosition;
            m_shouldMove = false;
        }

        newPoint.x = std::clamp(
            newPoint.x, radius, winSize.width - radius
        );

        newPoint.y = std::clamp(
            newPoint.y, radius, winSize.height - radius
        );

        m_sprite->setPosition(newPoint);

        config::set<float>("float-btn.x", newPoint.x);
        config::set<float>("float-btn.y", newPoint.y);
    }

    bool FloatingButton::shouldHide() const {
        if (auto pl = utils::get<PlayLayer>(); !m_showInLevel && pl)
            return !pl->m_isPaused && !pl->m_hasCompletedLevel;

        if (auto le = utils::get<LevelEditorLayer>(); !m_showInEditor && le)
            return !le->m_editorUI->m_isPaused;

        return false;
    }

    float FloatingButton::getRadius() const {
        if (!m_sprite)
            return 0.f;

        return m_sprite->getScaledContentSize().width / 2.f;
    }

    void FloatingButton::fadeIn() const {
        if (!m_sprite)
            return;

        m_sprite->stopActionByTag(2);

        auto action = CCFadeTo::create(
            0.2f, m_maxOpacity * 255
        );

        action->setTag(2);
        m_sprite->runAction(action);
    }

    void FloatingButton::fadeOut() const {
        if (!m_sprite)
            return;

        m_sprite->stopActionByTag(2);

        auto action = CCSequence::create(
            CCDelayTime::create(1.f),
            CCFadeTo::create(0.2f, m_minOpacity * 255),
            nullptr
        );

        action->setTag(2);
        m_sprite->runAction(action);
    }

    void FloatingButton::scaleDown() {
        if (!m_sprite)
            return;

        m_sprite->stopActionByTag(1);

        auto action = CCScaleTo::create(
            0.1f, m_baseScale * PRESS_SCALE
        );

        action->setTag(1);
        m_sprite->runAction(action);
    }

    void FloatingButton::scaleUp() {
        if (!m_sprite)
            return;

        m_sprite->stopActionByTag(1);

        auto action = CCEaseBackOut::create(
            CCScaleTo::create(0.15f, m_baseScale)
        );

        action->setTag(1);
        m_sprite->runAction(action);
    }

    bool FloatingButton::ccTouchBegan(
        CCTouch* touch,
        CCEvent* event
    ) {
        if (shouldHide() || !m_sprite)
            return false;

        auto touchPos = this->convertToNodeSpace(
            touch->getLocation()
        );

        auto spritePos = m_sprite->getPosition();

        if (ccpDistance(touchPos, spritePos) > getRadius())
            return false;

        m_haveMoved = false;
        m_haveReleased = false;
        m_shouldMove = false;
        m_holdPosition = touchPos;
        // remember where on the button the finger grabbed it, so the button
        // follows the finger without jumping
        m_grabOffset = spritePos - touchPos;

        this->fadeIn();
        this->scaleDown();

        return true;
    }

    void FloatingButton::ccTouchEnded(
        CCTouch* touch,
        CCEvent* event
    ) {
        this->scaleUp();

        if (m_haveMoved) {
            this->fadeOut();
            return;
        }

        m_haveReleased = true;
        m_postClickTimer = 1.f;

        if (m_callback)
            m_callback();
        else
            geode::log::warn("FloatingButton callback unspecified!");
    }

    void FloatingButton::ccTouchMoved(
        CCTouch* touch,
        CCEvent* event
    ) {
        if (!m_sprite)
            return;

        auto touchPos = this->convertToNodeSpace(
            touch->getLocation()
        );

        // small finger jitter shouldn't count as a drag
        if (!m_haveMoved &&
            ccpDistance(touchPos, m_holdPosition) < MIN_MOVE_DISTANCE)
            return;

        m_haveMoved = true;
        m_shouldMove = false;

        // follow the finger directly (no lag), keeping the grab offset
        auto radius = getRadius();
        auto winSize = utils::get<CCDirector>()->getWinSize();
        auto newPos = touchPos + m_grabOffset;

        newPos.x = std::clamp(newPos.x, radius, winSize.width - radius);
        newPos.y = std::clamp(newPos.y, radius, winSize.height - radius);

        m_sprite->setPosition(newPos);
        config::set<float>("float-btn.x", newPos.x);
        config::set<float>("float-btn.y", newPos.y);
    }

    void FloatingButton::registerWithTouchDispatcher() {
        utils::get<CCTouchDispatcher>()->addTargetedDelegate(
            this, -1000, true
        );
    }

    FloatingButton::~FloatingButton() = default;

}

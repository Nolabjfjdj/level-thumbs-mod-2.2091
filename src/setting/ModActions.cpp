#include <utility>
#include <charconv>
#include <Geode/utils/file.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/ui/Layout.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/cocos.hpp>
#include "../managers/ThumbnailManager.hpp"

using namespace geode::prelude;

class CreatedLevelPickerPopup : public Popup {
protected:
    std::function<void(GJGameLevel*)> m_onSelect;

    bool init(std::function<void(GJGameLevel*)> onSelect) {
        if (!Popup::init(320.f, 260.f)) return false;
        m_onSelect = std::move(onSelect);
        this->setTitle("Choose Created Level");

        auto levels = LocalLevelManager::sharedState()->m_localLevels;
        if (!levels || levels->count() == 0) {
            auto emptyLabel = CCLabelBMFont::create("No created levels found", "bigFont.fnt");
            emptyLabel->setScale(0.45f);
            this->addChildAtPosition(emptyLabel, Anchor::Center);
            return true;
        }

        auto scroll = ScrollLayer::create({280.f, 190.f});
        scroll->m_contentLayer->setLayout(
            ColumnLayout::create()
                ->setGap(5.f)
                ->setAxisReverse(true)
                ->setAutoGrowAxis(scroll->getContentHeight())
        );

        for (unsigned int index = 0; index < levels->count(); index++) {
            auto level = typeinfo_cast<GJGameLevel*>(levels->objectAtIndex(index));
            if (!level) continue;

            auto title = level->m_levelName.empty() ? "Untitled level" : std::string(level->m_levelName.c_str());
            auto rowButton = CCMenuItemExt::createSpriteExtra(
                ButtonSprite::create(title.c_str(), 220, 0, 0.6f, true),
                [this, level](auto) {
                    if (m_onSelect) m_onSelect(level);
                    this->onClose(nullptr);
                }
            );
            scroll->m_contentLayer->addChild(rowButton);
        }

        scroll->m_contentLayer->updateLayout();
        this->addChildAtPosition(scroll, Anchor::Center, {0.f, -8.f});
        return true;
    }

public:
    static CreatedLevelPickerPopup* create(std::function<void(GJGameLevel*)> onSelect) {
        auto ret = new CreatedLevelPickerPopup();
        if (ret->init(std::move(onSelect))) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class ModActionSetting : public SettingV3 {
public:
    std::string m_action;

    static Result<std::shared_ptr<SettingV3>> parse(
        std::string const& key,
        std::string const& modID,
        matjson::Value const& json
    ) {
        auto res = std::make_shared<ModActionSetting>();
        auto root = checkJson(json, "ModActionSetting");
        res->init(key, modID, root);
        res->parseNameAndDescription(root);
        res->parseEnableIf(root);
        root.has("action").into(res->m_action);
        root.checkUnknownKeys();
        return root.ok(std::static_pointer_cast<SettingV3>(res));
    }

    bool load(matjson::Value const&) override { return true; }
    bool save(matjson::Value&) const override { return true; }
    bool isDefaultValue() const override { return true; }
    void reset() override {}
    SettingNodeV3* createNode(float width) override;
};

class ModActionSettingNode : public SettingNodeV3 {
protected:
    TextInput* m_levelIDInput = nullptr;
    CCMenuItemSpriteExtra* m_actionButton = nullptr;
    TaskHolder<file::PickResult> m_filePicker;

    bool init(std::shared_ptr<ModActionSetting> setting, float width) {
        if (!SettingNodeV3::init(setting, width))
            return false;

        auto menu = this->getButtonMenu();
        auto action = setting->m_action;

        if (action == "add-level") {
            m_levelIDInput = TextInput::create(105, "Level ID", "bigFont.fnt");
            m_levelIDInput->setFilter("0123456789");
            m_actionButton = CCMenuItemSpriteExtra::create(
                ButtonSprite::create("Add Level"),
                this,
                menu_selector(ModActionSettingNode::onAddLevel)
            );
            menu->addChild(m_levelIDInput);
            menu->addChild(m_actionButton);
            auto layout = RowLayout::create();
            layout->setGap(8.f);
            menu->setContentWidth(width * 0.85f);
            menu->setLayout(layout);
            menu->updateLayout();
        } else {
            if (action == "my-levels") {
                m_actionButton = CCMenuItemSpriteExtra::create(
                    ButtonSprite::create("My Levels"),
                    this,
                    menu_selector(ModActionSettingNode::onChooseCreatedLevel)
                );
            } else if (action == "clear-cache") {
                m_actionButton = CCMenuItemSpriteExtra::create(
                    ButtonSprite::create("Clear Cache"),
                    this,
                    menu_selector(ModActionSettingNode::onClearCache)
                );
            } else if (action == "logout" && Mod::get()->getSaveContainer().contains("token")) {
                m_actionButton = CCMenuItemSpriteExtra::create(
                    ButtonSprite::create("Log Out"),
                    this,
                    menu_selector(ModActionSettingNode::onLogout)
                );
            }

            if (m_actionButton) {
                menu->addChildAtPosition(m_actionButton, Anchor::Center);
                menu->setContentWidth(100.f);
                menu->updateLayout();
            }
        }

        this->getNameLabel()->setVisible(false);
        this->getDescriptionButton()->setVisible(false);
        this->updateState(nullptr);
        return true;
    }

    void onAddLevel(CCObject*) {
        auto levelText = m_levelIDInput->getString();
        int32_t levelID = 0;
        auto [end, error] = std::from_chars(levelText.data(), levelText.data() + levelText.size(), levelID);
        if (levelText.empty() || error != std::errc{} || end != levelText.data() + levelText.size() || levelID <= 0) {
            FLAlertLayer::create("Invalid Level ID", "Enter a valid positive Level ID first.", "OK")->show();
            return;
        }
        this->pickImageForLevel(levelID);
        m_levelIDInput->setString("");
    }

    void onChooseCreatedLevel(CCObject*) {
        auto popup = CreatedLevelPickerPopup::create([this](GJGameLevel* level) {
            if (!level) return;
            this->pickImageForLevel(ThumbnailManager::getThumbnailID(level));
        });
        if (popup) popup->show();
    }

    void onClearCache(CCObject*) {
        ThumbnailManager::get().purgeCaches();
        Notification::create("Cache Cleared", NotificationIcon::Success)->show();
    }

    void onLogout(CCObject* sender) {
        Mod::get()->getSaveContainer().erase("token");
        static_cast<CCNode*>(sender)->removeFromParent();
        this->getButtonMenu()->updateLayout();
        Notification::create("Logged Out", NotificationIcon::Success)->show();
    }

    void pickImageForLevel(int32_t levelID) {
        file::FilePickOptions options;
        options.filters.push_back({"Images", {"*.png", "*.jpg", "*.jpeg", "*.webp"}});

        m_filePicker.spawn(
            file::pick(file::PickMode::OpenFile, std::move(options)),
            [this, levelID](file::PickResult result) {
                if (!result) {
                    FLAlertLayer::create("Import Failed", fmt::format("Unable to open the file picker: {}", result.unwrapErr()), "OK")->show();
                    return;
                }

                auto pickedPath = std::move(result).unwrap();
                if (!pickedPath) return;

                auto importResult = ThumbnailManager::get().importCustomThumbnail(levelID, *pickedPath);
                if (!importResult) {
                    FLAlertLayer::create("Import Failed", importResult.unwrapErr(), "OK")->show();
                    return;
                }

                Notification::create("Custom banner saved", NotificationIcon::Success)->show();
            }
        );
    }

    void updateState(CCNode* invoker) override {
        SettingNodeV3::updateState(invoker);
        if (m_actionButton) {
            auto enabled = this->getSetting()->shouldEnable();
            m_actionButton->setEnabled(enabled);
        }
    }

    void onCommit() override {}
    void onResetToDefault() override {}

public:
    bool hasUncommittedChanges() const override { return false; }
    bool hasNonDefaultValue() const override { return false; }

    static ModActionSettingNode* create(std::shared_ptr<ModActionSetting> setting, float width) {
        auto ret = new ModActionSettingNode();
        if (ret->init(std::move(setting), width)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

SettingNodeV3* ModActionSetting::createNode(float width) {
    return ModActionSettingNode::create(
        std::static_pointer_cast<ModActionSetting>(shared_from_this()),
        width
    );
}

$execute {
    (void)Mod::get()->registerCustomSettingType("mod-actions", &ModActionSetting::parse);
}

#include <utility>
#include <Geode/loader/Mod.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/ui/Layout.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/cocos.hpp>
#include "../layers/ConfirmAlertLayer.hpp"
#include "../managers/AuthManager.hpp"

using namespace geode::prelude;

class LinkAccountSetting : public SettingV3 {
public:
    static Result<std::shared_ptr<SettingV3>> parse(
        std::string const& key,
        std::string const& modID,
        matjson::Value const& json
    ) {
        auto res = std::make_shared<LinkAccountSetting>();
        auto root = checkJson(json, "LinkAccountSetting");
        res->init(key, modID, root);
        res->parseNameAndDescription(root);
        res->parseEnableIf(root);
        root.checkUnknownKeys();
        return root.ok(std::static_pointer_cast<SettingV3>(res));
    }

    bool load(matjson::Value const& json) override {
        return true;
    }

    bool save(matjson::Value& json) const override {
        return true;
    }

    bool isDefaultValue() const override {
        return true;
    }

    void reset() override {}

    SettingNodeV3* createNode(float width) override;
};

class LinkAccountSettingNode : public SettingNodeV3 {
protected:
    TextInput* m_linkTokenInput = nullptr;
    TaskHolder<AuthManager::LinkResult> m_linkListener;

    bool init(std::shared_ptr<LinkAccountSetting> setting, float width) {
        if (!SettingNodeV3::init(setting, width))
            return false;

        auto linkButton = CCMenuItemExt::createSpriteExtra(
            ButtonSprite::create("Link"),
            [this](auto self) {
                ConfirmAlertLayer::create(
                    [this](bool btn2) {
                        if (btn2) {
                            auto load = LoadingOverlay::create("Linking..");
                            load->show();
                            m_linkListener.spawn(
                                AuthManager::get().linkAccount(m_linkTokenInput->getString()),
                                [load](auto res) {
                                    load->fadeOut();
                                    if (res.isOk()) {
                                        FLAlertLayer::create("Success!", res.unwrapOrDefault(), "OK")->show();
                                    } else {
                                        FLAlertLayer::create("Error!", fmt::format("<cr>{}</c>", res.unwrapErr()), "OK")->show();
                                    }
                                }
                            );
                        }
                    },
                    "Warning!",
                    "This process is <cr>irreversible</c> and will link your accounts <cy>forever</c>!\nAre you sure you want to proceed?",
                    "No", "Yes"
                )->show();
            }
        );

        m_linkTokenInput = TextInput::create(150, "Link secret...", "bigFont.fnt");
        m_linkTokenInput->setFilter("QWERTYUIOPASDFGHJKLZXCVBNMqwertyuiopasdfghjklzxcvbnm1234567890_-.");

        this->getButtonMenu()->addChild(m_linkTokenInput);
        this->getButtonMenu()->addChild(linkButton);

        auto layout = AxisLayout::create(Axis::Row);
        layout->setAxisReverse(false);
        layout->setAutoGrowAxis(1.f);
        layout->setGap(10.f);
        this->getButtonMenu()->setContentWidth(width * 0.55f);
        this->getButtonMenu()->setLayout(layout);
        this->getButtonMenu()->updateLayout();
        this->getButtonMenu()->setScale(0.7f);

        this->updateState(nullptr);
        return true;
    }

    void updateState(CCNode* invoker) override {
        SettingNodeV3::updateState(invoker);
        auto enabled = this->getSetting()->shouldEnable();
        m_linkTokenInput->setEnabled(enabled);
        for (auto child : CCArrayExt<CCNode*>(this->getButtonMenu()->getChildren())) {
            if (auto item = typeinfo_cast<CCMenuItem*>(child)) {
                item->setEnabled(enabled);
            }
        }
    }

    void onCommit() override {}
    void onResetToDefault() override {}

public:
    std::shared_ptr<LinkAccountSetting> getSetting() const {
        return std::static_pointer_cast<LinkAccountSetting>(SettingNodeV3::getSetting());
    }

    bool hasUncommittedChanges() const override {
        return false;
    }

    bool hasNonDefaultValue() const override {
        return false;
    }

    static LinkAccountSettingNode* create(std::shared_ptr<LinkAccountSetting> setting, float width) {
        auto ret = new LinkAccountSettingNode();
        if (ret->init(std::move(setting), width)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

SettingNodeV3* LinkAccountSetting::createNode(float width) {
    return LinkAccountSettingNode::create(
        std::static_pointer_cast<LinkAccountSetting>(shared_from_this()),
        width
    );
}

$execute {
    (void)Mod::get()->registerCustomSettingType("link-account", &LinkAccountSetting::parse);
}

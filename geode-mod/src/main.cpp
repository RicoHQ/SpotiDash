#include <set>
#include <Geode/Geode.hpp>
#include <Geode/loader/Dirs.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>
#include "net/Supabase.hpp"
#include "ui/SubmitPopup.hpp"
#include "ui/HubPopup.hpp"
#include "ui/ImportPopup.hpp"
#include "features/JukeboxSync.hpp"
#include "audio/Player.hpp"

using namespace geode::prelude;

// The mod's ID before it was renamed to SpotiDash. Its save data is copied over once,
// and the old version is uninstalled so the two don't run side by side.
static constexpr char const* OLD_MOD_ID = "ricohq.gdsr";
static bool g_removedOldMod = false;

static void migrateFromOldId() {
    auto mod = Mod::get();
    if (!mod->getSavedValue<bool>("migrated-old-id")) {
        mod->setSavedValue("migrated-old-id", true);
        std::error_code ec;
        auto oldDir = spotidash::stdPath(dirs::getModsSaveDir()) / OLD_MOD_ID;
        auto newDir = spotidash::stdPath(mod->getSaveDir());
        if (std::filesystem::is_directory(oldDir, ec)) {
            if (auto saved = file::readJson(spotidash::aspPath(oldDir / "saved.json")); saved && saved.unwrap().isObject()) {
                for (auto const& [key, value] : saved.unwrap()) {
                    if (!mod->hasSavedValue(key)) mod->setSavedValue<matjson::Value>(key, value);
                }
            }
            if (auto settings = file::readJson(spotidash::aspPath(oldDir / "settings.json")); settings && settings.unwrap().isObject()) {
                auto const& old = settings.unwrap();
                for (char const* key : { "show-button", "use-jukebox", "auto-jukebox", "show-menu-button" }) {
                    if (auto v = old[key].asBool()) mod->setSettingValue<bool>(key, v.unwrap());
                }
                if (auto v = old["player-volume"].asInt()) mod->setSettingValue<int64_t>("player-volume", v.unwrap());
            }
            auto oldCache = oldDir / "audio-cache", newCache = newDir / "audio-cache";
            if (std::filesystem::is_directory(oldCache, ec) && !std::filesystem::exists(newCache, ec)) {
                std::filesystem::rename(oldCache, newCache, ec);
            }
            log::info("Copied save data from {}", OLD_MOD_ID);
        }
    }
    if (auto old = Loader::get()->getInstalledMod(OLD_MOD_ID); old && !old->isUninstalled()) {
        if (auto res = old->uninstall(false)) g_removedOldMod = true;
        else log::warn("Couldn't uninstall {}: {}", OLD_MOD_ID, res.unwrapErr());
    }
}

$on_mod(Loaded) {
    migrateFromOldId();
    spotidash::loadSavedSession();
}

class $modify(SpotiDashLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;
        if (!Mod::get()->getSettingValue<bool>("show-button")) return true;

        auto spr = CCSprite::create("side_btn.png"_spr);
        if (!spr) return true;
        spr->setScale(34.f / spr->getContentSize().width);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(SpotiDashLevelInfoLayer::onSpotiDash));
        btn->setID("spotidash-button"_spr);

        if (auto menu = this->getChildByID("left-side-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            // without Node IDs: our own small menu on the left edge
            auto winSize = CCDirector::get()->getWinSize();
            auto ownMenu = CCMenu::create();
            ownMenu->setID("spotidash-menu"_spr);
            ownMenu->setPosition({ 30.f, winSize.height / 2 - 40.f });
            ownMenu->addChild(btn);
            this->addChild(ownMenu, 10);
        }
        return true;
    }

    void onSpotiDash(CCObject*) {
        std::string exact;
        if (m_exactLengthLabel) exact = m_exactLengthLabel->getString();
        if (auto popup = spotidash::SubmitPopup::create(m_level, exact)) popup->show();
        // admins: send this song ID's Jukebox songs to SpotiDash in the background
        std::set<int> ids;
        if (m_level->m_songID > 0) ids.insert(m_level->m_songID);
        std::string extra = m_level->m_songIDs;
        size_t at = 0;
        while (at < extra.size()) {
            auto comma = extra.find(',', at);
            auto part = extra.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
            if (auto id = geode::utils::numFromString<int>(part); id && id.unwrap() > 0) ids.insert(id.unwrap());
            if (comma == std::string::npos) break;
            at = comma + 1;
        }
        for (int id : ids) spotidash::syncJukeboxSongs(id);
    }
};

class $modify(SpotiDashMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        if (g_removedOldMod) {
            g_removedOldMod = false;
            Loader::get()->queueInMainThread([] {
                FLAlertLayer::create("SpotiDash", "GDSR is now <cg>SpotiDash</c>. Your sign-in and settings were copied over and the old version was removed.\n<cy>Restart the game</c> to finish.", "OK")->show();
            });
        }
        if (!Mod::get()->getSettingValue<bool>("show-menu-button")) return true;

        auto spr = CCSprite::create("side_btn.png"_spr);
        if (!spr) return true;
        spr->setScale(40.f / spr->getContentSize().width);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(SpotiDashMenuLayer::onSpotiDashHub));
        btn->setID("spotidash-hub-button"_spr);

        if (auto menu = this->getChildByID("bottom-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            auto winSize = CCDirector::get()->getWinSize();
            auto ownMenu = CCMenu::create();
            ownMenu->setID("spotidash-menu"_spr);
            ownMenu->setPosition({ winSize.width - 30.f, 30.f });
            ownMenu->addChild(btn);
            this->addChild(ownMenu, 10);
        }
        return true;
    }

    void onSpotiDashHub(CCObject*) {
        if (auto popup = spotidash::HubPopup::create(0)) popup->show();
    }
};

class $modify(SpotiDashLevelSearchLayer, LevelSearchLayer) {
    bool init(int type) {
        if (!LevelSearchLayer::init(type)) return false;
        if (!spotidash::signedIn() || !spotidash::session().isAdmin) return true;

        auto spr = CCSprite::create("side_btn.png"_spr);
        if (!spr) return true;
        spr->setScale(30.f / spr->getContentSize().width);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(SpotiDashLevelSearchLayer::onSpotiDashImport));
        btn->setID("spotidash-import-button"_spr);

        if (auto menu = this->getChildByID("other-filter-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            auto winSize = CCDirector::get()->getWinSize();
            auto ownMenu = CCMenu::create();
            ownMenu->setID("spotidash-menu"_spr);
            ownMenu->setPosition({ winSize.width - 26.f, winSize.height / 2 - 60.f });
            ownMenu->addChild(btn);
            this->addChild(ownMenu, 10);
        }
        return true;
    }

    void onSpotiDashImport(CCObject*) {
        std::string text;
        if (m_searchInput) text = std::string(m_searchInput->getString());
        if (auto popup = spotidash::ImportPopup::create(text)) popup->show();
    }
};

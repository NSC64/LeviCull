#include "mod/CullMod.h"
#include "mod/Hooks.h"
#include <ll/api/i18n/I18n.h>
#include <ll/api/mod/NativeMod.h>
#include <ll/api/mod/RegisterHelper.h>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>

namespace cullmod {

using namespace fmt::literals;
using namespace ll::i18n_literals;

CullMod& CullMod::getInstance() {
    static CullMod instance;
    return instance;
}

static ll::Expected<> loadConfigFile(CullMod& mod, CullConfig& cfg) {
    auto configDir = mod.getSelf().getConfigDir();
    std::filesystem::create_directories(configDir);
    auto path = configDir / "config.json";
    if (!std::filesystem::exists(path)) {
        nlohmann::json j = {
            {"enabled", cfg.enabled},
            {"entityRange", cfg.entityRange},
            {"blockEntityRange", cfg.blockEntityRange},
            {"logStats", cfg.logStats},
            {"autoSprint", cfg.autoSprint},
            {"fullbright", cfg.fullbright},
        };
        std::ofstream out{path};
        out << j.dump(4);
        return {};
    }
    std::ifstream in{path};
    if (!in) return ll::makeStringError("cannot open config.json");
    nlohmann::json j;
    in >> j;
    cfg.enabled          = j.value("enabled", cfg.enabled);
    cfg.entityRange      = j.value("entityRange", cfg.entityRange);
    cfg.blockEntityRange = j.value("blockEntityRange", cfg.blockEntityRange);
    cfg.logStats         = j.value("logStats", cfg.logStats);
    cfg.autoSprint       = j.value("autoSprint", cfg.autoSprint);
    cfg.fullbright       = j.value("fullbright", cfg.fullbright);
    return {};
}

bool CullMod::load() {
    if (auto r = ll::i18n::getInstance().load(getSelf().getLangDir()); !r) {
        r.error().log(getSelf().getLogger());
    }
    if (auto r = loadConfigFile(*this, mConfig); !r) {
        getSelf().getLogger().error("failed to load config: {}", r.error().message());
        return false;
    }
    getSelf().getLogger().info(
        "LeviCull loaded (enabled={}, entityRange={}, blockEntityRange={})"_tr(
            "enabled"_a           = mConfig.enabled,
            "entityRange"_a       = mConfig.entityRange,
            "blockEntityRange"_a  = mConfig.blockEntityRange
        )
    );
    installHooks();
    return true;
}

bool CullMod::unload() {
    return true;
}

bool CullMod::enable() {
    return true;
}

bool CullMod::disable() {
    return true;
}

} // namespace cullmod

LL_REGISTER_MOD(cullmod::CullMod, cullmod::CullMod::getInstance());

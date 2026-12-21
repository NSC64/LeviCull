#pragma once
#include <ll/api/mod/NativeMod.h>

namespace cullmod {

struct CullConfig {
    bool  enabled            = true;
    float entityRange        = 64.0f; // blocks (0 = unlimited)
    float blockEntityRange   = 48.0f; // blocks (0 = unlimited)
    bool  logStats           = true;
    bool  autoSprint         = true;
    bool  fullbright         = true;
};

class CullMod {
public:
    CullMod() : mSelf(*ll::mod::NativeMod::current()) {}

    static CullMod& getInstance();

    ll::mod::NativeMod& getSelf() const { return mSelf; }
    const CullConfig&   getConfig() const { return mConfig; }

    bool load();
    bool unload();
    bool enable();
    bool disable();

private:
    ll::mod::NativeMod& mSelf;
    CullConfig          mConfig;
};

} // namespace cullmod

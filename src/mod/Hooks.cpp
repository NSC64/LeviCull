#include "mod/Hooks.h"
#include "mod/CullMod.h"
#include <ll/api/mod/NativeMod.h>

namespace cullmod {

// Hook implementations are added here once the generated client
// headers are available (see hooks in src/hooks/). This stub keeps the
// entry point wired so the skeleton builds end-to-end first.
void installHooks() {
    auto& logger = CullMod::getInstance().getSelf().getLogger();
    logger.info("LeviCull hooks: stub (no hooks installed yet)");
}

} // namespace cullmod

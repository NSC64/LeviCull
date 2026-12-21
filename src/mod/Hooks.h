#pragma once

namespace cullmod {

// Installs client render-culling hooks. Called once from CullMod::load().
// Implementations live in hooks/ and use LL_STATIC_HOOK /
// LL_TYPE_INSTANCE_HOOK against the generated bedrockdata headers.
void installHooks();

} // namespace cullmod

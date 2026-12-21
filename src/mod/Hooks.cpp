#include "mod/Hooks.h"
#include "mod/CullMod.h"
#include <ll/api/memory/Hook.h>
#include <mc/client/renderer/BaseActorRenderContext.h>
#include <mc/client/renderer/actor/ActorRenderDispatcher.h>
#include <ll/api/service/TargetedBedrock.h>
#include <mc/client/game/ClientInstance.h>
#include <mc/client/player/LocalPlayer.h>
#include <mc/client/renderer/blockactor/BlockActorRenderDispatcher.h>
#include <mc/client/renderer/block/BlockTessellatorCache.h>
#include <mc/common/Brightness.h>
#include <mc/deps/minecraft_renderer/framebuilder/dragon/RenderMetadata.h>
#include <mc/world/actor/Actor.h>
#include <mc/world/level/Level.h>
#include <mc/world/level/block/BrightnessPair.h>
#include <atomic>
#include <cmath>

namespace cullmod {

namespace {

std::atomic<long long> g_actorSeen{0};
std::atomic<long long> g_actorCulled{0};
std::atomic<long long> g_blockSeen{0};
std::atomic<long long> g_blockCulled{0};

Vec3 const& cameraPos(BaseActorRenderContext& ctx) {
    return *(*ctx.mImpl).mCameraPosition;
}

bool beyondRange(Vec3 const& a, Vec3 const& b, float range) {
    if (range <= 0.0f) return false;
    float const dx = a.x - b.x;
    float const dy = a.y - b.y;
    float const dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz > range * range;
}

void maybeLogStats(long long seen, long long culled, const char* what) {
    if (seen == 1 || (seen % 20000) == 0) {
        auto& logger = CullMod::getInstance().getSelf().getLogger();
        logger.info("{} render seen={}, culled={}", what, seen, culled);
    }
}

} // namespace

// ActorRenderDispatcher::render(ctx, actor, ignoreLighting) - 3-arg entry.
LL_TYPE_INSTANCE_HOOK(
    CullActorRenderHook,
    ll::memory::HookPriority::Normal,
    ActorRenderDispatcher,
    &ActorRenderDispatcher::render,
    void,
    BaseActorRenderContext& ctx,
    Actor&                  entity,
    bool                    ignoreLighting
) {
    auto const& cfg = CullMod::getInstance().getConfig();
    ++g_actorSeen;
    if (cfg.enabled && cfg.entityRange > 0.0f) {
        Vec3 const& cam = cameraPos(ctx);
        if (beyondRange(cam, entity.getPosition(), cfg.entityRange)) {
            long long culled = ++g_actorCulled;
            maybeLogStats(g_actorSeen.load(), culled, "actor");
            return;
        }
    }
    origin(ctx, entity, ignoreLighting);
}

// ActorRenderDispatcher::render(ctx, actor, cameraTargetPos, pos, rot, ignoreLighting)
LL_TYPE_INSTANCE_HOOK(
    CullActorRenderHookEx,
    ll::memory::HookPriority::Normal,
    ActorRenderDispatcher,
    &ActorRenderDispatcher::render,
    void,
    BaseActorRenderContext& ctx,
    Actor&                  entity,
    Vec3 const&             cameraTargetPos,
    Vec3 const&             pos,
    Vec2 const&             rot,
    bool                    ignoreLighting
) {
    auto const& cfg = CullMod::getInstance().getConfig();
    ++g_actorSeen;
    if (cfg.enabled && cfg.entityRange > 0.0f) {
        Vec3 const& cam = cameraPos(ctx);
        if (beyondRange(cam, pos, cfg.entityRange)) {
            long long culled = ++g_actorCulled;
            maybeLogStats(g_actorSeen.load(), culled, "actor");
            return;
        }
    }
    origin(ctx, entity, cameraTargetPos, pos, rot, ignoreLighting);
}

// BlockActorRenderDispatcher::render(ctx, source, component, block, renderPos, worldPos, ...)
LL_TYPE_INSTANCE_HOOK(
    CullBlockActorRenderHook,
    ll::memory::HookPriority::Normal,
    BlockActorRenderDispatcher,
    &BlockActorRenderDispatcher::render,
    void,
    BaseActorRenderContext&                 ctx,
    BlockSource&                            source,
    IVanillaRenderBlockActorComponent&      component,
    Block const&                            block,
    Vec3 const&                             renderPos,
    BlockPos const&                         worldPos,
    bool                                    renderAlphaLayer,
    mce::MaterialPtr const&                 forcedMat,
    mce::ClientTexture const*               forceTex,
    int                                     breakingAmount,
    std::optional<dragon::RenderMetadata>   renderMetadata
) {
    auto const& cfg = CullMod::getInstance().getConfig();
    ++g_blockSeen;
    if (cfg.enabled && cfg.blockEntityRange > 0.0f) {
        Vec3 const& cam = cameraPos(ctx);
        if (beyondRange(cam, renderPos, cfg.blockEntityRange)) {
            long long culled = ++g_blockCulled;
            maybeLogStats(g_blockSeen.load(), culled, "block-actor");
            return;
        }
    }
    origin(ctx, source, component, block, renderPos, worldPos, renderAlphaLayer, forcedMat, forceTex, breakingAmount, renderMetadata);
}

// Auto-sprint: after each level tick, force sprinting for the local
// player while moving horizontally (not sneaking/swimming). Vanilla
// sprint conditions (food, collisions) still apply on subsequent ticks.
LL_TYPE_INSTANCE_HOOK(
    CullAutoSprintHook,
    ll::memory::HookPriority::Normal,
    Level,
    &Level::$tick,
    void
) {
    origin();
    auto const& cfg = CullMod::getInstance().getConfig();
    if (!cfg.enabled || !cfg.autoSprint) return;
    auto ci = ll::service::getClientInstance();
    if (!ci) return;
    LocalPlayer* player = ci->getLocalPlayer();
    if (!player) return;
    if (player->isSneaking() || player->isSwimming()) return;
    Vec3 const& v = player->getVelocity();
    if (v.x * v.x + v.z * v.z > 0.01f) {
        player->setSprinting(true);
    }
}

// Fullbright: max sky+block light for newly tessellated chunks.
// getLightColor has no generated $ wrapper (MCNAPI internal), so hook
// by mangled symbol name (MSVC mangling, verified pattern from SDK).
LL_STATIC_HOOK(
    CullFullbrightHook,
    ll::memory::HookPriority::Normal,
    ll::memory::SymbolView{"?getLightColor@BlockTessellatorCache@@QEAA?AUBrightnessPair@@AEBVBlockPos@@PEBVBlock@@@Z"},
    BrightnessPair,
    BlockPos const& p,
    Block const*    blockHint
) {
    auto const& cfg = CullMod::getInstance().getConfig();
    if (cfg.enabled && cfg.fullbright) {
        return BrightnessPair{Brightness::MAX(), Brightness::MAX()};
    }
    return origin(p, blockHint);
}

void installHooks() {
    auto& logger = CullMod::getInstance().getSelf().getLogger();
    auto sym = ll::memory::resolveIdentifier<void*>(
        ll::memory::SymbolView{"?getLightColor@BlockTessellatorCache@@QEAA?AUBrightnessPair@@AEBVBlockPos@@PEBVBlock@@@Z"}
    );
    logger.info(
        "LeviCull hooks registered (actor + block-actor culling, auto-sprint, fullbright); getLightColor symbol={}",
        sym ? "resolved" : "NOT RESOLVED"
    );
}

} // namespace cullmod

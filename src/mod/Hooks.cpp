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
#include <mc/client/renderer/ptexture/BaseLightData.h>
#include <mc/client/renderer/ptexture/BaseLightTextureImageBuilder.h>
#include <mc/common/Brightness.h>
#include <mc/deps/minecraft_renderer/framebuilder/dragon/RenderMetadata.h>
#include <mc/world/actor/Actor.h>
#include <mc/world/level/Level.h>
#include <mc/world/level/block/BrightnessPair.h>
#include <atomic>
#include <cmath>

namespace cullmod {

namespace {

std::atomic<long long> g_sprintSets{0};

// Unbuffered status log in the mod config dir (survives log-flush loss).
void statusLog(const char* msg) {
    auto dir = CullMod::getInstance().getSelf().getConfigDir();
    FILE* f = fopen((dir / "status.log").string().c_str(), "a");
    if (f) {
        fprintf(f, "%s\n", msg);
        fflush(f);
        fclose(f);
    }
}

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
        char buf[128];
        snprintf(buf, sizeof(buf), "%s render seen=%lld culled=%lld sprintSets=%lld",
                 what, seen, culled, (long long)g_sprintSets.load());
        statusLog(buf);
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
        long long sets = ++g_sprintSets;
        if ((sets % 1000) == 0) {
            char buf[96];
            snprintf(buf, sizeof(buf), "auto-sprint sets=%lld", sets);
            statusLog(buf);
        }
    }
}

// Fullbright: build the light texture from max-brightness light data
// (zeroed darkening factors, gamma 1, max ambient boost, clamped).
// The old getLightColor symbol hook was removed: its symbol is marked
// unavailable by the SDK (deprecated), so it never resolved.
LL_TYPE_INSTANCE_HOOK(
    CullFullbrightBuildHook,
    ll::memory::HookPriority::Normal,
    BaseLightTextureImageBuilder,
    &BaseLightTextureImageBuilder::$buildImage,
    bool,
    BaseLightData const& lightData,
    mce::Image*          targetImage,
    uint                 imageLength,
    float                a,
    float                ambientBoost,
    bool                 clampToMinimum
) {
    auto const& cfg = CullMod::getInstance().getConfig();
    if (cfg.enabled && cfg.fullbright) {
        BaseLightData copy = lightData;
        *copy.mGamma            = 1.0f;
        *copy.mDarkenWorldAmount = 0.0f;
        *copy.mSkyDarken         = 0.0f;
        *copy.mDarknessFactor    = 0.0f;
        return origin(copy, targetImage, imageLength, a, 1.0f, true);
    }
    return origin(lightData, targetImage, imageLength, a, ambientBoost, clampToMinimum);
}

LL_TYPE_INSTANCE_HOOK(
    CullFullbrightBuildSplitHook,
    ll::memory::HookPriority::Normal,
    BaseLightTextureImageBuilder,
    &BaseLightTextureImageBuilder::$buildImageSplit,
    bool,
    BaseLightData const& lightData,
    mce::Image*          targetImage,
    uint                 imageLength,
    float                a,
    bool                 clampToMinimum
) {
    auto const& cfg = CullMod::getInstance().getConfig();
    if (cfg.enabled && cfg.fullbright) {
        BaseLightData copy = lightData;
        *copy.mGamma            = 1.0f;
        *copy.mDarkenWorldAmount = 0.0f;
        *copy.mSkyDarken         = 0.0f;
        *copy.mDarknessFactor    = 0.0f;
        return origin(copy, targetImage, imageLength, a, true);
    }
    return origin(lightData, targetImage, imageLength, a, clampToMinimum);
}

void installHooks() {
    auto& logger = CullMod::getInstance().getSelf().getLogger();
    auto const& cfg = CullMod::getInstance().getConfig();
    logger.info(
        "LeviCull hooks registered (actor + block-actor culling, auto-sprint={}, fullbright={})",
        cfg.autoSprint, cfg.fullbright
    );
    char buf[256];
    snprintf(buf, sizeof(buf),
             "installHooks: enabled=%d entityRange=%.1f blockEntityRange=%.1f autoSprint=%d fullbright=%d",
             (int)cfg.enabled, (double)cfg.entityRange, (double)cfg.blockEntityRange,
             (int)cfg.autoSprint, (int)cfg.fullbright);
    statusLog(buf);
}

} // namespace cullmod

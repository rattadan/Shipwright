#include "soh/Network/Anchor/Anchor.h"
#include "soh/Network/Anchor/JsonConversions.hpp"
#include "soh/ObjectExtension/ObjectExtension.h"
#include "soh/ActorDB.h"
#include <nlohmann/json.hpp>

extern "C" {
#include "macros.h"
#include "variables.h"
#include "functions.h"
#include "src/overlays/actors/ovl_En_Kusa/z_en_kusa.h"
#include "src/overlays/actors/ovl_En_Dekubaba/z_en_dekubaba.h"
#include "src/overlays/actors/ovl_En_Karebaba/z_en_karebaba.h"
#include "src/overlays/actors/ovl_En_Sw/z_en_sw.h"
extern PlayState* gPlayState;
ActorDBEntry* ActorDB_Retrieve(const int id);
void EnKusa_SetupAction(EnKusa* enKusa, EnKusaActionFunc actionFunc);
void EnKusa_SetupMain(EnKusa* enKusa);
void EnKusa_SetupUprootedWaitRegrow(EnKusa* enKusa);
void EnKusa_SetupRegrow(EnKusa* enKusa);
void EnKusa_WaitObject(EnKusa* enKusa, PlayState* play);
void EnKusa_Main(EnKusa* enKusa, PlayState* play);
void EnKusa_LiftedUp(EnKusa* enKusa, PlayState* play);
void EnKusa_Fall(EnKusa* enKusa, PlayState* play);
void EnKusa_CutWaitRegrow(EnKusa* enKusa, PlayState* play);
void EnKusa_DoNothing(EnKusa* enKusa, PlayState* play);
void EnKusa_UprootedWaitRegrow(EnKusa* enKusa, PlayState* play);
void EnKusa_Regrow(EnKusa* enKusa, PlayState* play);

void EnDekubaba_SetupWait(EnDekubaba* enDekubaba);
void EnDekubaba_SetupGrow(EnDekubaba* enDekubaba);
void EnDekubaba_SetupRetract(EnDekubaba* enDekubaba);
void EnDekubaba_SetupDecideLunge(EnDekubaba* enDekubaba);
void EnDekubaba_SetupPrepareLunge(EnDekubaba* enDekubaba);
void EnDekubaba_SetupLunge(EnDekubaba* enDekubaba);
void EnDekubaba_SetupPullBack(EnDekubaba* enDekubaba);
void EnDekubaba_SetupRecover(EnDekubaba* enDekubaba);
void EnDekubaba_SetupHit(EnDekubaba* enDekubaba, s32 arg1);
void EnDekubaba_SetupStunnedVertical(EnDekubaba* enDekubaba);
void EnDekubaba_SetupSway(EnDekubaba* enDekubaba);
void EnDekubaba_SetupDeadStickDrop(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_Wait(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_Grow(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_Retract(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_DecideLunge(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_PrepareLunge(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_Lunge(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_PullBack(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_Recover(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_Hit(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_StunnedVertical(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_Sway(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_PrunedSomersault(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_ShrinkDie(EnDekubaba* enDekubaba, PlayState* play);
void EnDekubaba_DeadStickDrop(EnDekubaba* enDekubaba, PlayState* play);

void EnKarebaba_SetupGrow(EnKarebaba* enKarebaba);
void EnKarebaba_SetupIdle(EnKarebaba* enKarebaba);
void EnKarebaba_SetupAwaken(EnKarebaba* enKarebaba);
void EnKarebaba_SetupUpright(EnKarebaba* enKarebaba);
void EnKarebaba_SetupSpin(EnKarebaba* enKarebaba);
void EnKarebaba_SetupDeadItemDrop(EnKarebaba* enKarebaba, PlayState* play);
void EnKarebaba_SetupRetract(EnKarebaba* enKarebaba);
void EnKarebaba_SetupDead(EnKarebaba* enKarebaba);
void EnKarebaba_SetupRegrow(EnKarebaba* enKarebaba);
void EnKarebaba_Grow(EnKarebaba* enKarebaba, PlayState* play);
void EnKarebaba_Idle(EnKarebaba* enKarebaba, PlayState* play);
void EnKarebaba_Awaken(EnKarebaba* enKarebaba, PlayState* play);
void EnKarebaba_Spin(EnKarebaba* enKarebaba, PlayState* play);
void EnKarebaba_Dying(EnKarebaba* enKarebaba, PlayState* play);
void EnKarebaba_DeadItemDrop(EnKarebaba* enKarebaba, PlayState* play);
void EnKarebaba_Retract(EnKarebaba* enKarebaba, PlayState* play);
void EnKarebaba_Dead(EnKarebaba* enKarebaba, PlayState* play);
void EnKarebaba_Regrow(EnKarebaba* enKarebaba, PlayState* play);
void EnKarebaba_Upright(EnKarebaba* enKarebaba, PlayState* play);
}

/**
 * ACTOR_STATE
 *
 * Contains real-time state for actors that keep their state outside of flags
 * (push blocks, runtime-spawned objects like item drops, and enemy despawns),
 * which would otherwise diverge between clients in the same scene
 *
 * Broadcast to other clients within the same scene when a synced actor moves,
 * spawns, or despawns, and periodically re-broadcast while it deviates from
 * its spawn position
 *
 * Note: This packet can be sent _a lot_ while an actor is moving, so please do
 * not include any unnecessary data in it
 */

static const AnchorSyncedActorConfig sSyncedActors[] = {
    // Push/pull blocks. Position is replicated since it is only stored in runtime fields
    { ACTOR_OBJ_OSHIHIKI, true, true, false },
    // Item drops (rupees, hearts, bombs etc.). Spawn/despawn is replicated so drops from
    // remotely-triggered events appear; positions are left to the local simulation
    { ACTOR_EN_ITEM00, false, true, false },
    // Grass/bushes. Cutting, regrowth, and thrown positions are runtime state rather than flags.
    // Spawning is left to each client's scene/mure spawners to avoid duplicate grass clumps
    { ACTOR_EN_KUSA, true, false, false },
    // Skulltulas move and rotate continuously, so they need a single room authority even
    // though gold skulltulas stay in ACTORCAT_NPC instead of ACTORCAT_ENEMY
    { ACTOR_EN_SW, true, true, true },
    // Deku Babas keep their root in home.pos while actor.world.pos is the head. Authority
    // must survive the death transition where the actor can change out of ACTORCAT_ENEMY
    { ACTOR_EN_DEKUBABA, true, false, true },
    { ACTOR_EN_KAREBABA, true, false, true },
    // Enemy-like actors whose initial category is not ACTORCAT_ENEMY/BOSS. Most regular
    // enemies and bosses are covered by category; these need explicit authority entries.
    { ACTOR_EN_REEBA, true, false, true },
    { ACTOR_EN_TUBO_TRAP, true, false, true },
    { ACTOR_EN_DNS, true, false, true },
    { ACTOR_EN_TR, true, false, true },
    { ACTOR_EN_FHG, true, false, true },
    // Gold skulltula tokens are spawned when an En_Sw dies. Replicate the spawn so the
    // token appears for players that did not perform the kill locally
    { ACTOR_EN_SI, false, true, false },
};

const AnchorSyncedActorConfig* Anchor::GetSyncedActorConfig(s16 actorId) {
    for (u32 i = 0; i < ARRAY_COUNTU(sSyncedActors); i++) {
        if (sSyncedActors[i].actorId == actorId) {
            return &sSyncedActors[i];
        }
    }

    return nullptr;
}

bool Anchor::UsesActorSyncAuthority(const Actor* actor) {
    const AnchorSyncedActorConfig* config = GetSyncedActorConfig(actor->id);
    ActorDBEntry* dbEntry = ActorDB_Retrieve(actor->id);
    s32 initialCategory = dbEntry != nullptr && dbEntry->valid ? dbEntry->category : actor->category;

    // Use the actor's initial category as well as its current one. Several enemies move
    // to PROP/MISC while dying or hiding, but their authority must not flap during those
    // transitions.
    return initialCategory == ACTORCAT_ENEMY || initialCategory == ACTORCAT_BOSS ||
           actor->category == ACTORCAT_ENEMY || actor->category == ACTORCAT_BOSS ||
           (config != nullptr && config->useRoomAuthority);
}

bool Anchor::SyncsActorCombatState(const Actor* actor) {
    return UsesActorSyncAuthority(actor);
}

typedef enum {
    KUSA_SYNC_STATE_NONE,
    KUSA_SYNC_STATE_INTACT,
    KUSA_SYNC_STATE_CUT_WAIT_REGROW,
    KUSA_SYNC_STATE_CUT_NO_REGROW,
    KUSA_SYNC_STATE_UPROOTED_WAIT_REGROW,
    KUSA_SYNC_STATE_REGROW,
    KUSA_SYNC_STATE_CARRIED_OR_FALLING,
} EnKusaSyncState;

typedef enum {
    DEKUBABA_SYNC_STATE_NONE,
    DEKUBABA_SYNC_STATE_WAIT,
    DEKUBABA_SYNC_STATE_GROW,
    DEKUBABA_SYNC_STATE_RETRACT,
    DEKUBABA_SYNC_STATE_DECIDE_LUNGE,
    DEKUBABA_SYNC_STATE_PREPARE_LUNGE,
    DEKUBABA_SYNC_STATE_LUNGE,
    DEKUBABA_SYNC_STATE_PULL_BACK,
    DEKUBABA_SYNC_STATE_RECOVER,
    DEKUBABA_SYNC_STATE_HIT,
    DEKUBABA_SYNC_STATE_STUNNED_VERTICAL,
    DEKUBABA_SYNC_STATE_SWAY,
    DEKUBABA_SYNC_STATE_PRUNED_SOMERSAULT,
    DEKUBABA_SYNC_STATE_SHRINK_DIE,
    DEKUBABA_SYNC_STATE_DEAD_STICK_DROP,
} EnDekubabaSyncState;

typedef enum {
    KAREBABA_SYNC_STATE_NONE,
    KAREBABA_SYNC_STATE_GROW,
    KAREBABA_SYNC_STATE_IDLE,
    KAREBABA_SYNC_STATE_AWAKEN,
    KAREBABA_SYNC_STATE_SPIN,
    KAREBABA_SYNC_STATE_DYING,
    KAREBABA_SYNC_STATE_DEAD_ITEM_DROP,
    KAREBABA_SYNC_STATE_RETRACT,
    KAREBABA_SYNC_STATE_DEAD,
    KAREBABA_SYNC_STATE_REGROW,
    KAREBABA_SYNC_STATE_UPRIGHT,
} EnKarebabaSyncState;

static u32 GetEnDekubabaRuntimeState(const EnDekubaba* enDekubaba) {
    EnDekubabaActionFunc actionFunc = enDekubaba->actionFunc;

    if (actionFunc == EnDekubaba_Wait) return DEKUBABA_SYNC_STATE_WAIT;
    if (actionFunc == EnDekubaba_Grow) return DEKUBABA_SYNC_STATE_GROW;
    if (actionFunc == EnDekubaba_Retract) return DEKUBABA_SYNC_STATE_RETRACT;
    if (actionFunc == EnDekubaba_DecideLunge) return DEKUBABA_SYNC_STATE_DECIDE_LUNGE;
    if (actionFunc == EnDekubaba_PrepareLunge) return DEKUBABA_SYNC_STATE_PREPARE_LUNGE;
    if (actionFunc == EnDekubaba_Lunge) return DEKUBABA_SYNC_STATE_LUNGE;
    if (actionFunc == EnDekubaba_PullBack) return DEKUBABA_SYNC_STATE_PULL_BACK;
    if (actionFunc == EnDekubaba_Recover) return DEKUBABA_SYNC_STATE_RECOVER;
    if (actionFunc == EnDekubaba_Hit) return DEKUBABA_SYNC_STATE_HIT;
    if (actionFunc == EnDekubaba_StunnedVertical) return DEKUBABA_SYNC_STATE_STUNNED_VERTICAL;
    if (actionFunc == EnDekubaba_Sway) return DEKUBABA_SYNC_STATE_SWAY;
    if (actionFunc == EnDekubaba_PrunedSomersault) return DEKUBABA_SYNC_STATE_PRUNED_SOMERSAULT;
    if (actionFunc == EnDekubaba_ShrinkDie) return DEKUBABA_SYNC_STATE_SHRINK_DIE;
    if (actionFunc == EnDekubaba_DeadStickDrop) return DEKUBABA_SYNC_STATE_DEAD_STICK_DROP;

    return DEKUBABA_SYNC_STATE_NONE;
}

static void ApplyEnDekubabaRuntimeState(EnDekubaba* enDekubaba, u32 state, s16 timer) {
    if (GetEnDekubabaRuntimeState(enDekubaba) == state) {
        return;
    }

    switch (state) {
        case DEKUBABA_SYNC_STATE_WAIT: EnDekubaba_SetupWait(enDekubaba); break;
        case DEKUBABA_SYNC_STATE_GROW: EnDekubaba_SetupGrow(enDekubaba); break;
        case DEKUBABA_SYNC_STATE_RETRACT: EnDekubaba_SetupRetract(enDekubaba); break;
        case DEKUBABA_SYNC_STATE_DECIDE_LUNGE: EnDekubaba_SetupDecideLunge(enDekubaba); break;
        case DEKUBABA_SYNC_STATE_PREPARE_LUNGE: EnDekubaba_SetupPrepareLunge(enDekubaba); break;
        case DEKUBABA_SYNC_STATE_LUNGE: EnDekubaba_SetupLunge(enDekubaba); break;
        case DEKUBABA_SYNC_STATE_PULL_BACK: EnDekubaba_SetupPullBack(enDekubaba); break;
        case DEKUBABA_SYNC_STATE_RECOVER: EnDekubaba_SetupRecover(enDekubaba); break;
        case DEKUBABA_SYNC_STATE_HIT: EnDekubaba_SetupHit(enDekubaba, CLAMP(timer, 0, 2)); break;
        case DEKUBABA_SYNC_STATE_STUNNED_VERTICAL:
            enDekubaba->timer = timer <= 45 ? 1 : 2;
            EnDekubaba_SetupStunnedVertical(enDekubaba);
            break;
        case DEKUBABA_SYNC_STATE_SWAY: EnDekubaba_SetupSway(enDekubaba); break;
        case DEKUBABA_SYNC_STATE_PRUNED_SOMERSAULT:
            enDekubaba->actionFunc = EnDekubaba_PrunedSomersault;
            enDekubaba->skelAnime.playSpeed = 0.0f;
            enDekubaba->actor.gravity = -0.8f;
            enDekubaba->collider.base.acFlags &= ~AC_ON;
            enDekubaba->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
            break;
        case DEKUBABA_SYNC_STATE_SHRINK_DIE:
            enDekubaba->actionFunc = EnDekubaba_ShrinkDie;
            enDekubaba->collider.base.acFlags &= ~AC_ON;
            break;
        case DEKUBABA_SYNC_STATE_DEAD_STICK_DROP: EnDekubaba_SetupDeadStickDrop(enDekubaba, gPlayState); break;
    }
}

static u32 GetEnKarebabaRuntimeState(const EnKarebaba* enKarebaba) {
    EnKarebabaActionFunc actionFunc = enKarebaba->actionFunc;

    if (actionFunc == EnKarebaba_Grow) return KAREBABA_SYNC_STATE_GROW;
    if (actionFunc == EnKarebaba_Idle) return KAREBABA_SYNC_STATE_IDLE;
    if (actionFunc == EnKarebaba_Awaken) return KAREBABA_SYNC_STATE_AWAKEN;
    if (actionFunc == EnKarebaba_Spin) return KAREBABA_SYNC_STATE_SPIN;
    if (actionFunc == EnKarebaba_Dying) return KAREBABA_SYNC_STATE_DYING;
    if (actionFunc == EnKarebaba_DeadItemDrop) return KAREBABA_SYNC_STATE_DEAD_ITEM_DROP;
    if (actionFunc == EnKarebaba_Retract) return KAREBABA_SYNC_STATE_RETRACT;
    if (actionFunc == EnKarebaba_Dead) return KAREBABA_SYNC_STATE_DEAD;
    if (actionFunc == EnKarebaba_Regrow) return KAREBABA_SYNC_STATE_REGROW;
    if (actionFunc == EnKarebaba_Upright) return KAREBABA_SYNC_STATE_UPRIGHT;

    return KAREBABA_SYNC_STATE_NONE;
}

static void ApplyEnKarebabaRuntimeState(EnKarebaba* enKarebaba, u32 state) {
    if (GetEnKarebabaRuntimeState(enKarebaba) == state) {
        return;
    }

    switch (state) {
        case KAREBABA_SYNC_STATE_GROW: EnKarebaba_SetupGrow(enKarebaba); break;
        case KAREBABA_SYNC_STATE_IDLE: EnKarebaba_SetupIdle(enKarebaba); break;
        case KAREBABA_SYNC_STATE_AWAKEN: EnKarebaba_SetupAwaken(enKarebaba); break;
        case KAREBABA_SYNC_STATE_SPIN: EnKarebaba_SetupSpin(enKarebaba); break;
        case KAREBABA_SYNC_STATE_DYING:
            enKarebaba->actionFunc = EnKarebaba_Dying;
            enKarebaba->actor.gravity = -0.8f;
            enKarebaba->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
            break;
        case KAREBABA_SYNC_STATE_DEAD_ITEM_DROP: EnKarebaba_SetupDeadItemDrop(enKarebaba, gPlayState); break;
        case KAREBABA_SYNC_STATE_RETRACT: EnKarebaba_SetupRetract(enKarebaba); break;
        case KAREBABA_SYNC_STATE_DEAD: EnKarebaba_SetupDead(enKarebaba); break;
        case KAREBABA_SYNC_STATE_REGROW: EnKarebaba_SetupRegrow(enKarebaba); break;
        case KAREBABA_SYNC_STATE_UPRIGHT: EnKarebaba_SetupUpright(enKarebaba); break;
    }
}

bool Anchor::HasActorRuntimeState(const Actor* actor) {
    return actor->id == ACTOR_EN_KUSA || actor->id == ACTOR_EN_DEKUBABA || actor->id == ACTOR_EN_KAREBABA;
}

bool Anchor::ShouldRebroadcastActorRuntimeState(const Actor* actor) {
    if (actor->id != ACTOR_EN_KUSA) {
        return false;
    }

    u32 state = GetActorRuntimeState(actor);
    return state != KUSA_SYNC_STATE_NONE && state != KUSA_SYNC_STATE_INTACT &&
           state != KUSA_SYNC_STATE_CARRIED_OR_FALLING;
}

bool Anchor::IsCombatActorRuntimeState(const Actor* actor, u32 state) {
    if (actor->id == ACTOR_EN_DEKUBABA) {
        return state == DEKUBABA_SYNC_STATE_HIT || state == DEKUBABA_SYNC_STATE_STUNNED_VERTICAL ||
               state == DEKUBABA_SYNC_STATE_SWAY || state == DEKUBABA_SYNC_STATE_PRUNED_SOMERSAULT ||
               state == DEKUBABA_SYNC_STATE_SHRINK_DIE || state == DEKUBABA_SYNC_STATE_DEAD_STICK_DROP;
    }
    if (actor->id == ACTOR_EN_KAREBABA) {
        return state == KAREBABA_SYNC_STATE_DYING || state == KAREBABA_SYNC_STATE_DEAD_ITEM_DROP;
    }
    return false;
}

u32 Anchor::GetActorRuntimeState(const Actor* actor) {
    if (actor->id == ACTOR_EN_DEKUBABA) {
        return GetEnDekubabaRuntimeState((const EnDekubaba*)actor);
    }
    if (actor->id == ACTOR_EN_KAREBABA) {
        return GetEnKarebabaRuntimeState((const EnKarebaba*)actor);
    }
    if (actor->id != ACTOR_EN_KUSA) {
        return KUSA_SYNC_STATE_NONE;
    }

    const EnKusa* enKusa = (const EnKusa*)actor;

    if (enKusa->actionFunc == EnKusa_WaitObject) {
        return KUSA_SYNC_STATE_NONE;
    }
    if (enKusa->actionFunc == EnKusa_CutWaitRegrow) {
        return KUSA_SYNC_STATE_CUT_WAIT_REGROW;
    }
    if (enKusa->actionFunc == EnKusa_LiftedUp || enKusa->actionFunc == EnKusa_Fall) {
        return KUSA_SYNC_STATE_CARRIED_OR_FALLING;
    }
    if (enKusa->actionFunc == EnKusa_DoNothing) {
        return (actor->flags & ACTOR_FLAG_GRASS_DESTROYED) != 0 ? KUSA_SYNC_STATE_CUT_NO_REGROW
                                                                : KUSA_SYNC_STATE_CARRIED_OR_FALLING;
    }
    if (enKusa->actionFunc == EnKusa_UprootedWaitRegrow) {
        return KUSA_SYNC_STATE_UPROOTED_WAIT_REGROW;
    }
    if (enKusa->actionFunc == EnKusa_Regrow) {
        return KUSA_SYNC_STATE_REGROW;
    }

    return KUSA_SYNC_STATE_INTACT;
}

static void ApplyEnKusaRuntimeState(EnKusa* enKusa, u32 state) {
    // WaitObject is part of local object loading. Leave it alone; a later heartbeat can
    // converge the actor after its object bank is ready.
    if (enKusa->actionFunc == EnKusa_WaitObject) {
        return;
    }

    switch (state) {
        case KUSA_SYNC_STATE_INTACT:
            if (enKusa->actionFunc != EnKusa_Main) {
                EnKusa_SetupMain(enKusa);
            }
            break;
        case KUSA_SYNC_STATE_CUT_WAIT_REGROW:
            if (enKusa->actionFunc != EnKusa_CutWaitRegrow) {
                EnKusa_SetupAction(enKusa, EnKusa_CutWaitRegrow);
            }
            break;
        case KUSA_SYNC_STATE_CUT_NO_REGROW:
        case KUSA_SYNC_STATE_CARRIED_OR_FALLING:
            if (enKusa->actionFunc != EnKusa_DoNothing) {
                EnKusa_SetupAction(enKusa, EnKusa_DoNothing);
            }
            break;
        case KUSA_SYNC_STATE_UPROOTED_WAIT_REGROW:
            if (enKusa->actionFunc != EnKusa_UprootedWaitRegrow) {
                EnKusa_SetupUprootedWaitRegrow(enKusa);
            }
            break;
        case KUSA_SYNC_STATE_REGROW:
            if (enKusa->actionFunc != EnKusa_Regrow) {
                EnKusa_SetupRegrow(enKusa);
            }
            break;
    }
}

static s16 GetActorRuntimeTimer(const Actor* actor) {
    if (actor->id == ACTOR_EN_KUSA) {
        return ((const EnKusa*)actor)->timer;
    }
    if (actor->id == ACTOR_EN_DEKUBABA) {
        return ((const EnDekubaba*)actor)->timer;
    }
    if (actor->id == ACTOR_EN_KAREBABA) {
        return actor->params;
    }
    return 0;
}

s16 Anchor::GetActorSpawnParams(Actor* actor) {
    AnchorActorSyncData* sync = ObjectExtension::GetInstance().Get<AnchorActorSyncData>(actor);
    return sync != nullptr ? sync->spawnParams : actor->params;
}

static bool GetActorSpawnedAtRuntime(Actor* actor) {
    AnchorActorSyncData* sync = ObjectExtension::GetInstance().Get<AnchorActorSyncData>(actor);
    return sync != nullptr ? sync->spawnedAtRuntime : true;
}

static bool HasPlayerInScene() {
    for (auto& [clientId, client] : Anchor::Instance->clients) {
        if (client.sceneNum == gPlayState->sceneNum && client.online && client.isSaveLoaded && !client.self) {
            return true;
        }
    }

    return false;
}

static void SendToClientsInScene(nlohmann::json& payload) {
    for (auto& [clientId, client] : Anchor::Instance->clients) {
        if (client.sceneNum == gPlayState->sceneNum && client.online && client.isSaveLoaded && !client.self) {
            payload["targetClientId"] = clientId;
            Anchor::Instance->SendJsonToRemote(payload);
        }
    }
}

void Anchor::SendPacket_ActorState(Actor* actor, Vec3f spawnPos) {
    if (!IsSaveLoaded() || !HasPlayerInScene()) {
        return;
    }

    nlohmann::json payload;

    payload["type"] = ACTOR_STATE;
    payload["sceneNum"] = gPlayState->sceneNum;
    payload["roomNum"] = actor->room >= 0 ? (s32)actor->room : (s32)gPlayState->roomCtx.curRoom.num;
    payload["actorId"] = actor->id;
    payload["params"] = Anchor::GetActorSpawnParams(actor);
    payload["spawnPos"] = spawnPos;
    payload["runtimeSpawn"] = GetActorSpawnedAtRuntime(actor);
    payload["pos"] = actor->world.pos;
    payload["rot"] = actor->world.rot;

    bool syncCombatState = SyncsActorCombatState(actor);

    if (HasActorRuntimeState(actor) || syncCombatState) {
        payload["scale"] = actor->scale;
        payload["shapeRot"] = actor->shape.rot;
    }

    if (HasActorRuntimeState(actor)) {
        payload["runtimeState"] = GetActorRuntimeState(actor);
        payload["runtimeTimer"] = GetActorRuntimeTimer(actor);

        if (actor->id == ACTOR_EN_KUSA) {
            payload["grassDestroyed"] = (actor->flags & ACTOR_FLAG_GRASS_DESTROYED) != 0;
        } else if (actor->id == ACTOR_EN_DEKUBABA) {
            EnDekubaba* enDekubaba = (EnDekubaba*)actor;
            payload["stemAngles"] = { enDekubaba->stemSectionAngle[0], enDekubaba->stemSectionAngle[1],
                                      enDekubaba->stemSectionAngle[2] };
            payload["targetSwayAngle"] = enDekubaba->targetSwayAngle;
            payload["dropFlag"] = actor->dropFlag;
            payload["animFrame"] = enDekubaba->skelAnime.curFrame;
            payload["animSpeed"] = enDekubaba->skelAnime.playSpeed;
        } else if (actor->id == ACTOR_EN_KAREBABA) {
            EnKarebaba* enKarebaba = (EnKarebaba*)actor;
            payload["runtimeParams"] = actor->params;
            payload["animFrame"] = enKarebaba->skelAnime.curFrame;
            payload["animSpeed"] = enKarebaba->skelAnime.playSpeed;
        }
    }

    if (syncCombatState) {
        payload["health"] = actor->colChkInfo.health;
        payload["velocity"] = actor->velocity;
        payload["speedXZ"] = actor->speedXZ;

        if (actor->id == ACTOR_EN_SW) {
            EnSw* enSw = (EnSw*)actor;
            payload["animFrame"] = enSw->skelAnime.curFrame;
            payload["animSpeed"] = enSw->skelAnime.playSpeed;
            payload["invulnerabilityTimer"] = enSw->unk_392;
        }
    }

    payload["quiet"] = true;

    SendToClientsInScene(payload);
}

void Anchor::SendPacket_ActorDespawn(Actor* actor, Vec3f spawnPos) {
    if (!IsSaveLoaded() || !HasPlayerInScene()) {
        return;
    }

    nlohmann::json payload;

    payload["type"] = ACTOR_STATE;
    payload["despawn"] = true;
    payload["sceneNum"] = gPlayState->sceneNum;
    payload["roomNum"] = actor->room >= 0 ? (s32)actor->room : (s32)gPlayState->roomCtx.curRoom.num;
    payload["actorId"] = actor->id;
    payload["params"] = Anchor::GetActorSpawnParams(actor);
    payload["spawnPos"] = spawnPos;
    payload["quiet"] = true;

    SendToClientsInScene(payload);
}

Actor* Anchor::FindSyncedActor(s16 actorId, s16 params, Vec3f spawnPos) {
    for (s32 i = 0; i < ACTORCAT_MAX; i++) {
        Actor* actor = gPlayState->actorCtx.actorLists[i].head;

        while (actor != nullptr) {
            if (actor->id == actorId) {
                AnchorActorSyncData* sync =
                    ObjectExtension::GetInstance().Get<AnchorActorSyncData>(actor);
                s16 keyParams = sync != nullptr ? sync->spawnParams : actor->params;
                Vec3f key = sync != nullptr ? sync->spawnPos : actor->home.pos;

                if (keyParams == params && Math_Vec3f_DistXYZ(&key, &spawnPos) < 1.0f) {
                    return actor;
                }
            }
            actor = actor->next;
        }
    }

    return nullptr;
}

static void ApplySyncedCombatState(Actor* actor, nlohmann::json& payload) {
    if (payload.contains("health")) {
        u8 health = payload["health"].get<u8>();
        if (health < actor->colChkInfo.health) {
            actor->colChkInfo.health = health;
        }
    }
    if (payload.contains("velocity")) {
        actor->velocity = payload["velocity"].get<Vec3f>();
    }
    if (payload.contains("speedXZ")) {
        actor->speedXZ = payload["speedXZ"].get<f32>();
    }
    if (payload.contains("scale")) {
        actor->scale = payload["scale"].get<Vec3f>();
    }
    if (payload.contains("shapeRot")) {
        actor->shape.rot = payload["shapeRot"].get<Vec3s>();
    }
    if (actor->id == ACTOR_EN_SW) {
        EnSw* enSw = (EnSw*)actor;
        if (payload.contains("animFrame")) {
            enSw->skelAnime.curFrame = payload["animFrame"].get<f32>();
        }
        if (payload.contains("animSpeed")) {
            enSw->skelAnime.playSpeed = payload["animSpeed"].get<f32>();
        }
        if (payload.contains("invulnerabilityTimer")) {
            enSw->unk_392 = payload["invulnerabilityTimer"].get<s16>();
        }
    }
}

static void ApplySyncedRuntimeState(Actor* actor, nlohmann::json& payload) {
    if (!payload.contains("runtimeState")) {
        return;
    }

    u32 runtimeState = payload["runtimeState"].get<u32>();
    s16 runtimeTimer = payload.value("runtimeTimer", (s16)0);

    if (actor->id == ACTOR_EN_KUSA) {
        if (runtimeState != KUSA_SYNC_STATE_NONE) {
            ApplyEnKusaRuntimeState((EnKusa*)actor, runtimeState);
        }
        ((EnKusa*)actor)->timer = runtimeTimer;
        if (payload.contains("grassDestroyed")) {
            if (payload["grassDestroyed"].get<bool>()) {
                actor->flags |= ACTOR_FLAG_GRASS_DESTROYED;
            } else {
                actor->flags &= ~ACTOR_FLAG_GRASS_DESTROYED;
            }
        }
    } else if (actor->id == ACTOR_EN_DEKUBABA) {
        EnDekubaba* enDekubaba = (EnDekubaba*)actor;
        if (runtimeState != DEKUBABA_SYNC_STATE_NONE) {
            ApplyEnDekubabaRuntimeState(enDekubaba, runtimeState, runtimeTimer);
        }
        enDekubaba->timer = runtimeTimer;
        if (payload.contains("stemAngles") && payload["stemAngles"].is_array() && payload["stemAngles"].size() >= 3) {
            for (s32 i = 0; i < 3; i++) {
                enDekubaba->stemSectionAngle[i] = payload["stemAngles"][i].get<s16>();
            }
        }
        if (payload.contains("targetSwayAngle")) {
            enDekubaba->targetSwayAngle = payload["targetSwayAngle"].get<s16>();
        }
        if (payload.contains("dropFlag")) {
            actor->dropFlag = payload["dropFlag"].get<u8>();
        }
        if (payload.contains("animFrame")) {
            enDekubaba->skelAnime.curFrame = payload["animFrame"].get<f32>();
        }
        if (payload.contains("animSpeed")) {
            enDekubaba->skelAnime.playSpeed = payload["animSpeed"].get<f32>();
        }
    } else if (actor->id == ACTOR_EN_KAREBABA) {
        EnKarebaba* enKarebaba = (EnKarebaba*)actor;
        if (runtimeState != KAREBABA_SYNC_STATE_NONE) {
            ApplyEnKarebabaRuntimeState(enKarebaba, runtimeState);
        }
        if (payload.contains("runtimeParams")) {
            actor->params = payload["runtimeParams"].get<s16>();
        } else {
            actor->params = runtimeTimer;
        }
        if (payload.contains("animFrame")) {
            enKarebaba->skelAnime.curFrame = payload["animFrame"].get<f32>();
        }
        if (payload.contains("animSpeed")) {
            enKarebaba->skelAnime.playSpeed = payload["animSpeed"].get<f32>();
        }
    }
}

void Anchor::HandlePacket_ActorState(nlohmann::json payload) {
    if (!IsSaveLoaded()) {
        return;
    }

    if (payload.value("sceneNum", (s16)SCENE_ID_MAX) != gPlayState->sceneNum) {
        return;
    }

    s16 actorId = payload.value("actorId", (s16)0);
    s16 params = payload.value("params", (s16)0);
    s8 roomNum = payload.value("roomNum", (s8)-1);
    Vec3f spawnPos = payload.value("spawnPos", Vec3f{ 0 });

    if (payload.value("despawn", false)) {
        Actor* actor = Anchor::FindSyncedActor(actorId, params, spawnPos);

        if (actor != nullptr) {
            // Mark so our own OnActorKill hook doesn't echo the despawn back. A frame
            // stamp can't be used here since the position heartbeat keeps it fresh,
            // which would also suppress legitimate local kills
            isApplyingRemoteDespawn = true;
            Actor_Kill(actor);
            isApplyingRemoteDespawn = false;
        }
        return;
    }

    Vec3f pos = payload.value("pos", Vec3f{ 0 });
    Vec3s rot = payload.value("rot", Vec3s{ 0 });

    Actor* actor = Anchor::FindSyncedActor(actorId, params, spawnPos);

    // The actor may not exist locally if it was spawned at runtime on the remote client
    // (e.g. item drops, blocks spawned by Obj_Makeoshihiki). Spawn it if its room is
    // currently loaded, positioned at its original spawn position so the
    // AnchorActorSyncData identity stays consistent
    if (actor == nullptr) {
        const AnchorSyncedActorConfig* config = GetSyncedActorConfig(actorId);
        if (config != nullptr && config->broadcastSpawn && payload.value("runtimeSpawn", true) &&
            roomNum == gPlayState->roomCtx.curRoom.num) {
            isSpawningRemoteActor = true;
            actor = Actor_Spawn(&gPlayState->actorCtx, gPlayState, actorId, spawnPos.x, spawnPos.y, spawnPos.z,
                                rot.x, rot.y, rot.z, params);
            isSpawningRemoteActor = false;
        }
    }

    if (actor == nullptr) {
        return;
    }

    bool ignoreTransform = UsesActorSyncAuthority(actor) && IsActorSyncBroadcaster(actor->room);

    ApplySyncedCombatState(actor, payload);
    ApplySyncedRuntimeState(actor, payload);

    AnchorActorSyncData* sync = ObjectExtension::GetInstance().Get<AnchorActorSyncData>(actor);
    if (sync != nullptr && payload.contains("runtimeState")) {
        sync->lastBroadcastActorState = payload["runtimeState"].get<u32>();
    }
    if (sync != nullptr && payload.contains("health")) {
        sync->lastBroadcastHealth = payload["health"].get<u8>();
    }
    if (sync != nullptr) {
        sync->lastBroadcastScale = actor->scale;
        sync->lastBroadcastShapeRot = actor->shape.rot;
    }

    // For authority-synced actors only the room broadcaster's simulation is applied. If
    // that's us, ignore remote positions so their stream doesn't fight our simulation.
    // Combat/runtime state was still applied above because local hits can originate on
    // any client.
    if (ignoreTransform) {
        return;
    }

    actor->world.pos = pos;
    actor->prevPos = pos;
    actor->world.rot = rot;
    actor->shape.rot = rot;

    // Most actors treat home.pos as immutable spawn/anchor data. In particular Deku
    // Babas store their root there while world.pos is the moving head, and wall
    // skulltulas use it as the point they crawl back to. Only push blocks use home as
    // movable position state, so only those may have it overwritten by the stream.
    if (actor->id == ACTOR_OBJ_OSHIHIKI) {
        actor->home.pos = pos;
        actor->home.rot = rot;
    }
    if (payload.contains("shapeRot")) {
        actor->shape.rot = payload["shapeRot"].get<Vec3s>();
    }

    if (sync != nullptr) {
        sync->lastBroadcastPos = pos;
        sync->lastBroadcastRot = rot;
        sync->lastBroadcastShapeRot = actor->shape.rot;
        sync->lastBroadcastScale = actor->scale;
        sync->remoteUpdateFrame = gPlayState->gameplayFrames;
    }
}

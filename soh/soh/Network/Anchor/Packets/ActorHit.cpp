#include <nlohmann/json.hpp>
#include <cstring>

#include "../Anchor.h"
#include "soh/Network/Anchor/JsonConversions.hpp"
#include "soh/ObjectExtension/ObjectExtension.h"
#include "soh/ActorDB.h"

extern "C" {
#include "macros.h"
#include "variables.h"
#include "functions.h"
extern PlayState* gPlayState;
ActorDBEntry* ActorDB_Retrieve(const int id);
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
        if (!client.self && client.online && client.isSaveLoaded && client.sceneNum == gPlayState->sceneNum) {
            payload["targetClientId"] = clientId;
            Anchor::Instance->SendJsonToRemote(payload);
        }
    }
}

static bool GetEmbeddedColliderOffsets(Actor* actor, Collider* collider, ColliderInfo* colliderInfo,
                                       u32* colliderOffset, u32* colliderInfoOffset) {
    ActorDBEntry* dbEntry = ActorDB_Retrieve(actor->id);
    uintptr_t actorAddress = (uintptr_t)actor;

    if (dbEntry == nullptr || !dbEntry->valid) {
        return false;
    }

    *colliderOffset = (u32)((uintptr_t)collider - actorAddress);
    *colliderInfoOffset = (u32)((uintptr_t)colliderInfo - actorAddress);

    return *colliderOffset >= sizeof(Actor) && *colliderOffset + sizeof(Collider) <= dbEntry->instanceSize &&
           *colliderInfoOffset >= sizeof(Actor) && *colliderInfoOffset + sizeof(ColliderInfo) <= dbEntry->instanceSize;
}

void Anchor::SendPacket_ActorHit(CollisionCheckHitEvent* hitEvent) {
    if (!IsSaveLoaded() || !HasPlayerInScene() || hitEvent == nullptr || hitEvent->actor == nullptr) {
        return;
    }

    Actor* actor = hitEvent->actor;
    AnchorActorSyncData* sync = ObjectExtension::GetInstance().Get<AnchorActorSyncData>(actor);

    if (sync == nullptr) {
        return;
    }

    u32 colliderOffset;
    u32 colliderInfoOffset;
    if (!GetEmbeddedColliderOffsets(actor, hitEvent->collider, hitEvent->colliderInfo, &colliderOffset,
                                    &colliderInfoOffset)) {
        return;
    }

    nlohmann::json payload;

    payload["type"] = ACTOR_HIT;
    payload["sceneNum"] = gPlayState->sceneNum;
    payload["roomNum"] = actor->room >= 0 ? (s32)actor->room : (s32)gPlayState->roomCtx.curRoom.num;
    payload["actorId"] = actor->id;
    payload["params"] = Anchor::GetActorSpawnParams(actor);
    payload["spawnPos"] = sync->spawnPos;
    payload["colliderOffset"] = colliderOffset;
    payload["colliderInfoOffset"] = colliderInfoOffset;
    payload["damage"] = hitEvent->damage;
    payload["damageEffect"] = hitEvent->damageEffect;
    payload["toucherEffect"] = hitEvent->toucherEffect;
    payload["toucherDamage"] = hitEvent->toucherDamage;
    payload["toucherDmgFlags"] = hitEvent->toucherDmgFlags;
    payload["hitPos"] = hitEvent->hitPos;
    payload["quiet"] = true;

    SendToClientsInScene(payload);
}

void Anchor::HandlePacket_ActorHit(nlohmann::json payload) {
    if (!IsSaveLoaded()) {
        return;
    }

    if (payload.value("clientId", (u32)0) == ownClientId ||
        payload.value("sceneNum", (s16)SCENE_ID_MAX) != gPlayState->sceneNum) {
        return;
    }

    s16 actorId = payload.value("actorId", (s16)0);
    s16 params = payload.value("params", (s16)0);
    Vec3f spawnPos = payload.value("spawnPos", Vec3f{ 0 });
    Actor* actor = Anchor::FindSyncedActor(actorId, params, spawnPos);

    if (actor == nullptr) {
        return;
    }

    AnchorActorSyncData* sync = ObjectExtension::GetInstance().Get<AnchorActorSyncData>(actor);
    ActorDBEntry* dbEntry = ActorDB_Retrieve(actor->id);

    if (sync == nullptr || dbEntry == nullptr || !dbEntry->valid) {
        return;
    }

    u32 colliderOffset = payload.value("colliderOffset", (u32)0);
    u32 colliderInfoOffset = payload.value("colliderInfoOffset", (u32)0);

    if (colliderOffset < sizeof(Actor) || colliderOffset + sizeof(Collider) > dbEntry->instanceSize ||
        colliderInfoOffset < sizeof(Actor) || colliderInfoOffset + sizeof(ColliderInfo) > dbEntry->instanceSize) {
        return;
    }

    Collider* hitCollider = (Collider*)((u8*)actor + colliderOffset);
    ColliderInfo* hitInfo = (ColliderInfo*)((u8*)actor + colliderInfoOffset);
    ColliderInfo* replicatedHitInfo = &sync->replicatedHitInfo;

    memset(replicatedHitInfo, 0, sizeof(ColliderInfo));
    replicatedHitInfo->toucher.dmgFlags = payload.value("toucherDmgFlags", (u32)0);
    replicatedHitInfo->toucher.effect = payload.value("toucherEffect", (u8)0);
    replicatedHitInfo->toucher.damage = payload.value("toucherDamage", (u8)0);
    replicatedHitInfo->toucherFlags |= TOUCH_HIT;

    hitInfo->acHitInfo = replicatedHitInfo;
    hitInfo->acHit = hitCollider;
    hitInfo->bumper.hitPos = payload.value("hitPos", Vec3s{ 0 });
    hitInfo->bumperFlags |= BUMP_HIT;

    hitCollider->acFlags |= AC_HIT;
    hitCollider->ac = &GET_PLAYER(gPlayState)->actor;
    actor->colChkInfo.acHitEffect = payload.value("toucherEffect", (u8)0);
}

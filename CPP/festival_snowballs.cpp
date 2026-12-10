#include "ScriptMgr.h"
#include "GameObjectAI.h"
#include "GameObject.h"
#include "Player.h"
#include "Item.h"
#include "Spell.h"
#include "SpellScript.h"
#include "SpellPackets.h"
#include "GameTime.h"
#include "SpellMgr.h"
#include "Unit.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "Group.h"
#include "Map.h"
#include "Log.h"
#include "Random.h"
#include "Chat.h"
#include "Config.h"
#include <chrono>
#include <map>
#include <vector>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <memory>

namespace Festival
{
using Clock = std::chrono::steady_clock;
using Time = Clock::time_point;
using namespace std::chrono_literals;
struct Cooldowns { Time shared{}; Time individual[3]{}; };
struct Flight { ObjectGuid caster, target; uint32 map, instance, kind; Position landing; Time due; };
std::map<ObjectGuid, Cooldowns> cooldowns;
enum class ControlPhase { Aura, Knockback, Tail };
struct ControlState
{
    ControlPhase phase;
    ObjectGuid caster;
    uint32 map, instance;
    Time earliestEnd, deadline;
    uint32 tailMs;
    uint32 auraId = 0;
    bool festivalPose = false;
};
std::map<ObjectGuid, ControlState> immunity;
std::vector<Flight> flights;
std::mutex stateMutex;
uint32 Option(char const* key, uint32 fallback, uint32 low, uint32 high)
{
    return static_cast<uint32>(std::clamp(sConfigMgr->GetIntDefault(key, static_cast<int>(fallback)), static_cast<int>(low), static_cast<int>(high)));
}
bool Diagnostics() { return sConfigMgr->GetBoolDefault("FestivalSnowballs.Diagnostics", false); }

bool ForbiddenMap(Player const* p)
{
    return p && (p->InBattleground() || p->InArena() || (p->IsInWorld() && p->GetMap()->IsBattlegroundOrArena()));
}
bool EligibleTarget(Player* p)
{
    return p && p->IsAlive() && !p->IsGameMaster() && !p->IsInFlight() && !p->IsFlying() && !p->GetVehicle();
}
bool Eligible(Player* p)
{
    return EligibleTarget(p) && !p->HasUnitState(UNIT_STATE_STUNNED);
}
bool SameRaid(Player* a, Player* b)
{
    return a && b && a != b && a->GetGroup() && a->GetGroup()->isRaidGroup() && a->GetGroup() == b->GetGroup();
}
// Observe the actual aura or movement state; never remove unrelated control.
bool UpdateControl(Player* p, ControlState& state, Time now)
{
    if (state.phase == ControlPhase::Tail)
        return state.deadline > now;
    bool valid = p && p->IsInWorld() && p->IsAlive() && p->GetMapId() == state.map && p->GetInstanceId() == state.instance;
    bool active = false;
    if (valid && state.phase == ControlPhase::Aura)
        active = p->GetAura(state.auraId, state.caster) != nullptr;
    else if (valid && state.phase == ControlPhase::Knockback)
        active = now < state.earliestEnd || p->HasUnitMovementFlag(MOVEMENTFLAG_FALLING) || p->HasUnitMovementFlag(MOVEMENTFLAG_FALLING_FAR);
    if (active && now < state.deadline) return true;
    if (active && Diagnostics())
        TC_LOG_INFO("server.loading", "Festival control observation timeout");
    if (valid && state.festivalPose && p->GetStandState() == UNIT_STAND_STATE_SLEEP)
        p->SetStandState(UNIT_STAND_STATE_STAND);
    state.festivalPose = false;
    state.phase = ControlPhase::Tail;
    state.deadline = now + std::chrono::milliseconds(state.tailMs);
    return state.tailMs != 0;
}
bool IsFestivalImmune(Player* p, Time now)
{
    auto it = immunity.find(p->GetGUID());
    if (it == immunity.end()) return false;
    if (it->second.map != p->GetMapId() || it->second.instance != p->GetInstanceId())
        return true; // old map owns the control record until its next update
    if (UpdateControl(p, it->second, now)) return true;
    immunity.erase(it);
    return false;
}
void Hit(Player* a, Player* b, uint32 kind, Time now)
{
    char const* reason = nullptr;
    if (!a || !b) reason = "missing player";
    else if (!a->IsInWorld() || !b->IsInWorld() || a->GetMap()!=b->GetMap()) reason = "different map or not in world";
    else if (ForbiddenMap(a) || ForbiddenMap(b)) reason = "forbidden map";
    else if (a == b) return;
    else if (!SameRaid(a,b)) reason = "not in same raid";
    else if (!EligibleTarget(b)) reason = "target not eligible";
    if (reason)
    {
        if (Diagnostics()) TC_LOG_INFO("server.loading", "Festival impact rejected kind={} reason={}", kind, reason);
        return;
    }
    bool blocked = IsFestivalImmune(b, now) || b->HasUnitState(UNIT_STATE_STUNNED);
    if (Diagnostics())
        TC_LOG_INFO("server.loading", "Festival hit caster={} target={} kind={} blocked={}", a->GetName(), b->GetName(), kind, blocked);
    if (blocked) return;
    if (kind == 1)
    {
        // Ballistic approximation: flight time ~ 2*v/g, g=19.2911 yd/s^2.
        float vertical = 4.0f;
        float horizontal = float(Option("FestivalSnowballs.KnockbackDistance",10,1,20)) * 19.2911f / (2.0f * vertical);
        b->KnockbackFrom(a->GetPositionX(), a->GetPositionY(), horizontal, vertical);
        immunity.insert_or_assign(b->GetGUID(), ControlState{ControlPhase::Knockback, a->GetGUID(), b->GetMapId(), b->GetInstanceId(), now+450ms, now+5s, Option("FestivalSnowballs.ImmunityTailMs",2000,0,30000)});
    }
    else
    {
        // Existing Knockdown (5164) or Stun (56); no global SpellInfo changes. Visual fall remains to be tested.
        uint32 auraId = kind == 0 ? 5164 : 56;
        if (b->HasAura(auraId)) return;
        if (Aura* aura = a->AddAura(auraId, b))
        {
            int32 duration = kind == 0 ? Option("FestivalSnowballs.KnockdownMs",2000,100,30000) : Option("FestivalSnowballs.StunMs",3000,100,30000);
            aura->SetMaxDuration(duration);
            aura->SetDuration(duration);
            // Cosmetic - Combat Knockdown Foe (42895), SpellVisual 9672, impact kit 8212.
            // Native visual-kit packet; no stand-state mutation or additional aura.
            if (kind == 0 && !b->IsMounted())
                b->SendPlaySpellVisualKit(8212, 0);
            bool pose = kind == 0 && sConfigMgr->GetBoolDefault("FestivalSnowballs.KnockdownPose", false) && b->GetStandState() == UNIT_STAND_STATE_STAND && !b->IsMounted();
            if (pose) b->SetStandState(UNIT_STAND_STATE_SLEEP);
            immunity.insert_or_assign(b->GetGUID(), ControlState{ControlPhase::Aura, a->GetGUID(), b->GetMapId(), b->GetInstanceId(), now, now+std::chrono::milliseconds(duration+1000), Option("FestivalSnowballs.ImmunityTailMs",2000,0,30000), auraId, pose});
        }
    }
}
class Update : public WorldScript
{
public:
    Update() : WorldScript("festival_snowballs_update") { }
    void OnStartup() override
    {
        TC_LOG_INFO("server.loading", "Festival RC1 Hotfix 06 Rev.2 candidate loaded: diagnostics={} throws={} unsafe_visual_setting_ignored={}", Diagnostics(), sConfigMgr->GetBoolDefault("FestivalSnowballs.EnableExperimentalThrows", false), sConfigMgr->GetBoolDefault("FestivalSnowballs.ExperimentalVisualPackets", false));
    }
    // World tick touches only value-type cooldown records, never map objects.
    void OnUpdate(uint32) override
    {
        std::lock_guard lock(stateMutex);
        auto now = Clock::now();
        std::erase_if(cooldowns, [now](auto const& x){ auto const& c=x.second; return c.shared<=now && c.individual[0]<=now && c.individual[1]<=now && c.individual[2]<=now; });
    }
    void OnAnyMapDestroy(Map* map) override
    {
        std::lock_guard lock(stateMutex);
        std::erase_if(flights, [map](Flight const& f){ return f.map==map->GetId() && f.instance==map->GetInstanceId(); });
        std::erase_if(immunity, [map](auto const& x){ return x.second.map==map->GetId() && x.second.instance==map->GetInstanceId(); });
    }
    void OnAnyMapUpdate(Map* map, uint32) override
    {
        std::lock_guard lock(stateMutex);
        auto now = Clock::now();
        auto findLocal = [map](ObjectGuid guid) -> Player*
        {
            for (auto const& ref : map->GetPlayers())
                if (Player* p = ref.GetSource(); p && p->GetGUID()==guid && p->IsInWorld() && p->GetMap()==map)
                    return p;
            return nullptr;
        };
        for (auto it = flights.begin(); it != flights.end();)
        {
            if (it->map != map->GetId() || it->instance != map->GetInstanceId() || it->due > now) { ++it; continue; }
            Flight f = *it; it = flights.erase(it);
            if (Diagnostics()) TC_LOG_INFO("server.loading", "Festival impact kind={} map={}", f.kind, f.map);
            Player* a = findLocal(f.caster);
            if (!a || ForbiddenMap(a)) { if (Diagnostics()) TC_LOG_INFO("server.loading", "Festival impact rejected: caster unavailable or forbidden map"); continue; }
            if (f.kind == 2)
            {
                for (auto const& ref : map->GetPlayers())
                    if (Player* b = ref.GetSource(); b && b->IsInWorld() && b->GetMap()==map && b->GetExactDist(f.landing) <= float(Option("FestivalSnowballs.HugeRadius",5,1,30)))
                        Hit(a,b,f.kind,now);
            }
            else if (Player* b = findLocal(f.target))
                Hit(a,b,f.kind,now);
            else if (Diagnostics()) TC_LOG_INFO("server.loading", "Festival impact: target not found on map");
        }
        for (auto it = immunity.begin(); it != immunity.end();)
        {
            if (it->second.map != map->GetId() || it->second.instance != map->GetInstanceId()) { ++it; continue; }
            if (!UpdateControl(findLocal(it->first), it->second, now)) it = immunity.erase(it);
            else ++it;
        }
    }
};
class Throw : public SpellScript
{
public:
    PrepareSpellScript(Throw);
    bool Process(Player* p, Item* item, SpellCastTargets const& targets, bool commit)
    {
        if (!p || !item) return true;
        uint32 kind = item->GetEntry()-900001;
        if (kind > 2) return true;
        auto reject = [&](char const* reason)
        {
            ChatHandler(p->GetSession()).SendSysMessage(reason);
            if (Diagnostics()) TC_LOG_INFO("server.loading", "Festival reject caster={} kind={} reason={}", p->GetName(), kind, reason);
            return true;
        };
        if (Diagnostics()) TC_LOG_INFO("server.loading", "Festival attempt caster={} kind={} mask={} destination={}", p->GetName(), kind, uint32(targets.GetTargetMask()), targets.HasDst());
        if (ForbiddenMap(p)) return reject("Festival: battleground or arena.");
        if (!sConfigMgr->GetBoolDefault("FestivalSnowballs.EnableExperimentalThrows", false)) return reject("Festival: throws disabled.");
        if (!Eligible(p) || !p->IsInWorld()) return reject("Festival: caster not eligible (GM, dead, flying, vehicle or stunned).");
        if (item->IsInTrade() || p->GetItemByPos(item->GetBagSlot(), item->GetSlot()) != item || !item->GetCount()) return reject("Festival: invalid inventory item.");
        std::lock_guard lock(stateMutex);
        auto now=Clock::now();
        auto const existing = cooldowns.find(p->GetGUID());
        if (existing != cooldowns.end() && (existing->second.shared>now || existing->second.individual[kind]>now))
        {
            auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(std::max(existing->second.shared, existing->second.individual[kind])-now).count();
            if (Diagnostics()) TC_LOG_INFO("server.loading", "Festival cooldown remaining_ms={}", remaining);
            return reject("Festival snowball is on cooldown.");
        }
        Unit* target=targets.GetUnitTarget(); Position pos;
        if (kind==2)
        {
            if (!targets.HasDst()) return reject("Festival Huge Snowball: missing ground destination.");
            pos.Relocate(*targets.GetDstPos());
            if (Diagnostics() && commit)
                TC_LOG_INFO("server.loading", "Festival huge destination x={} y={} z={} caster_x={} caster_y={} caster_z={}", pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ(), p->GetPositionX(), p->GetPositionY(), p->GetPositionZ());
            if (!std::isfinite(pos.GetPositionX()) || !std::isfinite(pos.GetPositionY()) || !std::isfinite(pos.GetPositionZ())) return reject("Festival: invalid ground coordinates.");
            if (!p->IsWithinLOS(pos.GetPositionX(),pos.GetPositionY(),pos.GetPositionZ(), LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::M2)) return reject("Festival: ground destination not in line of sight.");
        }
        else
        {
            if (!target) return reject("Festival: no unit target received.");
            if (target==p || !target->IsAlive() || target->GetMap()!=p->GetMap()) return reject("Festival: invalid unit target.");
            if (!p->IsWithinLOSInMap(target)) return reject("Festival: unit not in line of sight.");
            if (Player* victim = target->ToPlayer(); victim && (!EligibleTarget(victim) || ForbiddenMap(victim))) return reject("Festival: target player not eligible.");
            pos.Relocate(*target);
        }
        float dist=p->GetExactDist(pos);
        if (!std::isfinite(dist) || dist>float(Option("FestivalSnowballs.Range",30,1,100))) return reject("Festival snowball: target is out of range.");
        float speed=kind==0?Option("FestivalSnowballs.NormalSpeed",30,1,100):kind==1?Option("FestivalSnowballs.HardpackedSpeed",40,1,100):Option("FestivalSnowballs.HugeSpeed",15,1,100);
        if (!commit) return false;
        flights.push_back({p->GetGUID(),target?target->GetGUID():ObjectGuid::Empty,p->GetMapId(),p->GetInstanceId(),kind,pos,now+std::chrono::milliseconds(int64(dist/speed*1000))});
        auto& cd = cooldowns[p->GetGUID()];
        cd.shared=now+std::chrono::milliseconds(Option("FestivalSnowballs.SharedCooldownMs",1000,0,60000));
        cd.individual[kind]=now+std::chrono::milliseconds(kind==0?Option("FestivalSnowballs.NormalCooldownMs",1000,0,60000):kind==1?Option("FestivalSnowballs.HardpackedCooldownMs",3000,0,60000):Option("FestivalSnowballs.HugeCooldownMs",5000,0,60000));
        if (Diagnostics()) TC_LOG_INFO("server.loading", "Festival launch caster={} kind={} distance={} speed={}",p->GetName(),kind,dist,speed);
        if (Diagnostics()) TC_LOG_INFO("server.loading", "Festival cooldown armed kind={} duration_ms={}", kind, std::chrono::duration_cast<std::chrono::milliseconds>(cd.individual[kind]-now).count());
        return false;
    }
    SpellCastResult Check() { return Process(GetCaster()->ToPlayer(), GetCastItem(), GetSpell()->m_targets, false) ? SPELL_FAILED_BAD_TARGETS : SPELL_CAST_OK; }
    void Launch() { Process(GetCaster()->ToPlayer(), GetCastItem(), GetSpell()->m_targets, true); }
    void Register() override { OnCheckCast += SpellCheckCastFn(Throw::Check); OnCast += SpellCastFn(Throw::Launch); }

};
struct Pile : GameObjectAI
{
    explicit Pile(GameObject* go):GameObjectAI(go){}
    bool collected=false;
    void Reset() override { collected=false; }
    bool OnGossipHello(Player* p) override
    {
        if (collected || !Eligible(p) || ForbiddenMap(p)) return true;
        uint32 low=Option("FestivalSnowballs.LootMin",3,1,200);
        uint32 high=Option("FestivalSnowballs.LootMax",5,low,200);
        uint32 counts[]={urand(low,high),urand(1,100)<=Option("FestivalSnowballs.HardpackedChance",30,0,100)?urand(low,high):0,urand(1,100)<=Option("FestivalSnowballs.HugeChance",10,0,100)?urand(low,high):0};
        // Use the core's batch inventory simulation before changing inventory.
        std::unique_ptr<Item> probes[3];
        Item* batch[3] = {};
        for (uint32 i=0;i<3;++i)
        {
            if (!counts[i]) continue;
            probes[i].reset(Item::CreateItem(900001+i,counts[i],p));
            if (!probes[i]) return true;
            batch[i]=probes[i].get();
        }
        uint32 limitCategory=0;
        if (p->CanStoreItems(batch,3,&limitCategory)!=EQUIP_ERR_OK)
        {
            ChatHandler(p->GetSession()).SendSysMessage("Festival pile: not enough inventory space.");
            return true;
        }
        // Inventory changes occur in the player's normal interaction context.
        // Delay reward notifications until the entire batch has succeeded.
        collected=true;
        uint32 before[3] = {}, added[3] = {};
        Item* granted[3] = {};
        bool success=true;
        for (uint32 i=0;i<3;++i) before[i]=p->GetItemCount(900001+i);
        for (uint32 i=0;i<3;++i)
        {
            if (!counts[i]) continue;
            ItemPosCountVec dest;
            if (p->CanStoreNewItem(NULL_BAG,NULL_SLOT,dest,900001+i,counts[i])==EQUIP_ERR_OK)
                granted[i]=p->StoreNewItem(dest,900001+i,true);
            uint32 after=p->GetItemCount(900001+i);
            added[i]=after>before[i]?after-before[i]:0;
            if (!granted[i] || added[i]!=counts[i]) { success=false; break; }
        }
        if (!success)
        {
            bool restored=true;
            for (uint32 i=0;i<3;++i)
            {
                if (added[i]) p->DestroyItemCount(900001+i,added[i],true);
                if (p->GetItemCount(900001+i)!=before[i]) restored=false;
            }
            TC_LOG_ERROR("server.loading", "Festival pile: grant failed for {}; rollback restored counts={}",p->GetName(),restored);
            ChatHandler(p->GetSession()).SendSysMessage("Festival pile: reward could not be granted.");
            if (restored) { collected=false; return true; }
            // If compensation fails, consume the pile to prevent repeated grants.
        }
        else
            for (uint32 i=0;i<3;++i)
                if (granted[i]) p->SendNewItem(granted[i],counts[i],true,false);
        uint32 minRespawn=Option("FestivalSnowballs.RespawnMin",2,1,3600);
        uint32 maxRespawn=Option("FestivalSnowballs.RespawnMax",10,minRespawn,3600);
        uint32 respawn=urand(minRespawn,maxRespawn);
        if (Diagnostics()) TC_LOG_INFO("server.loading", "Festival pile collected by {}: normal={} hardpacked={} huge={} respawn={}",p->GetName(),counts[0],counts[1],counts[2],respawn);
        me->DespawnOrUnsummon(Milliseconds(0),Seconds(respawn));
        return true;
    }
};
class PileScript : public GameObjectScript
{
public:
    PileScript():GameObjectScript("go_festival_snow_pile"){}
    GameObjectAI* GetAI(GameObject* go) const override { return new Pile(go); }
};
void RegisterThrow() { RegisterSpellScript(Throw); }
}
void AddSC_festival_snowballs()
{
    Festival::RegisterThrow(); new Festival::Update(); new Festival::PileScript();
}

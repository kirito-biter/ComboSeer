// 圣光格劳瑞（神谕 4004）魂印 2532 —— 神圣之霆 / 荣光之裁（精灵王线，2026-09-24）
//
// 官方全文（effect_icon 2121 / effect 2532）：
//   自身登场时，获得1道神圣之霆，然后自身每有1层神圣之霆为对手附加1层荣光之裁、
//   对手下1次使用攻击技能时将对手所处的异常状态转化为回合数三倍的麻痹、
//   对手下1次使用属性技能时令对手麻痹一回合、对手下1个未使用技能的当回合结束时
//   令对手下回合攻击技能先制无法高于0
//   | 战斗阶段结束时，若自身体力高于最大体力的1/2则下次攻击造成的伤害提升50%，
//   若自身体力低于最大体力的1/2则令对手麻痹，然后若当回合对手免疫过或自身受到过麻痹状态，
//   则当回合结束后解除自身所处的异常状态并消除对手的回合类效果与能力提升状态
//   | （boss无效）
//
// 荣光之裁（语料 idx=19）：绑定对手，持有者有免疫攻击效果则消耗 1 层令其失效、
// **视为不处于异常**（K6 遮蔽，只影响插件条件查询面）。
// 霆的获得量与裁层数分别按 effect_des 546、547 处理。
#include "common.h"
#include "../add04_display.h"
#include "../gelaorui_runtime.h"

namespace {

constexpr int kMark = 2532;

inline bool onstage_2532(BattleContext* ctx, int owner) {
    return ctx->on_stage[owner] >= 0 && ctx->on_stage[owner] < 6
        && ctx->getPet(owner).soulMark.id == kMark;
}

// 2551 的登记值：击败后还没等到对方下一只登场。登场后换成那一只的在场编号。
constexpr int kGlaNextFoe = -1;
inline bool gla_foe_hit_sealed(BattleContext* c, int owner) {
    const auto& mem = c->getPet(owner).on_stage_storage;
    auto it = mem.find(2532042);
    return it != mem.end() && any_int_or(it->second) == c->watcher_valid_id[1 - owner];
}

// 对手使用技能时结清登场监视，早于这次技能自身的效果。
// 1619 整招替换会先后发两次使用事件，只认实际打出的那一招。
void gla_trap_on_use(BattleContext* ctx, int owner, const BattleEvent& e) {
    const int opp = 1 - owner;
    const bool attribute = ctx->ws.skill_type_view[opp] == static_cast<int>(SkillType::Attribute);
    if (e.used_attribute != attribute) return;
    const int trap = (attribute ? kGlaPubTrapAttr : kGlaPubTrapAttack) + opp;
    if (gla_pub_get(ctx->plugin_storage, trap) <= 0) return;
    gla_pub_set(ctx->plugin_storage, trap, 0);
    constexpr int paralysis = static_cast<int>(AbnormalStatusId::Paralysis);
    if (attribute) {
        // 本回合的扣减会吃掉 1 回合，多给 1 才剩下“一回合”。
        g_core->apply_anomaly(ctx, opp, paralysis, 2, owner);
        return;
    }
    // 读原始回合数：荣光之裁只让对手自己“视为不处于异常”，不挡这里的转化。
    // effect_des 310：转化不是附加，不吃免疫、反弹和抗性。
    int longest = 0;
    for (int id = 0; id <= kOfficialAbnormalStatusMaxId; ++id) {
        if (id == paralysis) continue;
        const int left = g_core->get_abnormal_status_end_round(ctx, opp, id) - ctx->roundCount;
        if (left <= 0) continue;
        longest = std::max(longest, left);
        g_core->set_abnormal_status_end_round(ctx, opp, id, ctx->roundCount);
    }
    if (longest > 0) {
        const int end = std::max(ctx->roundCount + longest * 3,
                                 g_core->get_abnormal_status_end_round(ctx, opp, paralysis));
        g_core->set_abnormal_status_end_round(ctx, opp, paralysis, end);
    }
}

// 对手下1个未使用技能的当回合结束时：换宠、嗑药、空过、被控都算没用技能。
void gla_trap_idle(BattleContext* ctx, int owner) {
    const int opp = 1 - owner;
    const int trap = kGlaPubTrapIdle + opp;
    if (ctx->skill_use_seq[opp] > ctx->ws.skill_use_seq_round_start[opp]
        || gla_pub_get(ctx->plugin_storage, trap) <= 0) return;
    gla_pub_set(ctx->plugin_storage, kGlaPubIdleUntil + opp, ctx->roundCount + 1);
    gla_pub_set(ctx->plugin_storage, trap, 0);
}

EffectResult gla_on_enter(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1) {
        return EffectResult::kOk;
    }
    // early 节点防双跑守卫：开局 early（activate）+ 桶执行各跑一次，on_stage_storage
    // 下场即清 → 每次登场恰好执行一次（+1 霆/弹控武装不幂等，必须挡）。
    auto& presence = ctx->getPet(owner).on_stage_storage;
    constexpr int kPresenceKey = kMark * 100 + 94;
    if (presence.count(kPresenceKey)) {
        return EffectResult::kOk;
    }
    presence[kPresenceKey] = true;
    auto& mem=ctx->getPet(owner).soulmark_storage;
    int add=1+any_int_or(mem[2532041]);
    int ting=std::min(6,gla_pub_get(ctx->plugin_storage,kGlaPubTing+owner)+add);
    gla_pub_set(ctx->plugin_storage,kGlaPubTing+owner,ting);
    gla_cai_set(g_core,ctx,1-owner,std::min(3,gla_cai_get(g_core,ctx,1-owner)+ting));
    // 2532 格劳瑞篇②：对手的抗性免疫也算免麻。只认原异常，不能据通用抵抗图标猜。
    for(auto type:{EventType::EVENT_ANOMALY_IMMUNED, EventType::EVENT_ANOMALY_RESISTED,
                   EventType::EVENT_ANOMALY_APPLIED}){
        ctx->event_center_.register_watcher(type,owner,ctx->roundCount,0,false,
            [owner](BattleContext* b,const BattleEvent& e){
                if(e.amount!=int(AbnormalStatusId::Paralysis))return;
                if((e.type!=EventType::EVENT_ANOMALY_APPLIED&&e.target==1-owner)||
                   (e.type==EventType::EVENT_ANOMALY_APPLIED&&e.target==owner))
                    b->ws.gla_parity_flag[owner]=true;
            },WatcherScope::ON_STAGE,ctx->watcher_valid_id[owner]);
    }

    // ② 弹控三条武装（2026-09-25 遗留批）："对手下1次…"——每次登场（重新）武装。
    //    前两条在对手使用技能时结算（gla_trap_on_use），第三条在 ROUND_END 结算。
    gla_pub_set(ctx->plugin_storage, kGlaPubTrapAttack + 1 - owner, 1);
    gla_pub_set(ctx->plugin_storage, kGlaPubTrapAttr + 1 - owner, 1);
    gla_pub_set(ctx->plugin_storage, kGlaPubTrapIdle + 1 - owner, 1);

    ctx->event_center_.register_watcher(EventType::EVENT_SKILL_USED,owner,ctx->roundCount,0,false,
        [owner](BattleContext* b,const BattleEvent& e){if(e.actor==1-owner)gla_trap_on_use(b,owner,e);},
        WatcherScope::ON_STAGE,ctx->watcher_valid_id[owner]);
    // 2551 只管击败后对方登场的下一只，那只下场就结束。
    ctx->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,owner,ctx->roundCount,0,false,
        [owner](BattleContext* b,const BattleEvent& e){
            if(e.actor!=1-owner)return;
            auto& mem=b->getPet(owner).on_stage_storage;
            auto it=mem.find(2532042);
            if(it==mem.end())return;
            if(any_int_or(it->second)==kGlaNextFoe)it->second=b->watcher_valid_id[1-owner];
            else mem.erase(it);
        },WatcherScope::ON_STAGE,ctx->watcher_valid_id[owner]);

    // 荣光之裁×盔精确化（2026-09-25）：**遮蔽标记票**（ARMOR_SUPPRESS）——开局授一次；
    // 消费通道 = notify 遮蔽命中时发 blocked=false 事件（grant_id=本标记），下方 watcher
    // 按 grant_id 精确匹配后自扣裁层（idx=19"有免疫攻击效果才消耗"由 condition 现场保证）。
    // 旧 MOVE_RIGHT 穿透凭证线删除：遮蔽是持有方 debuff，任何攻击者都受益，不再限格劳瑞。
    auto& storage = ctx->getPet(owner).soulmark_storage;
    constexpr int kMarkerKey = kMark * 100 + 93;
    const int opp = 1 - owner;
    // 547 的层数属于原持有者。切换时保存旧槽，换回或补位时恢复新槽。
    // 全队只挂一个搬运监听，魂印持有者自己下场后也要保持对方标记。
    constexpr int holderKey=2532044;
    if(ctx->plugin_storage.emplace(holderKey+opp,ctx->on_stage[opp]).second){
        ctx->event_center_.register_watcher(EventType::EVENT_ENTER_STAGE,owner,ctx->roundCount,0,false,
            [opp](BattleContext* b,const BattleEvent& e){
                if(e.actor!=opp)return;
                const int from=gla_pub_get(b->plugin_storage,holderKey+opp);
                const int to=b->on_stage[opp];
                if(from==to)return;
                auto& team=b->seerRobot[opp].elfPets;
                if(from>=0&&from<6)team[from].soulmark_storage[2532046]=gla_cai_get(g_core,b,opp);
                auto& mem=team[to].soulmark_storage;
                gla_cai_set(g_core,b,opp,mem.count(2532046)?any_int_or(mem.at(2532046)):0);
                mem.erase(2532046);
                gla_pub_set(b->plugin_storage,holderKey+opp,to);
            },WatcherScope::TEAM);
    }
    if (!storage.count(kMarkerKey)) {
        const int marker_id = ctx->grant_armor_suppress(
            owner, opp, kMark,
            [opp](BattleContext* c, int, int, bool) {
                return gla_cai_get(g_core, c, opp) > 0;
            });
        storage[kMarkerKey] = marker_id;
    }
    const int marker_id =
        storage.count(kMarkerKey) ? any_int_or(storage[kMarkerKey]) : 0;

    constexpr int kWatcherKey = kMark * 100 + 92;
    if (!storage.count(kWatcherKey)) {
        storage[kWatcherKey] = true;
        ctx->event_center_.register_watcher(
            EventType::EVENT_SKILL_ARMOR_RESOLVED, owner, ctx->roundCount, 0, /*once=*/false,
            [owner, marker_id](BattleContext* wctx, const BattleEvent& ev) {
                if (!wctx || ev.blocked || ev.grant_id != marker_id) {
                    return;   // 只认自己这张遮蔽标记的结算（2270 grant_id 匹配纪律）
                }
                const int opp = 1 - owner;
                int cai = gla_cai_get(g_core, wctx, opp);
                if (cai <= 0) {
                    return;
                }
                gla_cai_set(g_core, wctx, opp, cai - 1);
                // 层尽 → K6 遮蔽自然解除（查询时拉取，无需主动撤销）
            },
            WatcherScope::TEAM);
    }
    return EffectResult::kOk;
}

EffectResult gla_round_start(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx || !g_core) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1 || !onstage_2532(ctx, owner)) {
        return EffectResult::kOk;
    }
    const int opp = 1 - owner;
    // 命中效果失效只授当前轮；不累积次数，霆减少即停止续期。
    if(gla_foe_hit_sealed(ctx,owner)){
        ctx->rule_center_.grant_seal(owner,-1,2551,opp,SealKind::SEAL_ATTRIBUTE_HIT,0,1,true,
            EffectScope::ON_STAGE,[](BattleContext* b,int user,int,bool){
                return gla_foe_hit_sealed(b,1-user);
            },ctx->round_effect_valid_id[owner],false,ctx->roundCount);
    }
    // ① "对手下1个未使用技能"触发补偿：对手本回合攻先 ≤0（2492 庇的同款
    //    priority_nullified 清零近似；"无法高于0"按清零记偏差，见交接文档）。
    int idx=ctx->roundChoice[opp][1];
    if (ctx->roundChoice[opp][0]==1 && idx>=0 && idx<5 &&
        ctx->getPet(opp).skills[idx].type!=SkillType::Attribute &&
        gla_pub_get(ctx->plugin_storage, kGlaPubIdleUntil + opp) == ctx->roundCount &&
        ctx->plugin_storage.count(kGlaPubIdleUntil+opp)) {
        ctx->ws.priority_nullified[opp] = true;
    }
    return EffectResult::kOk;
}

// 阶段结束：高体→下次攻击伤害+50%；低体→令对手麻痹；
// 若当回合对手免疫过麻痹或自身受到过麻痹 → 解自身异常 + 消对手回合类效果与能力提升。
EffectResult gla_phase_end(BattleContext* ctx, const EffectArgs& args) {
    if (!ctx) {
        return EffectResult::kOk;
    }
    const int owner = resolve_owner_from_args(ctx, args);
    if (owner < 0 || owner > 1 || !onstage_2532(ctx, owner)) {
        return EffectResult::kOk;
    }
    gla_trap_idle(ctx, owner);
    const int max_hp = resolve_pet_max_hp(ctx->getPet(owner));
    if(ctx->getPet(owner).hp*2>max_hp)
        ctx->getPet(owner).on_stage_storage[2532040]=1;
    else if(ctx->getPet(owner).hp*2<max_hp)
        g_core->apply_anomaly(ctx,1-owner,int(AbnormalStatusId::Paralysis),random_anomaly_duration(),owner);
    return EffectResult::kOk;
}
EffectResult gla_after_round(BattleContext* ctx,const EffectArgs& args){
    int owner=resolve_owner_from_args(ctx,args);
    if (ctx->ws.gla_parity_flag[owner] && g_core) {
        if (g_core->dispel_active_anomalies) {
            g_core->dispel_active_anomalies(ctx, owner);
        }
        if (g_core->break_round_effects) {
            g_core->break_round_effects(ctx, 1 - owner);
        }
        if (g_core->clear_stat_boosts_as) {
            g_core->clear_stat_boosts_as(ctx, 1 - owner, owner);
        }
    }
    ctx->ws.gla_parity_flag[owner] = false;
    return EffectResult::kOk;
}

}  // namespace

EffectResult gla_skill(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),t=1-s;
    auto& p=c->getPet(s);
    if(c->ws.skill_type_view[s]!=int(SkillType::Attribute)){
        if(p.on_stage_storage.erase(2532040))c->ws.damage_add_pct[s]+=50;
    }else{
        int pct=any_int_or(p.on_stage_storage[2552000]);
        int n=gla_cai_get(g_core,c,t);
        if(pct>0&&n>0){
            p.on_stage_storage.erase(2552000);
            gla_cai_set(g_core,c,t,n-1);
            const int element[]={16,5};
            g_core->deal_attribute_damage(c,t,p.numericalBase[NumericalPropertyIndex::SPEED]*pct/100,element,s);
        }
    }
    return EffectResult::kOk;
}
EffectResult gla_attack_end(BattleContext* c,const EffectArgs& a){
    int s=resolve_owner_from_args(c,a),t=1-s;
    if(c->skill_use_seq[s]<=c->ws.skill_use_seq_round_start[s]||c->ws.skill_type_view[s]==int(SkillType::Attribute))
        return EffectResult::kOk;
    auto& mem=c->getPet(s).soulmark_storage;
    int n=gla_pub_get(c->plugin_storage,kGlaPubTing+s);
    if(n>0 && n<6){
        gla_pub_set(c->plugin_storage,kGlaPubTing+s,0);
        c->getPet(s).on_stage_storage.erase(2532042);
    }
    for(int i=0;i<n&&c->getPet(t).hp>0;++i){
        if(g_core->apply_anomaly(c,t,int(AbnormalStatusId::Paralysis),random_anomaly_duration(),s)==ApplyAnomalyResult::SUCCESS)
            mem[2532041]=std::min(5,any_int_or(mem[2532041])+1);
        else gla_cai_set(g_core,c,t,std::min(3,gla_cai_get(g_core,c,t)+1));
    }
    return EffectResult::kOk;
}
SOUL_PROGRAM(2532,{
    SoulMarkNodeRef(State::OPERATION_ENTER_EXIT_STAGE,gla_on_enter,false,true,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_ROUND_START,gla_round_start,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_FIRST_SKILL_EFFECT,gla_skill,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_SECOND_SKILL_EFFECT,gla_skill,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_FIRST_AFTER_ACTION,gla_attack_end,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_SECOND_AFTER_ACTION,gla_attack_end,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_ROUND_END,gla_phase_end,false,false,SoulScope::STAGE,true),
    SoulMarkNodeRef(State::BATTLE_OLD_ROUND_END_2,gla_after_round,false,false,SoulScope::STAGE,true)})
ADD04_DISPLAY_INT(2532040,"下次攻击增伤")
ADD04_DISPLAY_INT(2532041,"神圣之霆获得加成")

ADD04_DISPLAY_INT(2532046,"下场保留的荣光之裁")
ADD04_DISPLAY_INT(4692000,"甲方神圣之霆")
ADD04_DISPLAY_INT(4692001,"乙方神圣之霆")

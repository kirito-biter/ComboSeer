#include "../absorb.h"
// 2475，effect_icon 2052/2101。减半上限与受伤后的交换次数分别计数。
void add18_exchange(BattleContext* c,int s){
    c->event_center_.register_watcher(EventType::EVENT_TAKE_PINK_DAMAGE,s,c->roundCount,0,false,
        [s](BattleContext* b,const BattleEvent& e){
            if(e.target!=s||e.amount<=0||b->is_boss_challenge||!onstage_has_soul_mark(b,s,2475))return;
            auto& p=b->getPet(s);
            auto& m=p.on_stage_storage;
            const auto& args=p.soulMark.args.owned_int_args;
            const int cap=!args.empty()&&args[0]==1?k2475CapPartner:k2475CapBody;
            if(any_int_or(m[2475180],-1)!=b->roundCount){
                m[2475180]=b->roundCount;
                m[2475181]=0;
            }
            int count=any_int_or(m[2475181]);
            if(count>=cap)return;
            m[2475181]=count+1;
            int t=1-s;
            auto& opp=b->getPet(t);
            if(pp_sum(p)>pp_sum(opp)){
                int amount=0,top=0;
                for(int k=0;k<5;++k){
                    top=std::max(top,p.skills[k].pp);
                    amount+=g_core->pp_restore_slot(b,t,b->on_stage[t],k);
                }
                if(amount<=0||!top)return;
                bool empty=false;
                for(int k=0;k<5;++k)if(p.skills[k].pp==top){
                    set_pp_slot(b,s,k,std::max(0,top-amount));
                    empty|=p.skills[k].pp==0;
                }
                if(empty)b->grant_immunity(t,ImmunityType::HEAL_BLOCK,coverage_all(),0,2,2475,false,EffectScope::ON_STAGE,0,2475);
            }else{
                int before=pp_sum(opp),low=-1;
                for(int k=0;k<5;++k)if(p.skills[k].id>0&&p.skills[k].pp>=0&&(low<0||p.skills[k].pp<p.skills[low].pp))low=k;
                g_core->pp_reduce(b,t,1);
                int lost=before-pp_sum(opp);
                if(low>=0&&lost>0)g_core->pp_restore_points(b,s,low,lost);
                if(absorb_hp::take(b,s,t,240,DamageKind::FIXED).lost<=0)for(int k:{b->on_stage[t]-1,b->on_stage[t]+1})
                    if(k>=0&&k<6)g_core->deal_off_field_true_damage(b,t,k,240,s,0);
            }
        },WatcherScope::TEAM,0,2475);
}

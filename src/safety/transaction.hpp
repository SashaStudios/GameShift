#pragma once
enum class Phase { idle, prepared, active, conflict, failed, restored, expired };
template<class Adapter> struct Transaction {
    Adapter& a;
    bool active=false,blocked=false;
    bool fail(Phase p){blocked=true;a.record(p);return false;}
    bool restore(){
        if(!active)return !blocked;
        auto current=a.get();
        if(!current)return fail(Phase::failed);
        if(current==a.after){
            if(!a.set(a.before)||a.get()!=a.before)return fail(Phase::failed);
        }else if(current!=a.before)return fail(Phase::conflict);
        if(!a.record(Phase::restored))return fail(Phase::failed);
        active=blocked=false;
        return true;
    }
    bool start(bool consent){
        if(!consent||blocked||active||!a.allowed()||a.get()!=a.before)return false;
        if(!a.record(Phase::prepared))return false;
        // До успешной записи адаптер не владеет состоянием цели.
        if(a.get()!=a.before||!a.set(a.after)){
            blocked=!a.record(Phase::expired);
            return false;
        }
        active=true;
        if(a.get()!=a.after||!a.record(Phase::active)){
            restore();return false;
        }
        return true;
    }
};
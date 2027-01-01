#pragma once
#include "pf_grid.hpp"
#include <limits>
#include "interfaces/highs_c_api.h"

namespace puref {
struct Supply {
    map<Effect,vector<int>> drawer;
    map<Key,vector<int>> placed;
    vector<Key> order;
    explicit Supply(const Home& home,bool delivery=false) {
        for(int i=0;i<int(home.catalog.size());i++) {
            int n=(delivery?home.delivery:home.stock)[i];
            auto& item=home.catalog[i];
            if(n && item.mobile()) drawer[item.value].insert(drawer[item.value].end(),n,i);
        }
    }
    void include(int room,Effect value,int index) {
        Key key{room,value};
        if(!placed.count(key)) order.push_back(key);
        placed[key].push_back(index);
    }
};
inline Supply relaxed(const Home& home) {
    Supply supply(home);
    for(int r=0;r<home.count();r++) {
        int i=0;
        for(auto piece:home.rooms[r].pieces) {
            auto& item=home.catalog[piece.id];
            if(home.movable(piece)) supply.include(r,item.value,i);
            ++i;
        }
    }
    return supply;
}
using Delta=vector<pair<Key,int>>;
using Cuts=map<Key,int>;
struct Model {
    struct Row {double rhs;vector<pair<int,double>> terms;};
    vector<Row> rows;
    vector<double> cost,ub;
    int column(double c,double bound) {
        cost.push_back(c);ub.push_back(bound);
        return int(cost.size())-1;
    }
    int row(double bound) {
        rows.push_back({bound,{}});
        return int(rows.size())-1;
    }
    double solve(int discrete,vector<double>& solution) const {
        // Build CSC with rows in insertion order to retain the original tie-breaking.
        vector<int> starts(ub.size()+1),indices,types(ub.size());
        vector<double> values,lo(ub.size()),lhs(rows.size(),-std::numeric_limits<double>::infinity()),rhs;
        for(auto& row:rows) {
            rhs.push_back(row.rhs);
            for(auto [i,v]:row.terms) ++starts[i+1];
        }
        std::partial_sum(starts.begin(),starts.end(),starts.begin());
        indices.resize(starts.back());values.resize(starts.back());
        auto cursor=starts;
        for(int j=0;j<int(rows.size());j++) for(auto [i,v]:rows[j].terms) {
            int n=cursor[i]++;
            indices[n]=j;values[n]=v;
        }
        std::fill_n(types.begin(),discrete,1);
        for(int attempt=0;attempt<=1;++attempt) {
            std::unique_ptr<void,decltype(&Highs_destroy)> instance(Highs_create(),Highs_destroy);
            auto h=instance.get();
            require(h!=nullptr,"HiGHS initialization");
            Highs_setBoolOptionValue(h,"output_flag",0);
            Highs_setIntOptionValue(h,"threads",1);
            if(discrete) {
                Highs_setDoubleOptionValue(h,"mip_rel_gap",0);
                Highs_setIntOptionValue(h,"mip_max_nodes",80);
            }
            if(attempt) Highs_setStringOptionValue(h,"presolve","off");
            require(Highs_passMip(h,int(ub.size()),int(rows.size()),int(indices.size()),
                kHighsMatrixFormatColwise,kHighsObjSenseMinimize,0,cost.data(),lo.data(),ub.data(),
                lhs.data(),rhs.data(),starts.data(),indices.data(),values.data(),types.data())>=0,"invalid model");
            require(Highs_run(h)>=0,"solver failed");
            int status=Highs_getModelStatus(h);
            if(status==kHighsModelStatusInfeasible && discrete) return 0;
            if(status==kHighsModelStatusInfeasible && !attempt) continue;
            if(status!=kHighsModelStatusOptimal) {
                int feasible=0;
                Highs_getIntInfoValue(h,"primal_solution_status",&feasible);
                require(discrete && (status==kHighsModelStatusIterationLimit || status==kHighsModelStatusTimeLimit ||
                    status==kHighsModelStatusSolutionLimit),"no optimum");
                if(feasible!=kHighsSolutionStatusFeasible) return 0;
            }
            solution.resize(ub.size());
            require(Highs_getSolution(h,solution.data(),nullptr,nullptr,nullptr)>=0,"solution not available");
            for(auto& row:rows) {
                double value=0;
                for(auto [i,v]:row.terms) value+=solution[i]*v;
                require(value<=row.rhs+1e-6,"infeasible allocation");
            }
            return Highs_getObjectiveValue(h);
        }
        throw std::runtime_error("infeasible after retry");
    }
};
inline pair<double,Delta> optimize(const Home& home,const Problem& p,const Supply& supply,
                                    bool integer=false,const Cuts& cuts={},int budget=-1,const map<int,int>& pressure={}) {
    set<Effect> types;
    for(auto& [t,v]:supply.drawer) types.insert(t);
    for(auto& [key,v]:supply.placed) types.insert(key.second);
    Model model;
    vector<int> effectRows(home.size(),-1);
    auto rowFor=[&](int i) {
        if(effectRows[i]<0) effectRows[i]=model.row(p.now[i]-p.floor(i));
        return effectRows[i];
    };
    // Filter impossible room loads before packing. A failed pack retries
    // with no extra support demand and a preference for a smaller footprint.
    vector<int> space(home.count(),-1),support(home.count(),-1);
    if(home.lab>=0) for(int r=0;r<home.count();++r) {
        const auto& room=home.rooms[r];
        Board board(room);
        double free=board.empty.free.count();
        double tops=(board.empty.free&(board.empty.tops<<board.stride)).count();
        for(auto piece:room.pieces) {
            free-=home.catalog[piece.id].value[Area];
            tops-=home.catalog[piece.id].value[Load];
        }
        space[r]=model.row(max(0.,free));
        support[r]=model.row(pressure.count(r)?0.:max(0.,tops));
    }
    vector<pair<Key,int>> columns;
    for(auto t:types) {
        int inStock=supply.drawer.count(t)?int(supply.drawer.at(t).size()):0;
        auto placed=[&](int r) {return supply.placed.count({r,t})?int(supply.placed.at({r,t}).size()):0;};
        int total=inStock,available=-1;
        for(int r=0;r<home.count();r++) total+=placed(r);
        for(int r=0;r<home.count();r++) for(int sign:{-1,1}) {
            if(t[E] && r!=home.lab) continue;
            Key key{r,t};
            int limit=sign==-1?placed(r):cuts.count(key)?min(total,cuts.at(key)):total;
            if(!limit) continue;
            double cost=integer?.0001:0.;
            if(pressure.count(r)) cost+=pressure.at(r)*sign*t[Area]/(4*p.total);
            int col=model.column(cost,limit);
            columns.emplace_back(key,sign);
            if(available<0) available=model.row(inStock);
            model.rows[available].terms.emplace_back(col,sign);
            if(space[r]>=0) {
                model.rows[space[r]].terms.emplace_back(col,sign*t[Area]);
                model.rows[support[r]].terms.emplace_back(col,sign*t[Load]);
            }
            for(int k=C;k<=E;k++) if(t[k]) {
                int j=rowFor(home.key(r,k));
                model.rows[j].terms.emplace_back(col,-sign*t[k]);
            }
        }
    }
    if(integer && budget>=0) {
        int j=model.row(budget);
        for(int i=0;i<int(columns.size());i++) model.rows[j].terms.emplace_back(i,1.);
    }
    double base=p.score(p.now);
    if(columns.empty() || !p.total) return {base,{}};
    // After a full pickup the empty room can be below capacity. Reserve the
    // missing seats in actual placements, without changing the score bound.
    if(integer) for(int r=0;r<home.count();++r) {
        const auto& room=home.rooms[r];
        const double missing=room.live-4-room.value[C];
        if(room.live>4 && missing>0) {
            int row=rowFor(home.key(r,C));
            model.rows[row].rhs=-missing;
        }
    }
    // Price the complete final room so losing an existing benefit has a cost.
    for(int i:p.order) for(double cap:{p.basic[i],p.need[i]}) if(cap>0) {
        int from=rowFor(i),j=model.row(p.now[i]);
        model.rows[j].terms=model.rows[from].terms;
        int col=model.column(-1./p.total,cap);
        model.rows[j].terms.emplace_back(col,1.);
    }
    vector<double> solution;
    double objective=model.solve(integer?int(columns.size()):0,solution);
    if(!integer) return {min(1.,-objective),{}};
    Delta delta;
    if(solution.empty()) return {base,delta};
    for(int i=0;i<int(columns.size());++i) {
        const auto& [key,sign]=columns[i];
        if(delta.empty() || delta.back().first!=key) delta.emplace_back(key,0);
        delta.back().second+=sign*int(std::nearbyint(solution[i]));
    }
    return {-objective,delta};
}
}

// Called with a private world so admission previews share the same call-local audit.
namespace px {
struct Decision {
    Today plan;
    Audit audit;
};

inline Decision calculate(const RoomSnapshot& s,const Profiles& g,World w,
                          const Options& cfg,const std::set<std::string>& goals,Progress progress,const std::set<Id>* members=nullptr,std::function<double(Id,Id,double,double,double)> bonus={},const Portfolio* multi=nullptr){
 const bool track=members||cfg.focus==twin;
 const bool inherited=track && w.transmittedParts.count(cfg.focus);
 int carriers=0;
 bool aging=false;
 if(track && !inherited)for(const auto& cat:s.cats){
    if(!home(cat.location_key)||!g.count(cat.id))continue;
    const auto& v=g.at(cat.id);
    if(members ? members->count(cat.id) : v.has(twin)){++carriers;aging=bool(v.aging);}
 }
 Context ctx{progress.stage(),inherited,carriers==1 && aging};
 ctx.multi=multi;ctx.members=members;ctx.bonus=bonus;w.decision=&ctx;
 auto a=planHouse(s,g,w,cfg,goals);
 // Inspect the final cull, after admission. Never intervene in a visitor preview.
 auto& risk=ctx.audit.risk; auto& saved=ctx.audit.saved; auto& displaced=ctx.audit.displaced;
 if(track && w.crossed && a.pure && !a.incoming && a.purePart==cfg.focus){
  bool aging=false, young=false;
  for(const auto& cat:s.cats)if(cat.location){
   const auto& v=g.at(cat.id);
   if(!(members ? members->count(cat.id) : v.has(twin)))continue;
   if(v.aging){
    aging|=a.pureKeep.count(cat.id)&&eligible(cat,v);
    continue;
   }
   auto grown=cat;
   if(grown.details.age<2)grown.details.age=2;
   if(!eligible(grown,v))continue;
   if(a.pureKeep.count(cat.id))young=true;
   else if(!risk||cat.id<risk)risk=cat.id;
  }
  if(young||!aging)risk=0;
 }
 if(risk){
  const auto previous=ctx.audit.guarded;
  auto counts=ctx.audit.counts;
  ctx.audit.counts.fill(0);
  ctx.audit.guarded.clear();
  ctx.reserved=risk;
  auto trial=planHouse(s,g,w,cfg,goals);
  ctx.reserved=0;
  bool ok=trial.pure && trial.safe && !trial.incoming && trial.pureKeep.count(risk) &&
          trial.pureBudget==a.pureBudget && trial.pureKeep.size()>=a.pureKeep.size() &&
          std::find(trial.team.begin(),trial.team.end(),risk)==trial.team.end();
  for(Id id:trial.pureKeep)if(id!=risk&&!a.pureKeep.count(id))ok=false;
  for(Id id:a.pureKeep)if(!trial.pureKeep.count(id)){
   if(displaced||(members ? members->count(id) : g.at(id).has(twin)))ok=false;
   displaced=id;
  }
  if(ok){
   saved=risk;
   a=std::move(trial);
  }else{
   displaced=0;
   ctx.audit.guarded=previous;
   ctx.audit.counts=counts;
  }
 }

 return {std::move(a),std::move(ctx.audit)};
}
}

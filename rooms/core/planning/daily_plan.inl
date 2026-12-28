struct DefenseOutlook {
    bool due=false,checked=false,staged=false,swapped=false;
    int retired=0,trials=0,original=0;
    Formation squad;
    std::vector<Id> team;
    std::vector<Id> veterans,provisional;
    std::set<Id> keep;
    std::string reason;
};
struct Today {
#ifdef MK_BETA_PURE
    bool pure=false;
    std::set<Id> pureKeep;
#ifdef MK_PLAYER
    std::vector<Id> borrowed;
    bool playerExact=false,playerRisk=false;
#endif
    std::vector<Id> pureExtras,pureFighters;
    bool pureStable=false,purePreview=false;
    int purePairs=0,pureClean=0;
    std::string purePart; // Active only after a full seven and an actual carrier.
    bool partBackups=false;
    std::string sampleRoom;
    int pureBudget=0,pureRivalsBefore=0,pureRivalsAfter=0;
    int pureRiskBefore=-1,pureRiskAfter=-1;
    int pureQualified=0,pureTargetAdults=0,pureLowOptions=0;
    std::map<std::string,std::string> pureRoles;
#endif
    DefenseOutlook tomorrow;
    Pair rested,roomBlocked,slowSource;
    bool limitedRecheck=false,alternateLayout=false;
    int dry=0,retainedYoung=0,parallelGap=0;
    GoalLines lines;
    SharedTargets sharedTargets;
    SevenPairs sevens;
    std::map<Id,int> essential;
    int lockedSevens=0;
    bool keepsBreeders(const Formation& team,std::set<Id>* conflict=nullptr)const{
        return keepsPairs(lines,team,conflict)&&keepsPairs(sharedTargets,team,conflict)&&sevens.keeps(team,conflict);
    }
    void keepSevens(){
        essential=sevens.critical(team,explorer);
        for(auto& [id,bits]:essential){
            auto& v=cats.at(id);
            if(!v.reserve){v.reserve=true;v.role="单项 7 关键配对";}
        }
    }
    JointParts joint;
    PartFit mainParts,backupParts;
    std::string secondGoal,companion,parallelNote;
    std::string breedingAlternate;
    int combinedPairs=0,combinedFull=0;
    bool waitingSkill=false;
    Mission mission;
    const Encounter *destination=nullptr,*defenseBoss=nullptr;
    int emphasis()const{return destination?destination->emphasis:0;}
    int teamLimit(const Options& cfg)const{
#ifdef MK_BETA_PURE
        if(purePreview)return cfg.pureParty;
#endif
        return 4;
    }
    std::map<Id,Verdict> cats;
    std::map<std::string,Capacity> projected;
    RoomUses uses;
    DecorSource decorSource=DecorSource::All;
    std::vector<Id> team,guard;
    enum class Purpose { Push, Produce, Cross, Trait };
    std::map<std::string,Purpose> nests;
    std::map<std::string,Pair> additionalPairs;
    std::vector<Id> homeSupport;
    bool holdBox=false,boxSearchLimited=false;
    int boxTrials=0;
    Formation squad,defenders;
    Id graduate=0;
    bool graduateBoxed=false;
    std::array<Id,4> graduateKeep{};
    std::array<double,2> graduateF{-1,-1},alternativeF{-1,-1};
    double sourceKin=-1;
    Id otherGraduate=0;
    int alternativeDelta=0;
    std::string graduateNote;
    int graduateDelta=0;
    std::string stage,problem,nursery,secondary,priority,exploreNote,departureNote,groupRoom;
    int urgentSevens=0,bestCoverage=0;
    Pair pair,backup;
    double mainF=-1,backupF=-1;
    Id incoming=0,explorer=0,successor=0;
    TargetSet successorSet;
    Id nextMate=0;
    std::vector<Id> nextYoung;
    int neededFromChild=0,throughTwo=0;
    std::vector<Id> hazards;
    std::string entry,entryReason;
    std::vector<Arrival> arrivals;
    bool complete=true,safe=false,relief=false,stable=false,successorStim=false;
    bool seekOutcross=false;
    int housed=0,remains=0,elderly=0,perfect=0,missing=0,shifts=0;
    std::array<int,7> supply{},retained{};
};

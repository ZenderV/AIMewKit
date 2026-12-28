#pragma once
namespace mewkit {
// A missing or failed native query is never evidence that a cat was refused.
enum class Acceptance { Unknown, Refused, Accepted };
template<class Query> bool remainsAllowed(int destination,Query query){
    if(destination==6)return query(6)==Acceptance::Accepted;
    if(destination!=8)return false;
    for(int i=0;i<7;++i)if(query(i)!=Acceptance::Refused)return false;
    return true;
}
}

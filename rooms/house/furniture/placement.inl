// Furniture coordinates refer to the origin of the 24 by 24 shape,
// not the first occupied square. Grid y grows upwards.
struct Board {
    int width=0,height=0;
    std::string tiles;
    std::set<int> supports;
    int at(int x,int y)const{return x<0||y<0||x>=width||y>=height?-1:y*width+x;}
};
inline const Board& emptyBoard(const std::string& room,int n){
    static const Board base[]={
#include "grids.inl"
    };
    return base[room=="room:Attic"?(n==2?0:1):2];
}
template<class F>inline bool cells(const Piece& part,int x,int y,F each){
    auto v=catalog().at(part.key).shape;
    if(!*v)return false;
    for(;*v;v+=3)if(!each(x+(v[0]-'A'),y+(v[1]-'A'),v[2]))return false;
    return true;
}
struct Layout {
    std::map<std::string,Board> rooms;
    bool load(const World& w,const std::vector<Piece>& pieces){
        rooms.clear();
        for(auto& [name,cap]:w.rooms){
            if(name!="room:Floor1_Large"&&name!="room:Floor1_Small"&&name!="room:Floor2_Large"&&
               name!="room:Attic"&&name!="room:Floor2_Small")return false;
            rooms[name]=emptyBoard(name,int(w.rooms.size()));
        }
        for(auto& item:pieces){
            if(!rooms.count(item.room)||!catalog().count(item.key))return false;
            auto& grid=rooms.at(item.room);
            if(!cells(item,item.x,item.y,[&](int x,int y,char type){
                int i=grid.at(x,y);if(i<0)return false;
                if(type=='3'){grid.supports.insert(i);return true;}
                if(grid.tiles[i]!='0')return false;
                grid.tiles[i]=type;return true;
            }))return false;
        }
        for(auto& [name,grid]:rooms)for(auto i:grid.supports)if(grid.tiles[i]!='2')return false;
        return true;
    }
    bool freeToLift(const Piece& item)const{
        auto& grid=rooms.at(item.room);
        return cells(item,item.x,item.y,[&](int x,int y,char type){
            return type!='2'||!grid.supports.count(grid.at(x,y));
        });
    }
    bool fit(const Piece& item,const std::string& key,int& ox,int& oy,
             std::vector<std::pair<int,int>>* choices=nullptr)const{
        if(choices)choices->clear();
        auto& grid=rooms.at(key);
        int loX=24,loY=24;
        if(!cells(item,0,0,[&](int x,int y,char type){
            if(type!='3'){loX=std::min(loX,x);loY=std::min(loY,y);}
            return true;
        }))return false;
        for(int j=1;j<grid.height;++j)for(int i=0;i<grid.width;++i){
            int x=i-loX,y=j-loY;
            if(cells(item,x,y,[&](int u,int v,char type){
                int k=grid.at(u,v);
                if(k<0)return false;
                if(type=='3')return v<=j&&grid.tiles[k]=='2';
                return grid.tiles[k]=='0';
            })){
                if(!choices||choices->empty()){ox=x;oy=y;}
                if(!choices)return true;
                choices->emplace_back(x,y);
                if(choices->size()>=32)return true;
            }
        }
        return choices&&!choices->empty();
    }
};

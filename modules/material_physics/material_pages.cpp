// MaterialPhysicsLab: original in-house implementation.
#include "material_domain.h"
#include <limits>
#include <algorithm>
namespace mpl {
bool Domain::detach(const std::set<P>& group,Domain& fragment){
 if(group.empty()||&fragment==this)return false;
 auto member=[&](P p){return group.count(p)>0;};for(auto&e:moving)if(member(e.second.at)!=member(e.second.to))return false;
 for(auto p:group)if(!known(p))return false;
 Domain f;f.profiles=profiles;f.dx=dx;f.tick_id=tick_id;f.next_id=next_id;f.workers=workers;
 for(auto p:group){auto it=cells.find(p);f.cells.emplace(p,std::move(it->second));cells.erase(it);if(active.erase(p))f.active.insert(p);if(dirty.erase(p))f.dirty.insert(p);}
 for(auto it=moving.begin();it!=moving.end();){if(!member(it->second.at)){++it;continue;}auto p=it->second;f.reserved.insert(p.to);reserved.erase(p.to);f.moving.emplace(p.id,std::move(p));it=moving.erase(it);}
 f.imported=f.settled()+f.travelling();imported-=f.imported;fragment=std::move(f);return true;
}
bool Domain::attach(Domain&f){
 if(&f==this||dx!=f.dx||f.exported!=0||!f.mass_ok()||!mass_ok()||f.imported>INT64_MAX-imported)return false;
 for(auto&e:f.profiles){auto it=profiles.find(e.first);if(it==profiles.end()||it->second.grain_density!=e.second.grain_density)return false;}
 for(auto&e:f.cells)if(known(e.first))return false;for(auto&e:f.moving)if(moving.count(e.first)||reserved.count(e.second.to))return false;
 // Unknown space blocks material. A neighbour may have slept against a closed cold page.
 // Reconsider only cells on a newly known mechanical boundary, never on visual LOD change.
 std::set<P> boundary;
 for(const auto&e:f.cells){P q=e.first;for(int y=-1;y<=1;++y)for(int z=-1;z<=1;++z)for(int x=-1;x<=1;++x){if(!x&&!y&&!z)continue;P b=q.off(x,y,z);if(known(b)){boundary.insert(q);boundary.insert(b);}}}
 imported+=f.imported;next_id=std::max(next_id,f.next_id);cells.merge(f.cells);active.merge(f.active);dirty.merge(f.dirty);reserved.merge(f.reserved);moving.merge(f.moving);f.imported=0;
 for(auto p:boundary)wake(p);
 return true;
}
}
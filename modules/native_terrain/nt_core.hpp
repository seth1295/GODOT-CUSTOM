#pragma once
#include "nt_format.hpp"
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <filesystem>
#include <list>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
namespace nt {
struct Id{int l;uint64_t x,z;bool operator==(const Id&o)const{return l==o.l&&x==o.x&&z==o.z;}};
struct Hash{size_t operator()(const Id&i)const{return std::hash<uint64_t>()(i.x*11400714819323198485ull^(i.z*1315423911ull)^uint64_t(i.l));}};
struct Stats{uint64_t hits=0,miss=0,read=0,evict=0,bytes=0,us=0,errors=0,queue=0,resident=0,high=0;};
struct Entry{Id id;bool ready=false,ok=false;std::vector<float> data;std::list<Id>::iterator it;};
struct Archive {
 std::filesystem::path dir;std::vector<Header> levels;std::mutex m;std::condition_variable cv;bool stopped=true;std::deque<std::shared_ptr<Entry>> jobs;std::list<Id> lru;std::unordered_map<Id,std::shared_ptr<Entry>,Hash> mem;std::vector<std::thread> threads;uint64_t limit=0;Stats st;
 struct ErrorLevel {uint64_t n=0;std::vector<float> error,range;};std::vector<ErrorLevel> metric;bool bounded=false;
 bool load_metrics(){metric.clear();metric.resize(levels.size());if(levels.size()<2)return false;
 for(size_t l=1;l<levels.size();l++){auto &v=metric[l];v.n=divup(levels[l].cells,64*levels[l].step);auto count=v.n*v.n;if(count>SIZE_MAX/(2*sizeof(float)))return false;
 auto get=[&](const char* prefix,const char* ext,const char* tag,size_t per,std::vector<float>&vals){std::ifstream f(dir/(std::string(prefix)+std::to_string(l)+ext),std::ios::binary|std::ios::ate);if(!f||f.tellg()!=std::streamoff(16+count*per*4))return false;f.seekg(0);char t[8];uint64_t n;f.read(t,8);f.read((char*)&n,8);if(n!=v.n||std::memcmp(t,tag,4))return false;vals.resize(count*per);f.read((char*)vals.data(),vals.size()*4);if(!f)return false;for(auto z:vals)if(!std::isfinite(z))return false;return true;};
 if(!get("error",".nte","NTE1",1,v.error)||!get("range",".ntr","NTR1",2,v.range))return false;
 }return true;}
 ~Archive(){close();}
 void close(){{std::lock_guard<std::mutex> lk(m);stopped=true;cv.notify_all();}for(auto&t:threads)if(t.joinable())t.join();threads.clear();mem.clear();lru.clear();jobs.clear();levels.clear();metric.clear();bounded=false;st=Stats();}
 bool open(std::filesystem::path d,uint64_t budget,unsigned workers){close();dir=d;for(int i=0;i<32;i++){auto p=dir/("lod"+std::to_string(i)+".ntl");std::ifstream f(p,std::ios::binary|std::ios::ate);if(!f)break;auto end=f.tellg();f.seekg(0);Header h;f.read((char*)&h,sizeof h);if(!f||!valid(h)||h.step!=(1ull<<i)||end<0||uint64_t(end)!=pageoffset(h,0,pages(h))||(i&&(h.cells!=levels.front().cells||h.page!=levels.front().page||h.ox!=levels.front().ox||h.oz!=levels.front().oz)))return false;levels.push_back(h);}
 if(levels.empty())return false;bounded=load_metrics();limit=std::max<uint64_t>(8,budget/(levels[0].page*uint64_t(levels[0].page)*4));stopped=false;for(unsigned i=0;i<std::clamp(workers,1u,4u);i++)threads.emplace_back([this]{loop();});return true;}
 void loop(){for(;;){std::shared_ptr<Entry> e;{std::unique_lock<std::mutex> lk(m);cv.wait(lk,[&]{return stopped||!jobs.empty();});if(stopped)return;e=jobs.front();jobs.pop_front();}
 const auto s=std::chrono::steady_clock::now();auto &h=levels[e->id.l];std::ifstream f(dir/("lod"+std::to_string(e->id.l)+".ntl"),std::ios::binary);std::vector<float> data(h.page*uint64_t(h.page));f.seekg(pageoffset(h,e->id.x,e->id.z));f.read((char*)data.data(),data.size()*4);
 {std::lock_guard<std::mutex> lk(m);e->ok=!!f;e->ready=true;if(e->ok){st.bytes+=data.size()*4;st.read++;e->data=std::move(data);}else st.errors++;st.us+=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-s).count();
 // Only committed resident pages enter LRU, never evict loading reservations.
 lru.push_front(e->id);e->it=lru.begin();st.high=std::max<uint64_t>(st.high,lru.size());while(lru.size()>limit){auto id=lru.back();lru.pop_back();mem.erase(id);st.evict++;}cv.notify_all();}}}
 std::shared_ptr<Entry> get(Id id,bool wait){std::unique_lock<std::mutex> lk(m);if(stopped||id.l<0||size_t(id.l)>=levels.size()||id.x>=pages(levels[id.l])||id.z>=pages(levels[id.l]))return {};
 auto it=mem.find(id);std::shared_ptr<Entry> e;if(it==mem.end()){
 if(!wait&&jobs.size()>=limit)return {};e=std::make_shared<Entry>();e->id=id;mem.emplace(id,e);if(wait)jobs.push_front(e);else jobs.push_back(e);st.miss++;cv.notify_all();
 }else{e=it->second;st.hits++;if(e->ready)lru.splice(lru.begin(),lru,e->it);}
 if(wait)cv.wait(lk,[&]{return stopped||e->ready;});return e->ready&&e->ok?e:std::shared_ptr<Entry>();}
 Stats stats(){std::lock_guard<std::mutex> lk(m);auto copy=st;copy.resident=lru.size();copy.queue=jobs.size();return copy;}
};
struct Reader{Archive &a;struct Slot{Id id;std::shared_ptr<Entry> e;};std::array<Slot,12> slots{};unsigned round=0;bool wait;
 float sample(int l,uint64_t x,uint64_t z){const Header&h=a.levels[l];Id id{l,x/h.page,z/h.page};Entry*e=nullptr;for(auto& s:slots)if(s.e&&s.id==id){e=s.e.get();break;}
 if(!e){auto got=a.get(id,wait);if(!got)return std::numeric_limits<float>::quiet_NaN();auto&v=slots[round++%slots.size()];v={id,std::move(got)};e=v.e.get();}
 return e->data[(z%h.page)*h.page+x%h.page];}
 double height(double wx,double wz,int l){auto &h=a.levels[l];auto x=std::clamp(wx-h.ox,0.,double(h.cells)),z=std::clamp(wz-h.oz,0.,double(h.cells));auto i=std::min(h.n-2,uint64_t(x/h.step)),j=std::min(h.n-2,uint64_t(z/h.step));double u=(x-coordinate(h,i))/double(coordinate(h,i+1)-coordinate(h,i)),v=(z-coordinate(h,j))/double(coordinate(h,j+1)-coordinate(h,j));double v00=sample(l,i,j),v11=sample(l,i+1,j+1);if(u>=v)return (1-u)*v00+(u-v)*sample(l,i+1,j)+v*v11;return (1-v)*v00+(v-u)*sample(l,i,j+1)+u*v11;}
};
struct Patch{uint64_t x,z;int l;uint8_t mask=0;};
struct Plan{std::vector<Patch> patches;uint64_t visited=0,culled=0;};
inline Plan select(const Archive&a,double wx,double wz,double above,double radius,int q,double factor,double camy=NAN,double pixel=6.,double projection=528.,bool whole_domain=false){
 Plan res;const Header&h=a.levels[0];double cx=wx-h.ox,cz=wz-h.oz;int L=int(a.levels.size())-1;uint64_t scale=uint64_t(q)<<L;
 using Leaves=std::unordered_map<Id,Patch,Hash>;Leaves leaves;
 auto visit=[&](auto&& self,uint64_t x,uint64_t z,int l)->void{res.visited++;if(x>=h.cells||z>=h.cells)return;uint64_t s=uint64_t(q)<<l;double dx=std::max({double(x)-cx,0.,cx-double(std::min(h.cells,x+s))}),dz=std::max({double(z)-cz,0.,cz-double(std::min(h.cells,z+s))});double dist=std::hypot(dx,dz);if(dist>radius){res.culled++;if(whole_domain)leaves.emplace(Id{l,x,z},Patch{x,z,l,0});return;}
 // Same world-space error target independent of logical patch size.
 bool refine=false;
 if(l>0 && a.bounded && std::isfinite(camy) && pixel>0 && projection>0){
 const auto &e=a.metric[l];const auto span=64ull*(1ull<<l);auto ix=std::min(e.n-1,uint64_t(x/span)),iz=std::min(e.n-1,uint64_t(z/span));auto idx=iz*e.n+ix;
 double dy=std::max({0.,double(e.range[idx*2])-camy,camy-double(e.range[idx*2+1])});
 double projected=e.error[idx]*projection/std::max(1.,std::hypot(dist,dy));refine=projected>pixel;
 }else refine=std::hypot(dist,above)<factor*double(1ull<<l);
 if(l>0&&refine){s/=2;for(int j=0;j<2;j++)for(int i=0;i<2;i++)self(self,x+i*s,z+j*s,l-1);}else leaves.emplace(Id{l,x,z},Patch{x,z,l,0});};
 // Only roots in the camera's radius can contribute. No O(total-map-area) walk.
 auto root0=[&](double p){return uint64_t(std::clamp(p-radius,0.,double(h.cells))/double(scale))*scale;};
 auto root1=[&](double p){return std::min(h.cells,(uint64_t(std::clamp(p+radius,0.,double(h.cells))/double(scale))+1)*scale);};
 for(uint64_t z=whole_domain?0:root0(cz),ze=whole_domain?h.cells:root1(cz);z<ze;z+=scale)for(uint64_t x=whole_domain?0:root0(cx),xe=whole_domain?h.cells:root1(cx);x<xe;x+=scale)visit(visit,x,z,L);
 auto at=[&](int64_t x,int64_t z)->int{if(x<0||z<0||uint64_t(x)>=h.cells||uint64_t(z)>=h.cells)return -1;for(int l=0;l<=L;l++){auto s=uint64_t(q)<<l;if(leaves.count(Id{l,uint64_t(x)/s*s,uint64_t(z)/s*s}))return l;}return -1;};
 // Split coarse neighbors until all visible pairs differ by at most 1. Probe from each fine leaf.
 for(;;){std::unordered_map<Id,int,Hash> split;for(auto&it:leaves){auto&p=it.second;int64_t x=p.x,z=p.z,s=int64_t(q)<<p.l;std::array<std::pair<int64_t,int64_t>,4> xy{{{x-1,z},{x+s,z},{x,z-1},{x,z+s}}};for(auto [nx,nz]:xy){int nl=at(nx,nz);if(nl>p.l+1){uint64_t ns=uint64_t(q)<<nl;split[{nl,uint64_t(nx)/ns*ns,uint64_t(nz)/ns*ns}]=1;}}}
 if(split.empty())break;for(auto &it:split){auto id=it.first;leaves.erase(id);uint64_t hs=uint64_t(q)<<(id.l-1);for(int j=0;j<2;j++)for(int i=0;i<2;i++){auto x=id.x+i*hs,z=id.z+j*hs;if(x<h.cells&&z<h.cells)leaves.emplace(Id{id.l-1,x,z},Patch{x,z,id.l-1,0});}}}
 for(auto&it:leaves){auto p=it.second;int64_t x=p.x,z=p.z,s=int64_t(q)<<p.l;p.mask=(at(x-1,z)>p.l?1:0)|(at(x+s,z)>p.l?2:0)|(at(x,z-1)>p.l?4:0)|(at(x,z+s)>p.l?8:0);res.patches.push_back(p);}
 std::sort(res.patches.begin(),res.patches.end(),[](const Patch&a,const Patch&b){if(a.l!=b.l)return a.l>b.l;if(a.z!=b.z)return a.z<b.z;return a.x<b.x;});return res;
}
inline double vertex(Reader&r,const Patch&p,int q,uint64_t col,uint64_t row){const auto &h=r.a.levels[p.l];auto xi=std::min(h.n-1,p.x/h.step+col),zi=std::min(h.n-1,p.z/h.step+row);auto gx=coordinate(h,xi),gz=coordinate(h,zi);
 bool edge= ((p.mask&1)&&col==0)||((p.mask&2)&&col==uint64_t(q))||((p.mask&4)&&row==0)||((p.mask&8)&&row==uint64_t(q));if(edge&&size_t(p.l+1)<r.a.levels.size())return r.height(h.ox+gx,h.oz+gz,p.l+1);return r.sample(p.l,xi,zi);}
}
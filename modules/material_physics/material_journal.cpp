// MaterialPhysicsLab: original in-house implementation.
#include "material_journal.h"
#include <limits>
#include <climits>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
namespace {
struct sqlite3;struct sqlite3_stmt;
using destruct=void(*)(void*);
struct Api {
 int(*open)(const char*,sqlite3**,int,const char*);int(*close)(sqlite3*);int(*exec)(sqlite3*,const char*,void*,void*,char**);
 int(*prep)(sqlite3*,const char*,int,sqlite3_stmt**,const char**);int(*finalize)(sqlite3_stmt*);int(*step)(sqlite3_stmt*);
 int(*text)(sqlite3_stmt*,int,const char*,int,destruct);int(*blob)(sqlite3_stmt*,int,const void*,int,destruct);int(*i64)(sqlite3_stmt*,int,int64_t);
 int64_t(*get_i64)(sqlite3_stmt*,int);const void*(*get_blob)(sqlite3_stmt*,int);int(*bytes)(sqlite3_stmt*,int);int(*changes)(sqlite3*);int(*timeout)(sqlite3*,int);
 bool init(HMODULE m){
#define MP_LOAD(f,n) f=reinterpret_cast<decltype(f)>(GetProcAddress(m,"sqlite3_" n));if(!f)return false;
 MP_LOAD(open,"open_v2") MP_LOAD(close,"close_v2") MP_LOAD(exec,"exec") MP_LOAD(prep,"prepare_v2") MP_LOAD(finalize,"finalize") MP_LOAD(step,"step") MP_LOAD(text,"bind_text") MP_LOAD(blob,"bind_blob") MP_LOAD(i64,"bind_int64") MP_LOAD(get_i64,"column_int64") MP_LOAD(get_blob,"column_blob") MP_LOAD(bytes,"column_bytes") MP_LOAD(changes,"changes") MP_LOAD(timeout,"busy_timeout")
#undef MP_LOAD
 return true;}
};
struct Handle{HMODULE dll=nullptr;Api a{};sqlite3*db=nullptr;~Handle(){if(db&&a.close)a.close(db);if(dll)FreeLibrary(dll);}};
struct Statement{Handle*h;sqlite3_stmt*p=nullptr;~Statement(){if(p)h->a.finalize(p);}};
}
namespace mpl {
Journal::~Journal(){delete static_cast<Handle*>(db);}
bool Journal::begin(){auto*h=static_cast<Handle*>(db);return h&&h->a.exec(h->db,"BEGIN IMMEDIATE",nullptr,nullptr,nullptr)==0;}
bool Journal::finish(bool commit){auto*h=static_cast<Handle*>(db);return h&&h->a.exec(h->db,commit?"COMMIT":"ROLLBACK",nullptr,nullptr,nullptr)==0;}
bool Journal::open(const std::string&path){if(db||path.empty()||path.find('\0')!=std::string::npos)return false;auto*h=new Handle;
 h->dll=LoadLibraryExW(L"winsqlite3.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);if(!h->dll||!h->a.init(h->dll)||h->a.open(path.c_str(),&h->db,6|0x10000,nullptr)!=0){delete h;return false;}
 h->a.timeout(h->db,5000);
 if(h->a.exec(h->db,"PRAGMA journal_mode=WAL; PRAGMA synchronous=FULL; CREATE TABLE IF NOT EXISTS mpl_own_v1(k TEXT PRIMARY KEY, rev INTEGER NOT NULL, snap BLOB NOT NULL, post BLOB NOT NULL);",nullptr,nullptr,nullptr)){delete h;return false;}db=h;return true;}
bool Journal::load(const std::string&key,int64_t&rev,std::string&snap,std::string&post)const{auto*h=static_cast<Handle*>(db);if(!h||key.size()>2048)return false;Statement s{h};
 if(h->a.prep(h->db,"SELECT rev,snap,post FROM mpl_own_v1 WHERE k=?1",-1,&s.p,nullptr)||h->a.text(s.p,1,key.c_str(),int(key.size()),nullptr))return false;
 int r=h->a.step(s.p);if(r==101){rev=0;snap.clear();post.clear();return true;}if(r!=100)return false;
 rev=h->a.get_i64(s.p,0);auto get=[&](int i){auto n=h->a.bytes(s.p,i);auto p=h->a.get_blob(s.p,i);return p&&n>0?std::string(static_cast<const char*>(p),n):std::string();};snap=get(1);post=get(2);return true;}
bool Journal::put(const std::string&key,int64_t expected,const std::string&snap,const std::string&post){auto*h=static_cast<Handle*>(db);
 if(!h||key.empty()||key.size()>2048||expected<0||expected==INT64_MAX||snap.empty()||snap.size()>INT_MAX||post.size()>INT_MAX)return false;Statement s{h};
 const char*sql=expected==0?"INSERT OR IGNORE INTO mpl_own_v1(k,rev,snap,post) VALUES(?1,1,?2,?3)":"UPDATE mpl_own_v1 SET rev=rev+1,snap=?2,post=?3 WHERE k=?1 AND rev=?4";
 if(h->a.prep(h->db,sql,-1,&s.p,nullptr)||h->a.text(s.p,1,key.c_str(),int(key.size()),nullptr)||h->a.blob(s.p,2,snap.data(),int(snap.size()),nullptr)||h->a.blob(s.p,3,post.c_str(),int(post.size()),nullptr)||(expected&&h->a.i64(s.p,4,expected)))return false;
 return h->a.step(s.p)==101&&h->a.changes(h->db)==1;}
}
#else
namespace mpl{Journal::~Journal(){}bool Journal::begin(){return false;}bool Journal::finish(bool){return false;}bool Journal::open(const std::string&){return false;}bool Journal::load(const std::string&,int64_t&,std::string&,std::string&)const{return false;}bool Journal::put(const std::string&,int64_t,const std::string&,const std::string&){return false;}}
#endif
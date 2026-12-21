#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
namespace nt {
struct Header {char magic[8]={'N','T','L','A','B','0','1','\0'};uint32_t version=1,page=128;uint64_t cells=0,n=0,step=1;double ox=0,oz=0;uint64_t reserved=0;};
static_assert(sizeof(Header)==64 && sizeof(float)==4 && std::numeric_limits<float>::is_iec559);
inline uint64_t divup(uint64_t a,uint64_t b){return a/b+uint64_t(a%b!=0);}
inline uint64_t pages(const Header& h){return divup(h.n,h.page);}
inline uint64_t coordinate(const Header& h,uint64_t i){return std::min(h.cells,i*h.step);}
inline uint64_t pageoffset(const Header& h,uint64_t x,uint64_t z){return sizeof(h)+((z*pages(h)+x)*uint64_t(h.page)*h.page)*sizeof(float);}
inline bool valid(const Header&h){return std::string(h.magic,7)=="NTLAB01" && h.version==1 && h.step && h.cells && h.n==divup(h.cells,h.step)+1 && h.page>0 && h.page<=4096 && std::isfinite(h.ox) && std::isfinite(h.oz) && pages(h)<=std::sqrt(double(INT64_MAX/4/h.page/h.page));}
inline uint64_t idx(const Header&h,uint64_t x,uint64_t z){return pageoffset(h,x/h.page,z/h.page)+4*((z%h.page)*h.page+x%h.page);}
}
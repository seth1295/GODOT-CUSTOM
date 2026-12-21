// MaterialPhysicsLab: original in-house implementation.
#pragma once
#include <cstdint>
#include <string>
namespace mpl {
// Monotonic compare-and-swap prevents stale/out-of-order region commits.
// A single SQLite TX writes the active+settled snapshot AND voxel afterimages.
class Journal {
 void *db=nullptr,*lib=nullptr;
public: Journal()=default;Journal(const Journal&)=delete;Journal&operator=(const Journal&)=delete;
 ~Journal();bool begin();bool finish(bool commit);bool open(const std::string& utf8path);bool load(const std::string& region,int64_t&revision,std::string&snapshot,std::string&postimages) const;
 bool put(const std::string&region,int64_t expected,const std::string&snapshot,const std::string&postimages);
};
}
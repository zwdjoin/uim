#include "runtime.hpp"
#include <algorithm>
#include <stdexcept>
#include <utility>
namespace uim_s1 {
Runtime::Runtime(std::vector<Point> points) : points_(std::move(points)) {
 if (points_.empty() || points_.size()>1024 || points_[0].time_ns!=0) throw std::invalid_argument("temperature points");
 for(std::size_t i=1;i<points_.size();++i) if(points_[i-1].time_ns>=points_[i].time_ns) throw std::invalid_argument("point order");
}
uim_s1_hal_t Runtime::hal() { return {UIM_S1_ABI_VERSION,this,&Runtime::now}; }
uim_s1_provider_t Runtime::provider() { return {UIM_S1_ABI_VERSION,this,&Runtime::enumerate,&Runtime::read}; }
void Runtime::set_time(std::uint64_t v) noexcept { time_=v; }
uim_s1_status_t Runtime::now(void* user,std::uint64_t* out) {
 if(!user || !out) return S1_EINVAL;
 *out=static_cast<Runtime*>(user)->time_; return S1_OK;
}
uim_s1_status_t Runtime::enumerate(void* user,uim_s1_capability_t* out,std::uint32_t cap,std::uint32_t* count) {
 if(!user || !out || !count) return S1_EINVAL;
 if(cap<1) return S1_EBUFFER;
 out[0]={11,UIM_S1_CAP_TEMPERATURE}; *count=1; return S1_OK;
}
uim_s1_status_t Runtime::read(void* user,std::uint64_t id,std::uint64_t t,std::int32_t* out) {
 if(!user || !out) return S1_EINVAL;
 if(id!=11) return S1_ENOENT;
 const auto& points=static_cast<Runtime*>(user)->points_;
 auto it=std::upper_bound(points.begin(),points.end(),t,[](std::uint64_t value,const Point& p){return value<p.time_ns;});
 if(it==points.begin()) return S1_ECLOCK;
 *out=(--it)->temperature_mdegc; return S1_OK;
}
void Runtime::run(std::vector<Event> events,void (*callback)(void*,const Event&),void* user) {
 if(!callback || events.size()>1024) throw std::invalid_argument("event input");
 std::stable_sort(events.begin(),events.end(),[](const Event&a,const Event&b){return a.time_ns<b.time_ns || (a.time_ns==b.time_ns && a.input_index<b.input_index);});
 for(const auto& event:events) { set_time(event.time_ns); callback(user,event); }
}
}

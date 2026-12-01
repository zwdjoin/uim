#include "engine.hpp"
#include "../mvp-s1/sim/runtime.hpp"
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <vector>
namespace uim_s4 {
namespace {
struct Device {
 std::uint64_t id;
 uim_s1::Runtime runtime;
 std::unique_ptr<void,decltype(&std::free)> storage;
 uim_s1_device_t* core=nullptr;
 explicit Device(std::uint64_t n):id(n),runtime({{0,25000},{1,25100}}),storage(nullptr,&std::free) {
  void* raw=nullptr;
  if(posix_memalign(&raw,uim_s1_storage_alignment(),uim_s1_storage_size())) throw std::bad_alloc();
  storage.reset(raw);
  auto hal=runtime.hal(); auto provider=runtime.provider();
  if(uim_s1_init(raw,uim_s1_storage_size(),id,&hal,&provider,&core)!=S1_OK) throw std::runtime_error("init");
  if(uim_s1_discover(core)!=S1_OK) {
   uim_s1_deinit(core);
   core=nullptr;
   throw std::runtime_error("discover");
  }
 }
 ~Device(){if(core)uim_s1_deinit(core);}
 Device(const Device&)=delete; Device& operator=(const Device&)=delete;
};
std::vector<SampleRecord> pass(bool offline) {
 std::vector<std::unique_ptr<Device>> devices; devices.reserve(100);
 for(std::uint64_t id=1;id<=100;++id) devices.emplace_back(new Device(id));
 std::vector<SampleRecord> values; values.reserve(100);
 for(auto& d:devices){
  if(offline && d->id==50) continue;
  d->runtime.set_time(offline?1:0);
  uim_s1_sample_t sample{};
  if(uim_s1_sample(d->core,11,&sample)!=S1_OK || sample.device_id!=d->id || sample.time_ns!=(offline?1u:0u)) throw std::runtime_error("sample");
  values.push_back({sample.device_id,sample.time_ns,sample.temperature_mdegc});
 }
 return values;
}
}
Result run(){auto baseline=pass(false);auto replay=pass(false);auto offline=pass(true);bool same=baseline.size()==replay.size();for(std::size_t i=0;same&&i<baseline.size();++i) same=baseline[i].device_id==replay[i].device_id&&baseline[i].time_ns==replay[i].time_ns&&baseline[i].temperature_mdegc==replay[i].temperature_mdegc;return {100u,static_cast<unsigned>(baseline.size()),static_cast<unsigned>(offline.size()),same,std::move(baseline),std::move(offline)};}
}

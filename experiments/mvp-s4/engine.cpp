#include "engine.hpp"
#include "../mvp-s1/sim/runtime.hpp"
#include <cstdlib>
#include <memory>
#include <set>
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
struct NetworkRun { std::vector<uim_s3::Delivery> deliveries; uim_s3::Stats stats; uim_s3::EnergyTotals energy; std::vector<uim_s3::EnergyTotals> device_energy; bool recovered=false; };
void checked(uim_s3::Status status){if(status!=uim_s3::Status::OK)throw std::runtime_error("mesh operation");}
enum class NetworkOperation { LINK, HELLO, SEND, SET_ONLINE, RUN_UNTIL };
struct NetworkCommand { NetworkOperation operation; std::uint64_t a=0,b=0,time=0; std::uint32_t hops=0; bool value=false; };
std::vector<NetworkCommand> network_scenario(){
 std::vector<NetworkCommand> input;
 input.reserve(410);
 for(std::uint64_t id=1;id<=100;++id){if(id>1)input.push_back({NetworkOperation::LINK,id-1,id,0});input.push_back({NetworkOperation::HELLO,id,0,0});}
 input.push_back({NetworkOperation::RUN_UNTIL,0,0,1});
 input.push_back({NetworkOperation::SEND,1,100,2,99});
 input.push_back({NetworkOperation::RUN_UNTIL,0,0,300});
 input.push_back({NetworkOperation::SET_ONLINE,50,0,301,0,false});
 input.push_back({NetworkOperation::SEND,1,100,302,99});
 input.push_back({NetworkOperation::RUN_UNTIL,0,0,600});
 input.push_back({NetworkOperation::SET_ONLINE,50,0,601,0,true});
 for(std::uint64_t id=1;id<=100;++id)input.push_back({NetworkOperation::HELLO,id,0,601});
 input.push_back({NetworkOperation::RUN_UNTIL,0,0,602});
 input.push_back({NetworkOperation::SEND,1,100,603,99});
 input.push_back({NetworkOperation::RUN_UNTIL,0,0,900});
 // Let the completed network idle for one virtual second so the configured
 // power integral is observable in whole microjoules without changing routes.
 input.push_back({NetworkOperation::RUN_UNTIL,0,0,1000000000ULL});
 return input;
}
NetworkRun run_network(const std::vector<NetworkCommand>& input){
 uim_s3::Mesh mesh({100,10});
 std::set<const void*> cores;
 for(std::uint64_t id=1;id<=100;++id){checked(mesh.add_node(id,{{0,25000},{1,25100}}));cores.insert(mesh.core_handle(id));}
 if(cores.size()!=100)throw std::runtime_error("core identity");
 for(const auto& command:input){switch(command.operation){
  case NetworkOperation::LINK:checked(mesh.set_link(command.a,command.b,true,command.time));break;
  case NetworkOperation::HELLO:checked(mesh.hello(command.a,command.time));break;
  case NetworkOperation::SEND:checked(mesh.send_sample(command.a,command.b,command.hops,command.time));break;
  case NetworkOperation::SET_ONLINE:checked(mesh.set_online(command.a,command.value,command.time));break;
  case NetworkOperation::RUN_UNTIL:
   checked(mesh.run_until(command.time));
   if(command.time==1){for(std::uint64_t id=1;id<=100;++id){std::vector<std::uint64_t> expected;if(id>1)expected.push_back(id-1);if(id<100)expected.push_back(id+1);if(mesh.neighbors(id)!=expected)throw std::runtime_error("neighbor discovery");}}
   if(command.time==300){const auto& first=mesh.deliveries(100);if(first.size()!=1||first.front().origin!=1||first.front().sequence!=2)throw std::runtime_error("initial multihop delivery");}
   if(command.time==600&&mesh.deliveries(100).size()!=1)throw std::runtime_error("offline route delivery");
   if(command.time==602&&mesh.neighbors(50)!=std::vector<std::uint64_t>{49,51})throw std::runtime_error("neighbor rediscovery after recovery");
   break;
 }}
 const auto& delivered=mesh.deliveries(100);
 if(delivered.size()!=2)throw std::runtime_error("route recovery deliveries="+std::to_string(delivered.size()));
 if(delivered.back().sequence!=5)throw std::runtime_error("route recovery sequence="+std::to_string(delivered.back().sequence));
 auto stats=mesh.stats();
 if(!stats.tx||!stats.rx||!stats.drop_link||!stats.drop_offline||stats.drop_ttl)throw std::runtime_error("network statistics");
 std::vector<uim_s3::EnergyTotals> per_device;
 per_device.reserve(100);
 for(std::uint64_t id=1;id<=100;++id)per_device.push_back(mesh.energy(id));
 return {delivered,stats,mesh.energy_totals(),std::move(per_device),true};
}
bool same_stats(const uim_s3::Stats&a,const uim_s3::Stats&b){return a.tx==b.tx&&a.rx==b.rx&&a.forwarded==b.forwarded&&a.drop_link==b.drop_link&&a.drop_capacity==b.drop_capacity&&a.duplicate==b.duplicate&&a.drop_offline==b.drop_offline&&a.drop_ttl==b.drop_ttl&&a.drop_energy==b.drop_energy&&a.drop_sleep==b.drop_sleep&&a.control_tx==b.control_tx&&a.control_rx==b.control_rx&&a.route_updates==b.route_updates&&a.drop_route==b.drop_route&&a.route_switches==b.route_switches&&a.route_buffered==b.route_buffered&&a.route_buffer_expired==b.route_buffer_expired&&a.route_buffer_overflow==b.route_buffer_overflow&&a.sleep_requests==b.sleep_requests&&a.sleep_approvals==b.sleep_approvals&&a.sleep_vetoes==b.sleep_vetoes&&a.sleep_commits==b.sleep_commits&&a.sleep_wakeups==b.sleep_wakeups&&a.delivered_hop_count==b.delivered_hop_count;}
bool same_energy(const uim_s3::EnergyTotals&a,const uim_s3::EnergyTotals&b){return a.initial_uj==b.initial_uj&&a.remaining_uj==b.remaining_uj&&a.tx_uj==b.tx_uj&&a.rx_uj==b.rx_uj&&a.sample_uj==b.sample_uj&&a.idle_uj==b.idle_uj&&a.sleep_uj==b.sleep_uj&&a.denied==b.denied;}
bool same_device_energy(const std::vector<uim_s3::EnergyTotals>&a,const std::vector<uim_s3::EnergyTotals>&b){if(a.size()!=b.size())return false;for(std::size_t i=0;i<a.size();++i)if(!same_energy(a[i],b[i]))return false;return true;}
bool same_deliveries(const std::vector<uim_s3::Delivery>&a,const std::vector<uim_s3::Delivery>&b){if(a.size()!=b.size())return false;for(std::size_t i=0;i<a.size();++i)if(a[i].origin!=b[i].origin||a[i].destination!=b[i].destination||a[i].sequence!=b[i].sequence||a[i].time_ns!=b[i].time_ns||a[i].temperature_mdegc!=b[i].temperature_mdegc)return false;return true;}
}
Result run(){auto baseline=pass(false);auto replay=pass(false);auto offline=pass(true);bool same=baseline.size()==replay.size();for(std::size_t i=0;same&&i<baseline.size();++i) same=baseline[i].device_id==replay[i].device_id&&baseline[i].time_ns==replay[i].time_ns&&baseline[i].temperature_mdegc==replay[i].temperature_mdegc;const auto input=network_scenario();auto network=run_network(input);auto network_replay=run_network(input);same=same&&same_deliveries(network.deliveries,network_replay.deliveries)&&same_stats(network.stats,network_replay.stats)&&same_energy(network.energy,network_replay.energy)&&same_device_energy(network.device_energy,network_replay.device_energy)&&network.recovered==network_replay.recovered;auto first_energy=network.device_energy.front();return {100u,static_cast<unsigned>(baseline.size()),static_cast<unsigned>(offline.size()),same,std::move(baseline),std::move(offline),100u,std::move(network.deliveries),network.stats,network.energy,std::move(network.device_energy),first_energy,network.recovered};}
}

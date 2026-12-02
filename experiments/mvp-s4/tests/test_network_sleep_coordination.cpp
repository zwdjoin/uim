#include "../../mvp-s3/mesh.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>
using uim_s3::Mesh; using uim_s3::Status;
#define R(x) do { if(!(x)){std::cerr<<"assert line "<<__LINE__<<": "<<#x<<"\n";return 1;} } while(0)
static std::unique_ptr<Mesh> net(bool ring){Mesh::Config config{4,3};config.energy.initial_uj=20000000ULL;config.energy.sleep_uw=1000000ULL;auto m=std::make_unique<Mesh>(config);for(unsigned i=1;i<=4;i++)if(m->add_node(i,{{0,25000}})!=Status::OK)return {};for(unsigned i=1;i<4;i++)m->set_link(i,i+1,true,0);if(ring)m->set_link(1,4,true,0);return m;}
static bool converge(Mesh& m,bool ring){for(unsigned i=1;i<=4;i++)m.hello(i,0);if(m.run_until(1)!=Status::OK)return false;for(unsigned i=1;i<=4;i++)for(unsigned j=1;j<=4;j++)if(i!=j)m.discover_route(i,j,4,2);return m.run_until(ring?40:30)==Status::OK;}
struct Observation {std::vector<std::uint64_t> values;};
static bool hundred_node_ring_sleep_uses_backup_route(){
  Mesh::Config config{100,99};
  auto mesh=std::make_unique<Mesh>(config);
  for(std::uint64_t id=1;id<=100;++id)if(mesh->add_node(id,{{0,25000}})!=Status::OK)return false;
  for(std::uint64_t id=1;id<100;++id)if(mesh->set_link(id,id+1,true,0)!=Status::OK)return false;
  if(mesh->set_link(1,100,true,0)!=Status::OK)return false;
  for(std::uint64_t id=1;id<=100;++id)if(mesh->hello(id,0)!=Status::OK)return false;
  if(mesh->run_until(1)!=Status::OK||mesh->discover_route(1,51,100,2)!=Status::OK||mesh->discover_route(3,1,100,2)!=Status::OK||mesh->run_until(500)!=Status::OK)return false;
  if(mesh->routes(1,51,500).size()!=2)return false;
  if(mesh->request_coordinated_sleep(2,501,20)!=Status::OK||mesh->run_until(510)!=Status::OK||!mesh->is_sleeping(2))return false;
  if(mesh->send_autonomous_sample(1,51,100,511)!=Status::OK||mesh->run_until(800)!=Status::OK)return false;
  return !mesh->deliveries(51).empty()&&mesh->selected_next_hop(1,51)==100&&mesh->stats().sleep_commits==1;
}
static bool hundred_node_ring_rotates_sleep_between_relays(Observation& observation){
#define ROTATE_CHECK(x) do { if(!(x)){std::cerr<<"rotation assert line "<<__LINE__<<": "<<#x<<"\n";return false;} } while(0)
  Mesh::Config config{100,99};
  config.energy.initial_uj=20000;
  config.energy.sleep_uw=1000000;
  config.routing.route_lease_ns=1000000000ULL;
  Mesh mesh(config);
  for(std::uint64_t id=1;id<=100;++id)
    ROTATE_CHECK(mesh.add_node(id,{{0,25000}})==Status::OK);
  for(std::uint64_t id=1;id<100;++id)
    ROTATE_CHECK(mesh.set_link(id,id+1,true,0)==Status::OK);
  ROTATE_CHECK(mesh.set_link(1,100,true,0)==Status::OK);
  for(std::uint64_t id=1;id<=100;++id)
    ROTATE_CHECK(mesh.hello(id,0)==Status::OK);
  ROTATE_CHECK(mesh.run_until(1)==Status::OK);
  for(const auto& route:std::vector<std::pair<std::uint64_t,std::uint64_t>>{
        {1,51},{3,1},{74,51},{76,51}})
    ROTATE_CHECK(mesh.discover_route(route.first,route.second,100,2)==Status::OK);
  ROTATE_CHECK(mesh.run_until(500)==Status::OK&&mesh.routes(1,51,500).size()==2);

  ROTATE_CHECK(mesh.request_coordinated_sleep(2,501,20000)==Status::OK&&
     mesh.run_until(510)==Status::OK&&mesh.is_sleeping(2));
  ROTATE_CHECK(mesh.send_autonomous_sample(1,51,100,511)==Status::OK&&
     mesh.run_until(800)==Status::OK&&mesh.deliveries(51).size()==1&&
     mesh.selected_next_hop(1,51)==100);
  ROTATE_CHECK(mesh.run_until(20550)==Status::OK&&!mesh.is_sleeping(2)&&
     mesh.stats().sleep_wakeups==1);

  ROTATE_CHECK(mesh.discover_route(1,51,100,20551)==Status::OK&&
     mesh.discover_route(3,1,100,20551)==Status::OK&&
     mesh.discover_route(74,51,100,20551)==Status::OK&&
     mesh.discover_route(74,1,100,20551)==Status::OK&&
     mesh.discover_route(76,51,100,20551)==Status::OK&&
     mesh.discover_route(76,1,100,20551)==Status::OK&&
     mesh.run_until(21000)==Status::OK);
  bool route_through_2=false;
  for(const auto& route:mesh.routes(1,51,21000))
    route_through_2=route_through_2||
      std::find(route.path.begin(),route.path.end(),2)!=route.path.end();
  ROTATE_CHECK(route_through_2);
  bool route_through_75=false,route_around_75=false;
  for(const auto& route:mesh.routes(74,1,21000)){
    const bool uses_75=std::find(route.path.begin(),route.path.end(),75)!=route.path.end();
    route_through_75=route_through_75||uses_75;
    route_around_75=route_around_75||!uses_75;
  }
  ROTATE_CHECK(route_through_75&&route_around_75);
  ROTATE_CHECK(mesh.request_coordinated_sleep(75,21001,20000)==Status::OK);
  ROTATE_CHECK(mesh.run_until(21020)==Status::OK);
  if(!mesh.is_sleeping(75))
    std::cerr<<"rotation sleep75 commits="<<mesh.stats().sleep_commits
      <<" approvals="<<mesh.stats().sleep_approvals
      <<" vetoes="<<mesh.stats().sleep_vetoes
      <<" sleeping2="<<mesh.is_sleeping(2)<<"\n";
  ROTATE_CHECK(mesh.is_sleeping(75)&&!mesh.is_sleeping(2)&&
     mesh.stats().sleep_commits==2);
  // A second area of the ring can still deliver while relay 75 sleeps.
  ROTATE_CHECK(mesh.send_autonomous_sample(74,1,100,21021)==Status::OK&&
     mesh.run_until(21300)==Status::OK&&mesh.deliveries(1).size()==1);
  const auto after_sleep_routes=mesh.routes(74,1,21300);
  ROTATE_CHECK(!after_sleep_routes.empty());
  for(const auto& route:after_sleep_routes)
    ROTATE_CHECK(std::find(route.path.begin(),route.path.end(),75)==route.path.end());
  ROTATE_CHECK(mesh.run_until(41050)==Status::OK&&!mesh.is_sleeping(75)&&
     mesh.stats().sleep_wakeups==2);
  ROTATE_CHECK(mesh.discover_route(74,1,100,41051)==Status::OK&&
     mesh.run_until(41350)==Status::OK);
  bool recovered_through_75=false;
  for(const auto& route:mesh.routes(74,1,41350))
    recovered_through_75=recovered_through_75||
      std::find(route.path.begin(),route.path.end(),75)!=route.path.end();
  ROTATE_CHECK(recovered_through_75&&
     mesh.send_autonomous_sample(74,1,100,41351)==Status::OK&&
     mesh.run_until(41650)==Status::OK&&mesh.deliveries(1).size()==2&&
     mesh.selected_next_hop(74,1)==75);
  const auto stats=mesh.stats();
  const auto energy=mesh.energy_totals();
  observation.values={stats.sleep_requests,stats.sleep_approvals,stats.sleep_vetoes,
    stats.sleep_commits,stats.sleep_wakeups,stats.drop_sleep,stats.drop_energy,
    stats.route_switches,stats.delivered_hop_count,energy.initial_uj,
    energy.remaining_uj,energy.sleep_uj,mesh.energy(2).remaining_uj,
    mesh.energy(75).remaining_uj,mesh.selected_next_hop(74,1)};
  for(const auto& delivery:mesh.deliveries(51)){
    observation.values.push_back(delivery.sequence);
    observation.values.push_back(delivery.time_ns);
  }
  for(const auto& delivery:mesh.deliveries(1)){
    observation.values.push_back(delivery.sequence);
    observation.values.push_back(delivery.time_ns);
  }
  ROTATE_CHECK(stats.sleep_commits==2&&stats.sleep_wakeups==2);
#undef ROTATE_CHECK
  return true;
}
static bool isolated_sleep_wakes(){
  Mesh mesh(Mesh::Config{1,0});
  if(mesh.add_node(1,{{0,25000}})!=Status::OK||mesh.request_coordinated_sleep(1,0,20)!=Status::OK)return false;
  if(mesh.run_until(1)!=Status::OK||!mesh.is_sleeping(1))return false;
  if(mesh.run_until(21)!=Status::OK||mesh.is_sleeping(1))return false;
  return mesh.stats().sleep_commits==1&&mesh.stats().sleep_wakeups==1;
}

static bool route_discovery_buffer_vetoes_sleep_race(){
  auto mesh=net(false);if(!mesh)return false;
  for(std::uint64_t id=1;id<=4;++id)if(mesh->hello(id,0)!=Status::OK)return false;
  if(mesh->run_until(1)!=Status::OK)return false;
  // The route request and sleep request are queued for the same virtual time.
  // The first cold-start sample must cancel the pending sleep request and drain
  // through route discovery before the node can sleep.
  if(mesh->send_autonomous_sample(1,4,4,2)!=Status::OK||
     mesh->request_coordinated_sleep(1,2,100)!=Status::OK||
     mesh->run_until(40)!=Status::OK)return false;
  const auto stats=mesh->stats();
  if(mesh->is_sleeping(1)||stats.sleep_commits!=0||stats.sleep_vetoes==0||
     stats.route_buffered!=1||mesh->deliveries(4).size()!=1)return false;

  // Once the sample is already buffered, a new coordinated sleep request is
  // rejected until route discovery delivers or expires that sample.
  auto pending=net(false);if(!pending)return false;
  for(std::uint64_t id=1;id<=4;++id)if(pending->hello(id,0)!=Status::OK)return false;
  if(pending->run_until(1)!=Status::OK||
     pending->send_autonomous_sample(1,4,4,2)!=Status::OK||
     pending->run_until(2)!=Status::OK||
     pending->request_coordinated_sleep(1,2,100)!=Status::INVALID||
     pending->run_until(40)!=Status::OK)return false;
  return !pending->is_sleeping(1)&&pending->deliveries(4).size()==1;
}

static bool offline_during_sleep_recovers_after_wake_deadline(){
  auto ring=net(true);if(!ring||!converge(*ring,true))return false;
  if(ring->discover_route(1,3,4,41)!=Status::OK||ring->discover_route(3,1,4,41)!=Status::OK||ring->run_until(55)!=Status::OK)return false;
  if(ring->request_coordinated_sleep(2,56,1000000000ULL)!=Status::OK||ring->run_until(63)!=Status::OK||!ring->is_sleeping(2))return false;
  if(ring->set_online(2,false,64)!=Status::OK||ring->run_until(64)!=Status::OK||ring->is_sleeping(2))return false;
  if(ring->run_until(1000000100ULL)!=Status::OK||ring->is_sleeping(2))return false;
  if(ring->set_online(2,true,1000000101ULL)!=Status::OK)return false;
  for(std::uint64_t id=1;id<=4;++id)if(ring->hello(id,1000000101ULL)!=Status::OK)return false;
  if(ring->run_until(1000000104ULL)!=Status::OK||ring->discover_route(1,3,4,1000000105ULL)!=Status::OK||ring->run_until(1000000120ULL)!=Status::OK)return false;
  if(ring->send_autonomous_sample(1,3,4,1000000121ULL)!=Status::OK||ring->run_until(1000000140ULL)!=Status::OK)return false;
  return !ring->deliveries(3).empty();
}
static bool interrupted_commit_does_not_extend_reservation(){
  auto ring=net(true);if(!ring||!converge(*ring,true))return false;
  if(ring->discover_route(1,3,4,41)!=Status::OK||ring->discover_route(3,1,4,41)!=Status::OK||ring->run_until(55)!=Status::OK)return false;
  if(ring->request_coordinated_sleep(2,56,1000000000ULL)!=Status::OK||ring->run_until(60)!=Status::OK)return false;
  if(ring->stats().sleep_approvals!=2||ring->is_sleeping(2))return false;
  if(ring->set_online(2,false,61)!=Status::OK||ring->run_until(61)!=Status::OK||ring->is_sleeping(2))return false;
  if(ring->run_until(77)!=Status::OK)return false;
  for(const auto& route:ring->routes(1,4,77))if(route.path.size()>1&&route.path[1]==2)return true;
  return false;
}
static bool offline_recovery(bool during_prepare){
  auto chain=net(false);if(!chain||!converge(*chain,false))return false;
  if(chain->request_coordinated_sleep(2,31,20)!=Status::OK)return false;
  if(during_prepare){if(chain->run_until(32)!=Status::OK||chain->set_online(2,false,33)!=Status::OK||chain->run_until(34)!=Status::OK)return false;}
  else if(chain->set_online(2,false,31)!=Status::OK||chain->run_until(34)!=Status::OK)return false;
  if(chain->set_online(2,true,35)!=Status::OK)return false;
  for(std::uint64_t id=1;id<=4;++id)if(chain->hello(id,35)!=Status::OK)return false;
  if(chain->run_until(38)!=Status::OK)return false;
  const std::uint64_t retry_at=during_prepare?52:40;
  if(chain->request_coordinated_sleep(2,retry_at,20)!=Status::OK||chain->run_until(retry_at+12)!=Status::OK)return false;
  return !chain->is_sleeping(2)&&chain->stats().sleep_vetoes>0;
}

static bool run_ring(Observation& observation){
#define CHECK(x) do { if(!(x)){std::cerr<<"ring assert line "<<__LINE__<<": "<<#x<<"\n";return false;} } while(0)
  auto ring=net(true);CHECK(ring&&converge(*ring,true));
  // Refresh both directions so each affected neighbor has a locally learned backup path.
  CHECK(ring->discover_route(1,3,4,41)==Status::OK&&ring->discover_route(3,1,4,41)==Status::OK&&ring->run_until(55)==Status::OK);
  CHECK(ring->request_coordinated_sleep(2,56,1000000000ULL)==Status::OK&&ring->run_until(63)==Status::OK&&ring->is_sleeping(2));
  CHECK(ring->send_autonomous_sample(1,3,4,64)==Status::OK&&ring->run_until(70)==Status::OK&&!ring->deliveries(3).empty());
  CHECK(ring->run_until(1000000100ULL)==Status::OK&&!ring->is_sleeping(2)&&ring->energy(2).sleep_uj>0);
  CHECK(ring->discover_route(1,3,4,1000000101ULL)==Status::OK&&ring->discover_route(3,1,4,1000000101ULL)==Status::OK&&ring->run_until(1000000120ULL)==Status::OK&&ring->send_autonomous_sample(1,3,4,1000000121ULL)==Status::OK&&ring->run_until(1000000140ULL)==Status::OK&&ring->deliveries(3).size()>=2);
  const auto s=ring->stats();const auto e=ring->energy_totals();
  observation.values={s.tx,s.rx,s.forwarded,s.drop_route,s.drop_sleep,s.control_tx,s.control_rx,s.sleep_requests,s.sleep_approvals,s.sleep_vetoes,s.sleep_commits,s.sleep_wakeups,e.initial_uj,e.remaining_uj,e.tx_uj,e.rx_uj,e.sample_uj,e.idle_uj,e.sleep_uj,e.denied};
  for(const auto& delivery:ring->deliveries(3)){observation.values.push_back(delivery.sequence);observation.values.push_back(delivery.time_ns);}
  return true;
#undef CHECK
}
int main() {
  Observation first, replay;
  R(run_ring(first));
  R(run_ring(replay));
  R(first.values==replay.values);

  auto chain=net(false);
  R(chain&&converge(*chain,false));
  R(chain->request_coordinated_sleep(2,31,20)==Status::OK);
  R(chain->run_until(40)==Status::OK);
  R(!chain->is_sleeping(2));
  R(chain->stats().sleep_vetoes>0);
  R(offline_recovery(false));
  R(offline_recovery(true));
  R(isolated_sleep_wakes());
  R(route_discovery_buffer_vetoes_sleep_race());
  R(interrupted_commit_does_not_extend_reservation());
  R(offline_during_sleep_recovers_after_wake_deadline());
  R(hundred_node_ring_sleep_uses_backup_route());
  Observation rotation_first,rotation_replay;
  R(hundred_node_ring_rotates_sleep_between_relays(rotation_first));
  R(hundred_node_ring_rotates_sleep_between_relays(rotation_replay));
  R(rotation_first.values==rotation_replay.values);
  return 0;
}

#include "mesh.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <tuple>
namespace uim_s3 {
struct Mesh::Impl {
 static constexpr std::size_t max_configured_nodes=100;
 static constexpr std::size_t max_configured_neighbors=99;
 static constexpr std::size_t max_route_requests=128;
 static constexpr std::size_t max_paths_per_request=2;
 Config config;
 struct RequestCache {std::set<std::vector<std::uint64_t>> paths;std::uint64_t expires_at_ns=0;};
 struct SleepTransaction {std::uint64_t epoch=0,duration_ns=0,deadline_ns=0;std::set<std::uint64_t> expected,approved;};
 struct SleepReservation {std::uint64_t epoch=0,expires_at_ns=0;};
 struct Event {std::uint64_t time=0,order=0,source=0,destination=0;int kind=0;bool up=false;Delivery data{};std::uint32_t hops=0;bool hello=false,sleep_state=false,sleep_inbound=false,sleep_accept=false,sleep_abort=false,sleep_commit=false,wake_probe=false,hello_reply=false;std::uint64_t sleep_epoch=0,sleep_until_ns=0,sleep_deadline_ns=0;std::vector<std::uint64_t> route_path,route_energies,route_costs;std::vector<std::uint16_t> route_qualities;std::size_t route_index=0;std::uint64_t advertised_energy=0,advertised_forward_energy=0,advertised_expiry=0,pending_expiry_ns=0;std::uint16_t advertised_quality=1000;Event()=default;Event(std::uint64_t t,std::uint64_t o,std::uint64_t s,std::uint64_t d,int k,bool u,Delivery value):time(t),order(o),source(s),destination(d),kind(k),up(u),data(value){}};
 struct Node {uim_s1::Runtime runtime;uim_energy::Ledger energy;uim_energy::Config energy_config;void* storage=nullptr;uim_s1_device_t* core=nullptr;std::uint64_t next=1,route_sequence=0,sleep_epoch=0;bool online=true,sleeping=false,sleep_request_scheduled=false;std::optional<SleepTransaction> pending_sleep;std::map<std::uint64_t,SleepReservation> sleep_reservations;std::map<std::uint64_t,std::uint64_t> neighbors,previous_route_hop,next_discovery_allowed;std::map<std::pair<std::uint64_t,std::uint64_t>,RouteAdvertisement> route_ads;std::map<std::uint64_t,std::vector<LearnedRoute>> route_table;std::map<std::uint64_t,std::vector<Event>> pending_route_samples;std::map<std::tuple<std::uint64_t,std::uint64_t,std::uint64_t>,RequestCache> requests;std::set<std::pair<std::uint64_t,std::uint64_t>> seen;std::vector<Delivery> inbox;
 Node(std::uint64_t id,std::vector<uim_s1::Point> pts,uim_energy::Config energy_config):runtime(std::move(pts)),energy(energy_config),energy_config(energy_config){auto a=std::max(uim_s1_storage_alignment(),sizeof(void*));if(posix_memalign(&storage,a,uim_s1_storage_size()))throw std::bad_alloc();auto h=runtime.hal();auto pr=runtime.provider();if(uim_s1_init(storage,uim_s1_storage_size(),id,&h,&pr,&core)||uim_s1_discover(core)){if(core)uim_s1_deinit(core);std::free(storage);throw std::runtime_error("core initialization");}}
 ~Node(){uim_s1_deinit(core);std::free(storage);}};
 std::map<std::uint64_t,std::unique_ptr<Node>> nodes;std::vector<Event> events;std::uint64_t time=0,order=0;std::set<std::pair<std::uint64_t,std::uint64_t>> links;std::map<std::pair<std::uint64_t,std::uint64_t>,std::uint16_t> link_quality;Stats totals;Event last{};bool has_last=false;
 explicit Impl(Config value):config(value){const auto& r=config.routing;if(!config.max_nodes||config.max_nodes>max_configured_nodes||config.max_neighbors>max_configured_neighbors||!config.max_pending_route_samples_per_node||config.max_pending_route_samples_per_node>4096||!r.hop_cost||r.hop_cost>1000000000000ULL||r.forward_energy_weight>1000||r.low_energy_threshold_uj>1000000000000ULL||r.low_energy_penalty>1000000000000ULL||r.link_quality_weight>1000000000000ULL||r.switch_hysteresis>1000000000000ULL||!r.route_lease_ns||r.route_lease_ns>1000000000ULL||!r.discovery_backoff_ns||r.discovery_backoff_ns>1000000000ULL||!config.sleep_prepare_timeout_ns||config.sleep_prepare_timeout_ns>1000000000ULL)throw std::invalid_argument("mesh capacity or routing configuration");}
 static bool can_add(std::uint64_t value,std::uint64_t amount=1){return value<=UINT64_MAX-amount;}
 static std::uint64_t sat_add(std::uint64_t a,std::uint64_t b){return a>UINT64_MAX-b?UINT64_MAX:a+b;}
 static std::uint64_t sat_mul(std::uint64_t a,std::uint64_t b){return b&&a>UINT64_MAX/b?UINT64_MAX:a*b;}
 std::uint64_t route_score(const LearnedRoute& route)const{const auto& cfg=config.routing;std::uint64_t score=sat_mul(route.hops,cfg.hop_cost);if(cfg.policy==RoutePolicy::ENERGY_AWARE||cfg.policy==RoutePolicy::ENERGY_AND_QUALITY){score=sat_add(score,sat_mul(route.expected_forward_energy_uj,cfg.forward_energy_weight));const auto reserve=route.remaining_energy_uj;if(cfg.low_energy_threshold_uj&&reserve<cfg.low_energy_threshold_uj){const auto shortage=cfg.low_energy_threshold_uj-reserve;score=sat_add(score,sat_mul(cfg.low_energy_penalty,shortage)/cfg.low_energy_threshold_uj);}}if(cfg.policy==RoutePolicy::LINK_QUALITY||cfg.policy==RoutePolicy::ENERGY_AND_QUALITY)score=sat_add(score,sat_mul(1000-route.link_quality_per_mille,cfg.link_quality_weight));return score;}
 bool advance_energy(std::uint64_t at){for(auto& n:nodes)if(!n.second->energy.advance_to(at,n.second->sleeping))return false;return true;}
 Status enqueue(Event e){if(e.time<time)return Status::INVALID;if(events.size()>=65536)return Status::CAPACITY;if(order==UINT64_MAX)return Status::OVERFLOW_ERROR;e.order=order++;events.push_back(e);return Status::OK;}
 Status begin_discovery(std::uint64_t src,std::uint64_t dst,std::uint32_t hop_limit,std::uint64_t at,bool replace){if(!nodes.count(src)||!nodes.count(dst)||src==dst||at<time||!hop_limit||hop_limit>100)return Status::INVALID;if(at>UINT64_MAX-config.routing.route_lease_ns||at>UINT64_MAX-config.routing.discovery_backoff_ns)return Status::OVERFLOW_ERROR;auto& node=*nodes.at(src);const auto next=node.next_discovery_allowed.find(dst);if(!replace&&next!=node.next_discovery_allowed.end()&&at<next->second)return Status::OK;if(node.route_sequence==UINT64_MAX)return Status::OVERFLOW_ERROR;if(node.requests.size()>=max_route_requests||events.size()>=65536)return Status::CAPACITY;if(order==UINT64_MAX)return Status::OVERFLOW_ERROR;const auto seq=node.route_sequence+1;Impl::Event e{at,0,src,0,7,false,{src,dst,seq,at,0}};e.hops=hop_limit;e.route_path={src};e.advertised_energy=node.energy.snapshot().remaining_uj;e.route_energies={e.advertised_energy};e.route_costs={0};e.advertised_expiry=at+config.routing.route_lease_ns;const auto status=enqueue(e);if(status!=Status::OK)return status;node.route_sequence=seq;node.next_discovery_allowed[dst]=at+config.routing.discovery_backoff_ns;if(replace)node.route_table.erase(dst);auto& cache=node.requests[{src,dst,seq}];cache.paths.insert(e.route_path);cache.expires_at_ns=e.advertised_expiry;return Status::OK;}
 bool expire(){for(auto& n:nodes){for(auto it=n.second->neighbors.begin();it!=n.second->neighbors.end();)if(time>=it->second)it=n.second->neighbors.erase(it);else ++it;for(auto rt=n.second->route_table.begin();rt!=n.second->route_table.end();){auto& routes=rt->second;routes.erase(std::remove_if(routes.begin(),routes.end(),[&](const LearnedRoute& r){return time>=r.expires_at_ns||!n.second->neighbors.count(r.next_hop);}),routes.end());if(routes.empty())rt=n.second->route_table.erase(rt);else ++rt;}for(auto it=n.second->requests.begin();it!=n.second->requests.end();)if(time>=it->second.expires_at_ns)it=n.second->requests.erase(it);else ++it;for(auto pending=n.second->pending_route_samples.begin();pending!=n.second->pending_route_samples.end();){auto& samples=pending->second;const auto old_size=samples.size();samples.erase(std::remove_if(samples.begin(),samples.end(),[&](const Event& event){return event.pending_expiry_ns<=time;}),samples.end());const auto expired=old_size-samples.size();if(expired>UINT64_MAX-totals.route_buffer_expired)return false;totals.route_buffer_expired+=expired;if(samples.empty())pending=n.second->pending_route_samples.erase(pending);else ++pending;}for(auto it=n.second->sleep_reservations.begin();it!=n.second->sleep_reservations.end();)if(time>=it->second.expires_at_ns)it=n.second->sleep_reservations.erase(it);else ++it;}return true;}
 bool route_reserved(const Node& node,const LearnedRoute& route)const{for(const auto& reservation:node.sleep_reservations)if(std::find(route.path.begin(),route.path.end(),reservation.first)!=route.path.end())return true;return false;}
 bool can_approve_sleep(const Node& voter,std::uint64_t candidate)const{if(voter.pending_sleep||!voter.pending_route_samples.empty())return false;for(const auto& reservation:voter.sleep_reservations)if(reservation.first!=candidate)return false;const auto neighbor=voter.neighbors.find(candidate);if(neighbor==voter.neighbors.end()||neighbor->second<=time)return false;bool saw_route=false;for(const auto& table:voter.route_table){if(table.first==candidate)continue;bool uses=false;for(const auto& route:table.second)if(route.expires_at_ns>time&&std::find(route.path.begin(),route.path.end(),candidate)!=route.path.end()){uses=true;break;}if(!uses)continue;saw_route=true;bool alternate=false;for(const auto& route:table.second){if(route.expires_at_ns<=time||std::find(route.path.begin(),route.path.end(),candidate)!=route.path.end()||route_reserved(voter,route))continue;const auto hop=voter.neighbors.find(route.next_hop);if(hop!=voter.neighbors.end()&&hop->second>time)alternate=true;}if(!alternate)return false;}if(!saw_route&&voter.neighbors.size()>1)return false;return true;}
};
Mesh::Mesh():Mesh(Config{}){}Mesh::Mesh(Config config):p(new Impl(config)){}Mesh::~Mesh()=default;
Status Mesh::add_node(std::uint64_t id,std::vector<uim_s1::Point> pts){return add_node(id,std::move(pts),p->config.energy);}
Status Mesh::add_node(std::uint64_t id,std::vector<uim_s1::Point> pts,uim_energy::Config energy){if(!id||p->nodes.count(id)||pts.empty()||pts.size()>1024||pts[0].time_ns!=0)return Status::INVALID;for(std::size_t i=1;i<pts.size();++i)if(pts[i].time_ns<=pts[i-1].time_ns)return Status::INVALID;if(p->nodes.size()>=p->config.max_nodes)return Status::CAPACITY;std::uint64_t initial=energy.initial_uj;for(const auto& node:p->nodes){if(initial>UINT64_MAX-node.second->energy.snapshot().initial_uj)return Status::CAPACITY;initial+=node.second->energy.snapshot().initial_uj;}try{p->nodes.emplace(id,std::make_unique<Impl::Node>(id,std::move(pts),energy));}catch(const std::invalid_argument&){return Status::INVALID;}return Status::OK;}
Status Mesh::set_link(std::uint64_t a,std::uint64_t b,bool up,std::uint64_t at,std::uint16_t quality){if(a==b||!p->nodes.count(a)||!p->nodes.count(b)||!quality||quality>1000)return Status::INVALID;Impl::Event event{at,0,a,b,0,up,{}};event.advertised_quality=quality;return p->enqueue(event);}
Status Mesh::set_online(std::uint64_t id,bool online,std::uint64_t at){if(!p->nodes.count(id))return Status::INVALID;return p->enqueue({at,0,id,0,0,online,{}});}
Status Mesh::set_sleeping(std::uint64_t id,bool sleeping,std::uint64_t at){if(!p->nodes.count(id)||at<p->time)return Status::INVALID;Impl::Event event{at,0,id,0,0,sleeping,{}};event.sleep_state=true;return p->enqueue(event);}
Status Mesh::request_coordinated_sleep(std::uint64_t id,std::uint64_t at,std::uint64_t duration){if(!p->nodes.count(id)||at<p->time||!duration)return Status::INVALID;if(at>UINT64_MAX-duration||at>UINT64_MAX-p->config.sleep_prepare_timeout_ns)return Status::OVERFLOW_ERROR;auto& node=*p->nodes.at(id);if(node.sleeping||node.pending_sleep||node.sleep_request_scheduled||!node.sleep_reservations.empty()||!node.pending_route_samples.empty())return Status::INVALID;if(node.sleep_epoch==UINT64_MAX)return Status::OVERFLOW_ERROR;Impl::Event event{at,0,id,0,14,false,{}};event.sleep_until_ns=duration;event.sleep_epoch=node.sleep_epoch+1;const auto result=p->enqueue(event);if(result==Status::OK){node.sleep_epoch=event.sleep_epoch;node.sleep_request_scheduled=true;}return result;}
bool Mesh::is_sleeping(std::uint64_t id)const{return p->nodes.count(id)&&p->nodes.at(id)->sleeping;}
Status Mesh::hello(std::uint64_t src,std::uint64_t at){if(!p->nodes.count(src)||at<p->time)return Status::INVALID;if(at>UINT64_MAX-101||p->nodes.at(src)->next==UINT64_MAX)return Status::OVERFLOW_ERROR;Impl::Event e{at,0,src,0,1,false,{}};e.hello=true;return p->enqueue(e);}
Status Mesh::send_sample(std::uint64_t src,std::uint64_t dst,std::uint32_t hops,std::uint64_t at){if(!p->nodes.count(src)||!p->nodes.count(dst)||src==dst||at<p->time||!hops)return Status::INVALID;if(at==UINT64_MAX||p->nodes.at(src)->next==UINT64_MAX)return Status::OVERFLOW_ERROR;Impl::Event e{at,0,src,dst,1,false,{}};e.hops=hops;return p->enqueue(e);}
Status Mesh::send_routed_sample(std::uint64_t src,std::uint64_t dst,const std::vector<std::uint64_t>& path,std::uint64_t at){if(!p->nodes.count(src)||!p->nodes.count(dst)||src==dst||at<p->time||path.size()<2||path.size()>100||path.front()!=src||path.back()!=dst)return Status::INVALID;if(at==UINT64_MAX||p->nodes.at(src)->next==UINT64_MAX)return Status::OVERFLOW_ERROR;std::set<std::uint64_t> unique(path.begin(),path.end());if(unique.size()!=path.size())return Status::INVALID;for(auto id:path)if(!p->nodes.count(id))return Status::INVALID;Impl::Event e{at,0,src,dst,4,false,{}};e.hops=static_cast<std::uint32_t>(path.size()-1);e.route_path=path;return p->enqueue(e);}
Status Mesh::advertise_route(std::uint64_t src,std::uint64_t dst,const std::vector<std::uint64_t>& path,std::uint64_t expected,std::uint16_t quality,std::uint64_t expires,std::uint64_t at){if(!p->nodes.count(src)||!p->nodes.count(dst)||src==dst||at<p->time||expires<=at||!quality||quality>1000||path.size()<2||path.size()>100||path.front()!=src||path.back()!=dst)return Status::INVALID;std::set<std::uint64_t> unique(path.begin(),path.end());if(unique.size()!=path.size())return Status::INVALID;for(auto id:path)if(!p->nodes.count(id))return Status::INVALID;Impl::Event e{at,0,src,dst,5,false,{src,dst,0,at,0}};e.route_path=path;e.advertised_forward_energy=expected;e.advertised_quality=quality;e.advertised_expiry=expires;return p->enqueue(e);}
Status Mesh::discover_route(std::uint64_t src,std::uint64_t dst,std::uint32_t hop_limit,std::uint64_t at){return p->begin_discovery(src,dst,hop_limit,at,true);}
std::vector<LearnedRoute> Mesh::routes(std::uint64_t id,std::uint64_t dst,std::uint64_t now)const{if(!p->nodes.count(id))return {};const auto& node=*p->nodes.at(id);std::vector<LearnedRoute> out;const auto found=node.route_table.find(dst);if(found==node.route_table.end())return out;for(const auto& route:found->second){const auto neighbor=node.neighbors.find(route.next_hop);if(route.expires_at_ns>now&&neighbor!=node.neighbors.end()&&neighbor->second>now&&!p->route_reserved(node,route))out.push_back(route);}std::sort(out.begin(),out.end(),[](const LearnedRoute& a,const LearnedRoute& b){return std::tie(a.hops,a.path)<std::tie(b.hops,b.path);});return out;}
std::uint64_t Mesh::selected_next_hop(std::uint64_t id,std::uint64_t dst)const{if(!p->nodes.count(id))return 0;const auto found=p->nodes.at(id)->previous_route_hop.find(dst);return found==p->nodes.at(id)->previous_route_hop.end()?0:found->second;}
Status Mesh::send_autonomous_sample(std::uint64_t src,std::uint64_t dst,std::uint32_t hop_limit,std::uint64_t at){if(!p->nodes.count(src)||!p->nodes.count(dst)||src==dst||at<p->time||!hop_limit||hop_limit>100)return Status::INVALID;if(at==UINT64_MAX)return Status::OVERFLOW_ERROR;Impl::Event e{at,0,src,dst,11,false,{src,dst,0,at,0}};e.hops=hop_limit;return p->enqueue(e);}
Status Mesh::run_until(std::uint64_t end){if(end<p->time)return Status::INVALID;
 while(!p->events.empty()){
 auto it=std::min_element(p->events.begin(),p->events.end(),[](const auto&a,const auto&b){return std::tie(a.time,a.kind,a.source,a.order)<std::tie(b.time,b.kind,b.source,b.order);});if(it->time>end)break;auto e=*it;
 p->events.erase(it);if(!p->advance_energy(e.time))return Status::OVERFLOW_ERROR;p->time=e.time;if(!p->expire())return Status::OVERFLOW_ERROR;
 if(e.kind==0){if(e.sleep_state){auto& n=*p->nodes.at(e.source);n.sleeping=e.up;if(e.up){n.neighbors.clear();n.route_table.clear();n.route_ads.clear();n.pending_sleep.reset();n.sleep_request_scheduled=false;if(n.sleep_epoch<UINT64_MAX)++n.sleep_epoch;}}else if(!e.destination){auto& n=*p->nodes.at(e.source);n.online=e.up;if(!e.up){n.sleeping=false;n.neighbors.clear();n.route_table.clear();n.route_ads.clear();n.sleep_reservations.clear();n.pending_sleep.reset();n.sleep_request_scheduled=false;if(n.sleep_epoch<UINT64_MAX)++n.sleep_epoch;}}else {auto pair=std::minmax(e.source,e.destination);if(e.up){p->links.insert(pair);p->link_quality[pair]=e.advertised_quality;}else {p->links.erase(pair);p->link_quality.erase(pair);}}continue;}
 const bool sleep_inbound=(e.kind>=14&&e.kind<=16&&e.sleep_inbound);
 const auto node_id=e.kind==3||e.kind==6||e.kind==8||e.kind==10||e.kind==12||e.kind==13||sleep_inbound?e.destination:e.source;
 auto& node=*p->nodes.at(node_id);
 if(!node.online){if(!Impl::can_add(p->totals.drop_offline))return Status::OVERFLOW_ERROR;++p->totals.drop_offline;if(e.kind==12){if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;Impl::Event failure{e.time+1,0,e.destination,e.source,13,false,e.data};auto status=p->enqueue(failure);if(status!=Status::OK)return status;}continue;}
 const bool sleep_commit_tx=e.kind==16&&e.sleep_commit&&!e.sleep_abort&&!e.sleep_inbound&&e.destination;
 if(node.sleeping&&e.kind!=18&&!sleep_commit_tx){if(!Impl::can_add(p->totals.drop_sleep))return Status::OVERFLOW_ERROR;++p->totals.drop_sleep;if(e.kind==12){if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;Impl::Event failure{e.time+1,0,e.destination,e.source,13,false,e.data};auto status=p->enqueue(failure);if(status!=Status::OK)return status;}continue;}
 auto deny_energy=[&](){if(!Impl::can_add(p->totals.drop_energy))return false;++p->totals.drop_energy;return true;};
 if(e.kind>=7){
  auto bump=[](std::uint64_t& value){if(value==UINT64_MAX)return false;++value;return true;};
  auto charge_tx=[&](bool control=true){if(!node.energy.consume(uim_energy::Action::TX))return deny_energy()?1:-1;if(!bump(p->totals.tx)||(control&&!bump(p->totals.control_tx)))return -1;return 0;};
  auto charge_rx=[&](bool control=true){if(!node.energy.consume(uim_energy::Action::RX))return deny_energy()?1:-1;if(!bump(p->totals.rx)||(control&&!bump(p->totals.control_rx)))return -1;return 0;};
  auto abort_pending_sleep=[&](){if(!node.pending_sleep)return Status::OK;const auto transaction=*node.pending_sleep;const auto count=transaction.approved.size();if(count>65536-p->events.size()||p->order>UINT64_MAX-count||(count&&e.time==UINT64_MAX)){node.pending_sleep.reset();node.sleep_request_scheduled=false;return Status::OK;}for(const auto voter:transaction.approved){Impl::Event abort{e.time+1,0,node_id,voter,16,false,{}};abort.sleep_epoch=transaction.epoch;abort.sleep_abort=true;const auto status=p->enqueue(abort);if(status!=Status::OK){node.pending_sleep.reset();node.sleep_request_scheduled=false;return Status::OK;}}node.pending_sleep.reset();node.sleep_request_scheduled=false;return Status::OK;};
  if(e.kind==14){
   if(e.sleep_inbound){
    const auto charged=charge_rx();if(charged<0)return Status::OVERFLOW_ERROR;if(charged>0)continue;
    const bool accepted=e.time<e.sleep_deadline_ns&&p->can_approve_sleep(node,e.source);
    if(accepted){node.sleep_reservations[e.source]={e.sleep_epoch,e.sleep_deadline_ns};if(!bump(p->totals.sleep_approvals))return Status::OVERFLOW_ERROR;}else if(!bump(p->totals.sleep_vetoes))return Status::OVERFLOW_ERROR;
    if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;
    Impl::Event vote{e.time+1,0,e.destination,e.source,15,false,{}};vote.sleep_epoch=e.sleep_epoch;vote.sleep_until_ns=e.sleep_until_ns;vote.sleep_deadline_ns=e.sleep_deadline_ns;vote.sleep_accept=accepted;const auto status=p->enqueue(vote);if(status!=Status::OK)return status;continue;
   }
   if(e.destination){
    const auto charged=charge_tx();if(charged<0)return Status::OVERFLOW_ERROR;if(charged>0)continue;
    if(!p->links.count(std::minmax(e.source,e.destination))){if(!bump(p->totals.drop_link))return Status::OVERFLOW_ERROR;continue;}
    if(!p->nodes.at(e.destination)->online||p->nodes.at(e.destination)->sleeping)continue;
    if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;
    auto receive=e;receive.time=e.time+1;receive.sleep_inbound=true;const auto status=p->enqueue(receive);if(status!=Status::OK)return status;continue;
   }
   if(!node.sleep_request_scheduled||node.sleep_epoch!=e.sleep_epoch)continue;
   node.sleep_request_scheduled=false;
   if(node.sleeping||node.pending_sleep||!node.pending_route_samples.empty()){if(!bump(p->totals.sleep_vetoes))return Status::OVERFLOW_ERROR;continue;}
   Impl::SleepTransaction transaction;transaction.epoch=e.sleep_epoch;transaction.duration_ns=e.sleep_until_ns;
   if(e.time>UINT64_MAX-p->config.sleep_prepare_timeout_ns)return Status::OVERFLOW_ERROR;
   transaction.deadline_ns=e.time+p->config.sleep_prepare_timeout_ns;
   for(const auto& neighbor:node.neighbors)if(neighbor.second>e.time)transaction.expected.insert(neighbor.first);
   const auto message_count=transaction.expected.empty()?std::size_t{1}:transaction.expected.size()+1;
   if(message_count>65536-p->events.size()||p->order>UINT64_MAX-message_count)return Status::CAPACITY;
   node.pending_sleep=transaction;if(!bump(p->totals.sleep_requests))return Status::OVERFLOW_ERROR;
   if(transaction.expected.empty()){if(e.time==UINT64_MAX||e.time+1>UINT64_MAX-transaction.duration_ns)return Status::OVERFLOW_ERROR;Impl::Event commit{e.time+1,0,e.source,0,16,false,{}};commit.sleep_epoch=transaction.epoch;commit.sleep_until_ns=e.time+1+transaction.duration_ns;commit.sleep_commit=true;const auto status=p->enqueue(commit);if(status!=Status::OK)return status;continue;}
   for(const auto voter:transaction.expected){if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;Impl::Event prepare{e.time+1,0,e.source,voter,14,false,{}};prepare.sleep_epoch=transaction.epoch;prepare.sleep_until_ns=transaction.duration_ns;prepare.sleep_deadline_ns=transaction.deadline_ns;const auto status=p->enqueue(prepare);if(status!=Status::OK)return status;}
   Impl::Event timeout{transaction.deadline_ns,0,e.source,0,17,false,{}};timeout.sleep_epoch=transaction.epoch;const auto status=p->enqueue(timeout);if(status!=Status::OK)return status;continue;
  }
  if(e.kind==15){
   if(!e.sleep_inbound){
    const auto charged=charge_tx();if(charged<0)return Status::OVERFLOW_ERROR;if(charged>0)continue;
    if(!p->links.count(std::minmax(e.source,e.destination))){if(!bump(p->totals.drop_link))return Status::OVERFLOW_ERROR;continue;}
    if(!p->nodes.at(e.destination)->online||p->nodes.at(e.destination)->sleeping)continue;
    if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;
    auto receive=e;receive.time=e.time+1;receive.sleep_inbound=true;const auto status=p->enqueue(receive);if(status!=Status::OK)return status;continue;
   }
   const auto charged=charge_rx();if(charged<0)return Status::OVERFLOW_ERROR;if(charged>0)continue;
   if(!node.pending_sleep||node.pending_sleep->epoch!=e.sleep_epoch||!node.pending_sleep->expected.count(e.source))continue;
   auto& transaction=*node.pending_sleep;
   if(!e.sleep_accept){const auto status=abort_pending_sleep();if(status!=Status::OK)return status;continue;}
   transaction.approved.insert(e.source);
   if(transaction.approved!=transaction.expected)continue;
   if(e.time==UINT64_MAX||e.time+1>UINT64_MAX-transaction.duration_ns){const auto status=abort_pending_sleep();if(status!=Status::OK)return status;continue;}
   const auto wake_at=e.time+1+transaction.duration_ns;
   const auto commit_count=transaction.expected.size()+1;if(commit_count>65536-p->events.size()||p->order>UINT64_MAX-commit_count){node.pending_sleep.reset();node.sleep_request_scheduled=false;if(!bump(p->totals.sleep_vetoes))return Status::OVERFLOW_ERROR;continue;}
   for(const auto voter:transaction.expected){Impl::Event commit{e.time+1,0,node_id,voter,16,false,{}};commit.sleep_epoch=transaction.epoch;commit.sleep_until_ns=wake_at;commit.sleep_commit=true;const auto status=p->enqueue(commit);if(status!=Status::OK)return status;}
   Impl::Event commit{e.time+1,0,node_id,0,16,false,{}};commit.sleep_epoch=transaction.epoch;commit.sleep_until_ns=wake_at;commit.sleep_commit=true;const auto status=p->enqueue(commit);if(status!=Status::OK)return status;continue;
  }
  if(e.kind==16){
   if(e.sleep_inbound){
    const auto charged=charge_rx();if(charged<0)return Status::OVERFLOW_ERROR;if(charged>0)continue;
    const auto reservation=node.sleep_reservations.find(e.source);if(reservation==node.sleep_reservations.end()||reservation->second.epoch!=e.sleep_epoch)continue;
    if(e.sleep_abort)node.sleep_reservations.erase(reservation);else if(e.sleep_commit)reservation->second.expires_at_ns=e.sleep_until_ns;
    continue;
   }
   if(e.destination){
    const auto charged=charge_tx();if(charged<0)return Status::OVERFLOW_ERROR;if(charged>0)continue;
    if(!p->links.count(std::minmax(e.source,e.destination))){if(!bump(p->totals.drop_link))return Status::OVERFLOW_ERROR;continue;}
    if(!p->nodes.at(e.destination)->online||p->nodes.at(e.destination)->sleeping)continue;
    if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;
    auto receive=e;receive.time=e.time+1;receive.sleep_inbound=true;const auto status=p->enqueue(receive);if(status!=Status::OK)return status;continue;
   }
   if(e.sleep_abort){const auto status=abort_pending_sleep();if(status!=Status::OK)return status;continue;}
   if(e.sleep_commit){if(node.sleeping||e.sleep_epoch!=node.sleep_epoch||!node.pending_sleep||node.pending_sleep->epoch!=e.sleep_epoch)continue;node.sleeping=true;node.neighbors.clear();node.route_table.clear();node.route_ads.clear();node.pending_sleep.reset();node.sleep_request_scheduled=false;if(!bump(p->totals.sleep_commits))return Status::OVERFLOW_ERROR;Impl::Event wake{e.sleep_until_ns,0,e.source,0,18,false,{}};wake.sleep_epoch=e.sleep_epoch;const auto status=p->enqueue(wake);if(status!=Status::OK)return status;continue;}
  }
  if(e.kind==17){if(node.pending_sleep&&node.pending_sleep->epoch==e.sleep_epoch){const auto status=abort_pending_sleep();if(status!=Status::OK)return status;}continue;}
  if(e.kind==18){if(!node.sleeping)continue;node.sleeping=false;node.neighbors.clear();node.route_table.clear();node.route_ads.clear();if(!bump(p->totals.sleep_wakeups))return Status::OVERFLOW_ERROR;Impl::Event hello{e.time,0,e.source,0,1,false,{}};hello.hello=true;hello.wake_probe=true;const auto status=p->enqueue(hello);if(status!=Status::OK)return status;continue;}
  if(e.kind==7){
   const auto charged=charge_tx();if(charged<0)return Status::OVERFLOW_ERROR;if(charged>0)continue;
   e.advertised_energy=std::min(e.advertised_energy,node.energy.snapshot().remaining_uj);
   if(e.route_energies.size()!=e.route_path.size()||e.route_costs.size()!=e.route_path.size())return Status::INVALID;
   e.route_energies.back()=e.advertised_energy;
   e.advertised_forward_energy=Impl::sat_add(e.advertised_forward_energy,node.energy_config.tx_uj);
   std::size_t targets=0;for(const auto& target:p->nodes)if(target.first!=e.source&&p->links.count(std::minmax(e.source,target.first))&&std::find(e.route_path.begin(),e.route_path.end(),target.first)==e.route_path.end())++targets;
   if(targets>65536-p->events.size()||p->order>UINT64_MAX-targets)return Status::CAPACITY;
   for(const auto& target:p->nodes){if(target.first==e.source||!p->links.count(std::minmax(e.source,target.first))||std::find(e.route_path.begin(),e.route_path.end(),target.first)!=e.route_path.end())continue;if(!target.second->online){if(!bump(p->totals.drop_offline))return Status::OVERFLOW_ERROR;continue;}auto rx=e;rx.kind=8;rx.time=e.time+1;rx.destination=target.first;auto st=p->enqueue(rx);if(st!=Status::OK)return st;}
   continue;
  }
  if(e.kind==8){
   if(!p->links.count(std::minmax(e.source,e.destination))){if(!bump(p->totals.drop_link))return Status::OVERFLOW_ERROR;continue;}
   const auto charged=charge_rx();if(charged<0)return Status::OVERFLOW_ERROR;if(charged>0)continue;
   e.advertised_forward_energy=Impl::sat_add(e.advertised_forward_energy,node.energy_config.rx_uj);
   const auto link=p->link_quality.find(std::minmax(e.source,e.destination));if(link!=p->link_quality.end())e.advertised_quality=std::min(e.advertised_quality,link->second);
   if(e.advertised_expiry<=e.time||e.route_path.size()>=100||e.route_energies.size()!=e.route_path.size()||e.route_costs.size()!=e.route_path.size()||e.route_qualities.size()+1!=e.route_path.size()||std::find(e.route_path.begin(),e.route_path.end(),e.destination)!=e.route_path.end()){if(!bump(p->totals.drop_route))return Status::OVERFLOW_ERROR;continue;}
   if(!node.neighbors.count(e.source)&&node.neighbors.size()>=p->config.max_neighbors){if(!bump(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;continue;}
   node.neighbors[e.source]=e.advertised_expiry;
   const auto key=std::make_tuple(e.data.origin,e.data.destination,e.data.sequence);
   if(!node.requests.count(key)&&node.requests.size()>=Impl::max_route_requests){if(!bump(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;continue;}
   auto& accepted=node.requests[key];accepted.expires_at_ns=e.advertised_expiry;if(accepted.paths.count(e.route_path)){if(!bump(p->totals.duplicate))return Status::OVERFLOW_ERROR;continue;}
   if(accepted.paths.size()>=Impl::max_paths_per_request){if(!bump(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;continue;}
   accepted.paths.insert(e.route_path);e.route_path.push_back(e.destination);e.advertised_energy=std::min(e.advertised_energy,node.energy.snapshot().remaining_uj);e.route_energies.push_back(node.energy.snapshot().remaining_uj);e.route_costs.push_back(e.advertised_forward_energy);e.route_qualities.push_back(link==p->link_quality.end()?1000:link->second);
   if(e.destination==e.data.destination){if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;auto reply=e;reply.kind=9;reply.time=e.time+1;reply.source=e.destination;reply.route_index=e.route_path.size()-1;reply.hops=static_cast<std::uint32_t>(reply.route_path.size()-1);reply.destination=reply.route_path[reply.route_index-1];auto st=p->enqueue(reply);if(st!=Status::OK)return st;continue;}
   if(e.hops==0){if(!bump(p->totals.drop_ttl))return Status::OVERFLOW_ERROR;continue;}
   if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;
   auto next=e;next.kind=7;next.time=e.time+1;next.source=e.destination;next.hops=e.hops-1;auto st=p->enqueue(next);if(st!=Status::OK)return st;continue;
  }
  if(e.kind==9){
   if(e.route_index==0||e.route_index>=e.route_path.size()||e.route_path[e.route_index]!=e.source||e.route_path[e.route_index-1]!=e.destination)return Status::INVALID;
   const auto charged=charge_tx();if(charged<0)return Status::OVERFLOW_ERROR;if(charged>0)continue;
   e.route_energies[e.route_index]=node.energy.snapshot().remaining_uj;
   if(!p->links.count(std::minmax(e.source,e.destination))){if(!bump(p->totals.drop_link))return Status::OVERFLOW_ERROR;continue;}
   if(!p->nodes.at(e.destination)->online){if(!bump(p->totals.drop_offline))return Status::OVERFLOW_ERROR;continue;}
   if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;
   auto reply=e;reply.kind=10;reply.time=e.time+1;auto st=p->enqueue(reply);if(st!=Status::OK)return st;continue;
  }
  if(e.kind==10){
   if(!p->links.count(std::minmax(e.source,e.destination))){if(!bump(p->totals.drop_link))return Status::OVERFLOW_ERROR;continue;}
   const auto charged=charge_rx();if(charged<0)return Status::OVERFLOW_ERROR;if(charged>0)continue;
   if(e.route_index==0||e.route_index>=e.route_path.size()||e.route_path[e.route_index-1]!=e.destination||e.advertised_expiry<=e.time)continue;
   const auto local_index=e.route_index-1;if(e.route_energies.size()!=e.route_path.size()||e.route_costs.size()!=e.route_path.size()||e.route_qualities.size()+1!=e.route_path.size())continue;e.route_energies[local_index]=node.energy.snapshot().remaining_uj;LearnedRoute learned;learned.destination=e.data.destination;learned.sequence=e.data.sequence;learned.expires_at_ns=e.advertised_expiry;learned.remaining_energy_uj=*std::min_element(e.route_energies.begin()+static_cast<std::ptrdiff_t>(local_index),e.route_energies.end());learned.expected_forward_energy_uj=e.route_costs.back()-e.route_costs[local_index];learned.link_quality_per_mille=*std::min_element(e.route_qualities.begin()+static_cast<std::ptrdiff_t>(local_index),e.route_qualities.end());learned.path.assign(e.route_path.begin()+static_cast<std::ptrdiff_t>(local_index),e.route_path.end());learned.hops=static_cast<std::uint32_t>(learned.path.size()-1);if(learned.path.size()<2)continue;learned.next_hop=learned.path[1];node.next_discovery_allowed.erase(e.data.destination);
   if(!node.neighbors.count(e.source)&&node.neighbors.size()>=p->config.max_neighbors){if(!bump(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;continue;}node.neighbors[e.source]=e.advertised_expiry;
   auto& table=node.route_table[learned.destination];std::uint64_t newest=0;for(const auto& r:table)newest=std::max(newest,r.sequence);if(learned.sequence>newest)table.clear();else if(learned.sequence<newest)continue;
   const auto destination_id=learned.destination;
   const auto duplicate=std::find_if(table.begin(),table.end(),[&](const LearnedRoute& r){return r.path==learned.path;});if(duplicate==table.end()){if(table.size()>=4){if(!bump(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;}else{table.push_back(std::move(learned));if(!bump(p->totals.route_updates))return Status::OVERFLOW_ERROR;}}
   auto pending=node.pending_route_samples.find(destination_id);
   if(pending!=node.pending_route_samples.end()&&node.route_table.count(destination_id)){
    if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;
    std::size_t ready=0;for(const auto& sample:pending->second)if(sample.pending_expiry_ns>e.time)++ready;
    if(ready>65536-p->events.size()||p->order>UINT64_MAX-ready)return Status::CAPACITY;
    auto samples=std::move(pending->second);node.pending_route_samples.erase(pending);
    for(auto& sample:samples){if(sample.pending_expiry_ns<=e.time)continue;sample.time=e.time+1;sample.order=0;sample.pending_expiry_ns=0;const auto queued=p->enqueue(sample);if(queued!=Status::OK)return queued;}
   }
   if(local_index>0){if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;auto reply=e;reply.kind=9;reply.time=e.time+1;reply.source=e.destination;reply.route_index=local_index;reply.destination=e.route_path[local_index-1];auto st=p->enqueue(reply);if(st!=Status::OK)return st;}
   continue;
  }
  if(e.kind==11){
   if(e.hops==0){if(!bump(p->totals.drop_ttl))return Status::OVERFLOW_ERROR;continue;}
   if(node.pending_sleep||node.sleep_request_scheduled){const auto status=node.pending_sleep?abort_pending_sleep():Status::OK;if(status!=Status::OK)return status;node.sleep_request_scheduled=false;if(!bump(p->totals.sleep_vetoes))return Status::OVERFLOW_ERROR;}
   auto found=node.route_table.find(e.data.destination);if(found==node.route_table.end()){
    std::size_t buffered=0;for(const auto& entry:node.pending_route_samples)buffered+=entry.second.size();
    if(buffered>=p->config.max_pending_route_samples_per_node){if(!bump(p->totals.route_buffer_overflow)||!bump(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;continue;}
    if(e.time==UINT64_MAX||e.time>UINT64_MAX-p->config.routing.route_lease_ns)return Status::OVERFLOW_ERROR;
    const auto status=p->begin_discovery(e.source,e.data.destination,e.hops,e.time+1,false);
    if(status==Status::CAPACITY){if(!bump(p->totals.route_buffer_overflow)||!bump(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;continue;}
    if(status!=Status::OK)return status;
    e.pending_expiry_ns=e.time+p->config.routing.route_lease_ns;
    node.pending_route_samples[e.data.destination].push_back(e);
    if(!bump(p->totals.route_buffered))return Status::OVERFLOW_ERROR;
    continue;
   }
   if(e.data.sequence==0){if(node.next==UINT64_MAX)return Status::OVERFLOW_ERROR;if(!node.energy.consume(uim_energy::Action::SAMPLE)){if(!deny_energy())return Status::OVERFLOW_ERROR;continue;}node.runtime.set_time(e.time);uim_s1_sample_t sample{};if(uim_s1_sample(node.core,11,&sample)!=S1_OK)return Status::INVALID;e.data={e.source,e.destination,node.next,e.time,sample.temperature_mdegc};node.seen.insert({e.source,node.next});++node.next;}
   auto& candidates=found->second;std::stable_sort(candidates.begin(),candidates.end(),[&](const LearnedRoute& a,const LearnedRoute& b){return std::make_tuple(p->route_score(a),a.path)<std::make_tuple(p->route_score(b),b.path);});
   if(!candidates.empty()){const auto best_score=p->route_score(candidates.front());const auto previous=node.previous_route_hop.find(e.data.destination);if(previous!=node.previous_route_hop.end()){const auto old=std::find_if(candidates.begin(),candidates.end(),[&](const LearnedRoute& route){return route.next_hop==previous->second;});if(old!=candidates.end()&&Impl::sat_add(best_score,p->config.routing.switch_hysteresis)>=p->route_score(*old))std::rotate(candidates.begin(),old,std::next(old));}}
   bool sent=false;
   bool energy_denied=false;
   for(auto it=candidates.begin();it!=candidates.end();){if(it->expires_at_ns<=e.time||it->path.size()<2||it->path.front()!=e.source||p->route_reserved(node,*it)||std::find(e.route_path.begin(),e.route_path.end(),it->next_hop)!=e.route_path.end()){it=candidates.erase(it);continue;}const auto next_hop=it->next_hop;const auto charged=charge_tx(false);if(charged<0)return Status::OVERFLOW_ERROR;if(charged>0){energy_denied=true;break;}if(e.source!=e.data.origin&&!bump(p->totals.forwarded))return Status::OVERFLOW_ERROR;if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;auto rx=e;rx.kind=12;rx.time=e.time+1;rx.destination=next_hop;rx.hops=e.hops-1;rx.route_path.push_back(e.source);auto st=p->enqueue(rx);if(st!=Status::OK)return st;if(node.previous_route_hop.count(e.data.destination)&&node.previous_route_hop[e.data.destination]!=next_hop&&!bump(p->totals.route_switches))return Status::OVERFLOW_ERROR;node.previous_route_hop[e.data.destination]=next_hop;sent=true;break;}
   if(!sent&&!energy_denied&&!bump(p->totals.drop_route))return Status::OVERFLOW_ERROR;
   if(!sent&&!energy_denied&&e.time<UINT64_MAX){const auto status=p->begin_discovery(e.source,e.data.destination,100,e.time+1,false);if(status!=Status::OK&&status!=Status::CAPACITY)return status;}
   continue;
  }
  if(e.kind==12){
   if(!p->links.count(std::minmax(e.source,e.destination))){if(!bump(p->totals.drop_link))return Status::OVERFLOW_ERROR;if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;Impl::Event failure{e.time+1,0,e.destination,e.source,13,false,e.data};auto status=p->enqueue(failure);if(status!=Status::OK)return status;continue;}
   const auto charged=charge_rx(false);if(charged<0)return Status::OVERFLOW_ERROR;if(charged>0)continue;
   const auto message=std::make_pair(e.data.origin,e.data.sequence);if(node.seen.count(message)){if(!bump(p->totals.duplicate))return Status::OVERFLOW_ERROR;continue;}if(node.seen.size()>=4096){if(!bump(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;continue;}node.seen.insert(message);
   if(e.destination==e.data.destination){
    if(node.inbox.size()>=4096){if(!bump(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;continue;}
    // This aggregate is intentionally scoped to autonomously routed deliveries.
    if(e.route_path.empty()||!Impl::can_add(p->totals.delivered_hop_count,e.route_path.size()))return Status::OVERFLOW_ERROR;
    p->totals.delivered_hop_count+=e.route_path.size();node.inbox.push_back(e.data);continue;
   }
   if(e.hops==0){if(!bump(p->totals.drop_ttl))return Status::OVERFLOW_ERROR;continue;}if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;auto forward=e;forward.kind=11;forward.time=e.time+1;forward.source=e.destination;auto st=p->enqueue(forward);if(st!=Status::OK)return st;continue;
  }
  if(e.kind==13){
   auto table=node.route_table.find(e.data.destination);bool removed=false;if(table!=node.route_table.end()){auto& routes=table->second;const auto old_size=routes.size();routes.erase(std::remove_if(routes.begin(),routes.end(),[&](const LearnedRoute& route){return route.next_hop==e.source;}),routes.end());removed=routes.size()!=old_size;if(routes.empty())node.route_table.erase(table);}node.neighbors.erase(e.source);
   if(removed&&e.time<UINT64_MAX){const auto status=p->begin_discovery(e.destination,e.data.destination,100,e.time+1,false);if(status!=Status::OK&&status!=Status::CAPACITY)return status;}
   continue;
  }
 }
 if(e.kind==1||e.kind==2||e.kind==4||e.kind==5){
 if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;
 const auto receives=(e.kind==4||e.hello_reply)?std::size_t{1}:p->nodes.size()-1;
 if(receives>65536-p->events.size())return Status::CAPACITY;
 if(p->order>UINT64_MAX-receives)return Status::OVERFLOW_ERROR;
 if(e.kind==1||(e.kind==4&&e.route_index==0)){if(node.next==UINT64_MAX)return Status::OVERFLOW_ERROR;
 if(!e.hello&&node.seen.size()>=4096){if(!Impl::can_add(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;++p->totals.drop_capacity;continue;}
 if(!e.hello&&!node.energy.consume(uim_energy::Action::SAMPLE)){if(!deny_energy())return Status::OVERFLOW_ERROR;continue;}
 e.data={e.source,e.destination,node.next,e.time,0};
 if(!e.hello){node.runtime.set_time(e.time);uim_s1_sample_t sample{};if(uim_s1_sample(node.core,11,&sample)!=S1_OK)return Status::INVALID;e.data.temperature_mdegc=sample.temperature_mdegc;}
 }
 if(!node.energy.consume(uim_energy::Action::TX)){if(!deny_energy())return Status::OVERFLOW_ERROR;continue;}
 if(e.kind==5)e.advertised_energy=node.energy.snapshot().remaining_uj;
 if(e.kind==1){if(!e.hello)node.seen.insert({e.source,node.next});++node.next;}
 if(e.kind==4&&e.route_index==0){node.seen.insert({e.source,node.next});++node.next;}
 std::uint64_t link_drops=0,offline_drops=0;
 if(e.kind!=4)for(const auto& target:p->nodes){if(target.first==e.source)continue;if(!p->links.count(std::minmax(e.source,target.first))){if(e.kind!=5)++link_drops;}else if(!target.second->online)++offline_drops;}
 if(!Impl::can_add(p->totals.tx)||(e.kind==2&&!Impl::can_add(p->totals.forwarded))||(e.kind==4&&e.route_index>0&&!Impl::can_add(p->totals.forwarded))||!Impl::can_add(p->totals.drop_link,link_drops)||!Impl::can_add(p->totals.drop_offline,offline_drops))return Status::OVERFLOW_ERROR;
 ++p->totals.tx;
 if(e.kind==2||(e.kind==4&&e.route_index>0))++p->totals.forwarded;
 if(e.kind==4){if(e.route_index+1>=e.route_path.size())return Status::INVALID;const auto next=e.route_path[e.route_index+1];if(!p->links.count(std::minmax(e.source,next))){if(!Impl::can_add(p->totals.drop_link))return Status::OVERFLOW_ERROR;++p->totals.drop_link;node.route_ads.erase({e.data.destination,next});continue;}if(!p->nodes.at(next)->online){if(!Impl::can_add(p->totals.drop_offline))return Status::OVERFLOW_ERROR;++p->totals.drop_offline;node.route_ads.erase({e.data.destination,next});continue;}auto rx=e;rx.kind=3;rx.time=e.time+1;rx.destination=next;rx.route_index++;p->last=rx;p->has_last=true;auto st=p->enqueue(rx);if(st!=Status::OK)return st;continue;}
 // Only the medium examines physical topology. No routing state receives the graph.
 for(const auto& target:p->nodes){if(target.first==e.source||(e.hello_reply&&target.first!=e.destination))continue;
 if(!p->links.count(std::minmax(e.source,target.first))){if(e.kind!=5)++p->totals.drop_link;continue;}
 if(!target.second->online){++p->totals.drop_offline;continue;}
 auto rx=e;rx.kind=e.kind==5?6:3;rx.time=e.time+1;rx.destination=target.first;
 if(!e.hello&&e.kind!=5){p->last=rx;p->has_last=true;}
 auto st=p->enqueue(rx);if(st!=Status::OK)return st;
 }continue;}
 if(!p->nodes.at(e.source)->online){if(!Impl::can_add(p->totals.drop_offline))return Status::OVERFLOW_ERROR;++p->totals.drop_offline;continue;}
 if(!p->links.count(std::minmax(e.source,e.destination))){if(!Impl::can_add(p->totals.drop_link))return Status::OVERFLOW_ERROR;++p->totals.drop_link;continue;}
 if(!node.energy.consume(uim_energy::Action::RX)){if(!deny_energy())return Status::OVERFLOW_ERROR;continue;}
 if(!Impl::can_add(p->totals.rx))return Status::OVERFLOW_ERROR;
 ++p->totals.rx;
 if(e.kind==6){if(e.advertised_expiry<=e.time||e.route_path.size()<2||e.route_path.size()>100||e.route_path.front()!=e.source||e.route_path.back()!=e.data.destination||std::find(e.route_path.begin(),e.route_path.end(),e.destination)!=e.route_path.end())continue;if(!node.route_ads.count({e.data.destination,e.source})&&node.route_ads.size()>=4096){if(!Impl::can_add(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;++p->totals.drop_capacity;continue;}RouteAdvertisement ad;ad.neighbor_id=e.source;ad.remaining_energy_uj=e.advertised_energy;ad.expected_forward_energy_uj=e.advertised_forward_energy;ad.link_quality_per_mille=e.advertised_quality;ad.expires_at_ns=e.advertised_expiry;ad.path=e.route_path;node.route_ads[{e.data.destination,e.source}]=std::move(ad);continue;}
 if(e.hello){if(e.time>UINT64_MAX-100)return Status::OVERFLOW_ERROR;if(!node.neighbors.count(e.source)&&node.neighbors.size()>=p->config.max_neighbors){if(!Impl::can_add(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;++p->totals.drop_capacity;continue;}node.neighbors[e.source]=e.time+100;if(e.wake_probe&&!e.hello_reply){if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;Impl::Event reply{e.time+1,0,e.destination,e.source,1,false,{}};reply.hello=true;reply.hello_reply=true;const auto status=p->enqueue(reply);if(status!=Status::OK)return status;}continue;}
 auto id=std::make_pair(e.data.origin,e.data.sequence);if(node.seen.count(id)){if(!Impl::can_add(p->totals.duplicate))return Status::OVERFLOW_ERROR;++p->totals.duplicate;continue;}
 if(node.seen.size()>=4096){if(!Impl::can_add(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;++p->totals.drop_capacity;continue;}
 if(e.data.destination==e.destination&&node.inbox.size()>=4096){if(!Impl::can_add(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;++p->totals.drop_capacity;continue;}
 if(e.hops==0){if(!Impl::can_add(p->totals.drop_ttl))return Status::OVERFLOW_ERROR;++p->totals.drop_ttl;continue;}
 const auto remaining=e.hops-1;
 if(e.data.destination!=e.destination&&remaining){if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;if(p->events.size()>=65536)return Status::CAPACITY;if(p->order==UINT64_MAX)return Status::OVERFLOW_ERROR;}
 node.seen.insert(id);
 if(e.data.destination==e.destination){node.inbox.push_back(e.data);continue;}
 if(!e.route_path.empty()){if(e.route_index>=e.route_path.size()||e.route_path[e.route_index]!=e.destination)return Status::INVALID;if(e.route_index+1>=e.route_path.size()){if(!Impl::can_add(p->totals.drop_ttl))return Status::OVERFLOW_ERROR;++p->totals.drop_ttl;continue;}auto forward=e;forward.kind=4;forward.time=e.time+1;forward.source=e.destination;forward.hops--;auto st=p->enqueue(forward);if(st!=Status::OK)return st;continue;}
 if(!remaining){if(!Impl::can_add(p->totals.drop_ttl))return Status::OVERFLOW_ERROR;++p->totals.drop_ttl;continue;}
 auto forward=e;forward.kind=2;forward.time=e.time+1;forward.source=e.destination;forward.destination=e.data.destination;forward.hops=remaining;auto st=p->enqueue(forward);if(st!=Status::OK)return st;
 }
 if(!p->advance_energy(end))return Status::OVERFLOW_ERROR;
 p->time=end;
 if(!p->expire())return Status::OVERFLOW_ERROR;
 return Status::OK;
}
std::vector<std::uint64_t> Mesh::neighbors(std::uint64_t id)const{std::vector<std::uint64_t> out;for(const auto& item:p->nodes.at(id)->neighbors)out.push_back(item.first);return out;}
std::vector<RouteAdvertisement> Mesh::route_advertisements(std::uint64_t id,std::uint64_t destination,std::uint64_t now)const{std::vector<RouteAdvertisement> out;for(const auto& entry:p->nodes.at(id)->route_ads)if(entry.first.first==destination&&entry.second.expires_at_ns>now)out.push_back(entry.second);return out;}
const std::vector<Delivery>& Mesh::deliveries(std::uint64_t id)const{return p->nodes.at(id)->inbox;}
const void* Mesh::core_handle(std::uint64_t id)const{return p->nodes.at(id)->core;}
Status Mesh::test_set_sequence(std::uint64_t id,std::uint64_t next){if(!p->nodes.count(id)||!next)return Status::INVALID;p->nodes.at(id)->next=next;return Status::OK;}
Status Mesh::test_set_ttl_drops(std::uint64_t value){p->totals.drop_ttl=value;return Status::OK;}
Status Mesh::test_replay_last(std::uint64_t at){if(!p->has_last||at<p->time)return Status::INVALID;auto e=p->last;e.time=at;return p->enqueue(e);}
Stats Mesh::stats()const{return p->totals;}
namespace {
EnergyTotals convert_energy(const uim_energy::Snapshot& value){return {value.initial_uj,value.remaining_uj,value.tx_uj,value.rx_uj,value.sample_uj,value.idle_uj,value.sleep_uj,value.denied};}
bool add_energy(EnergyTotals& total,const EnergyTotals& value){
 auto add=[](std::uint64_t& a,std::uint64_t b){if(a>UINT64_MAX-b)return false;a+=b;return true;};
 return add(total.initial_uj,value.initial_uj)&&add(total.remaining_uj,value.remaining_uj)&&add(total.tx_uj,value.tx_uj)&&add(total.rx_uj,value.rx_uj)&&add(total.sample_uj,value.sample_uj)&&add(total.idle_uj,value.idle_uj)&&add(total.sleep_uj,value.sleep_uj)&&add(total.denied,value.denied);
}
}
EnergyTotals Mesh::energy(std::uint64_t id)const{return convert_energy(p->nodes.at(id)->energy.snapshot());}
EnergyTotals Mesh::energy_totals()const{EnergyTotals total{};for(const auto& node:p->nodes)if(!add_energy(total,energy(node.first)))throw std::overflow_error("network energy totals");return total;}
std::uint64_t Mesh::now()const{return p->time;}
}

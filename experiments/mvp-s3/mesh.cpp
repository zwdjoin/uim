#include "mesh.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <stdexcept>
#include <tuple>
namespace uim_s3 {
struct Mesh::Impl {
 static constexpr std::size_t max_configured_nodes=100;
 static constexpr std::size_t max_configured_neighbors=99;
 Config config;
 struct Node {uim_s1::Runtime runtime;uim_energy::Ledger energy;void* storage=nullptr;uim_s1_device_t* core=nullptr;std::uint64_t next=1;bool online=true;std::map<std::uint64_t,std::uint64_t> neighbors;std::map<std::pair<std::uint64_t,std::uint64_t>,RouteAdvertisement> route_ads;std::set<std::pair<std::uint64_t,std::uint64_t>> seen;std::vector<Delivery> inbox;
 Node(std::uint64_t id,std::vector<uim_s1::Point> pts,uim_energy::Config energy_config):runtime(std::move(pts)),energy(energy_config){auto a=std::max(uim_s1_storage_alignment(),sizeof(void*));if(posix_memalign(&storage,a,uim_s1_storage_size()))throw std::bad_alloc();auto h=runtime.hal();auto pr=runtime.provider();if(uim_s1_init(storage,uim_s1_storage_size(),id,&h,&pr,&core)||uim_s1_discover(core)){if(core)uim_s1_deinit(core);std::free(storage);throw std::runtime_error("core initialization");}}
 ~Node(){uim_s1_deinit(core);std::free(storage);}};
 struct Event {std::uint64_t time=0,order=0,source=0,destination=0;int kind=0;bool up=false;Delivery data{};std::uint32_t hops=0;bool hello=false;std::vector<std::uint64_t> route_path;std::size_t route_index=0;std::uint64_t advertised_energy=0,advertised_forward_energy=0,advertised_expiry=0;std::uint16_t advertised_quality=1000;Event()=default;Event(std::uint64_t t,std::uint64_t o,std::uint64_t s,std::uint64_t d,int k,bool u,Delivery value):time(t),order(o),source(s),destination(d),kind(k),up(u),data(value){}};
 std::map<std::uint64_t,std::unique_ptr<Node>> nodes;std::vector<Event> events;std::uint64_t time=0,order=0;std::set<std::pair<std::uint64_t,std::uint64_t>> links;Stats totals;Event last{};bool has_last=false;
 explicit Impl(Config value):config(value){if(!config.max_nodes||config.max_nodes>max_configured_nodes||config.max_neighbors>max_configured_neighbors)throw std::invalid_argument("mesh capacity configuration");}
 static bool can_add(std::uint64_t value,std::uint64_t amount=1){return value<=UINT64_MAX-amount;}
 bool advance_energy(std::uint64_t at){for(auto& n:nodes)if(!n.second->energy.advance_to(at))return false;return true;}
 Status enqueue(Event e){if(e.time<time)return Status::INVALID;if(events.size()>=65536)return Status::CAPACITY;if(order==UINT64_MAX)return Status::OVERFLOW_ERROR;e.order=order++;events.push_back(e);return Status::OK;}
 void expire(){for(auto& n:nodes)for(auto it=n.second->neighbors.begin();it!=n.second->neighbors.end();)if(time>=it->second)it=n.second->neighbors.erase(it);else ++it;}
};
Mesh::Mesh():Mesh(Config{}){}Mesh::Mesh(Config config):p(new Impl(config)){}Mesh::~Mesh()=default;
Status Mesh::add_node(std::uint64_t id,std::vector<uim_s1::Point> pts){return add_node(id,std::move(pts),p->config.energy);}
Status Mesh::add_node(std::uint64_t id,std::vector<uim_s1::Point> pts,uim_energy::Config energy){if(!id||p->nodes.count(id)||pts.empty()||pts.size()>1024||pts[0].time_ns!=0)return Status::INVALID;for(std::size_t i=1;i<pts.size();++i)if(pts[i].time_ns<=pts[i-1].time_ns)return Status::INVALID;if(p->nodes.size()>=p->config.max_nodes)return Status::CAPACITY;std::uint64_t initial=energy.initial_uj;for(const auto& node:p->nodes){if(initial>UINT64_MAX-node.second->energy.snapshot().initial_uj)return Status::CAPACITY;initial+=node.second->energy.snapshot().initial_uj;}try{p->nodes.emplace(id,std::make_unique<Impl::Node>(id,std::move(pts),energy));}catch(const std::invalid_argument&){return Status::INVALID;}return Status::OK;}
Status Mesh::set_link(std::uint64_t a,std::uint64_t b,bool up,std::uint64_t at){if(a==b||!p->nodes.count(a)||!p->nodes.count(b))return Status::INVALID;return p->enqueue({at,0,a,b,0,up,{}});}
Status Mesh::set_online(std::uint64_t id,bool online,std::uint64_t at){if(!p->nodes.count(id))return Status::INVALID;return p->enqueue({at,0,id,0,0,online,{}});}
Status Mesh::hello(std::uint64_t src,std::uint64_t at){if(!p->nodes.count(src)||at<p->time)return Status::INVALID;if(at>UINT64_MAX-101||p->nodes.at(src)->next==UINT64_MAX)return Status::OVERFLOW_ERROR;Impl::Event e{at,0,src,0,1,false,{}};e.hello=true;return p->enqueue(e);}
Status Mesh::send_sample(std::uint64_t src,std::uint64_t dst,std::uint32_t hops,std::uint64_t at){if(!p->nodes.count(src)||!p->nodes.count(dst)||src==dst||at<p->time||!hops)return Status::INVALID;if(at==UINT64_MAX||p->nodes.at(src)->next==UINT64_MAX)return Status::OVERFLOW_ERROR;Impl::Event e{at,0,src,dst,1,false,{}};e.hops=hops;return p->enqueue(e);}
Status Mesh::send_routed_sample(std::uint64_t src,std::uint64_t dst,const std::vector<std::uint64_t>& path,std::uint64_t at){if(!p->nodes.count(src)||!p->nodes.count(dst)||src==dst||at<p->time||path.size()<2||path.size()>100||path.front()!=src||path.back()!=dst)return Status::INVALID;if(at==UINT64_MAX||p->nodes.at(src)->next==UINT64_MAX)return Status::OVERFLOW_ERROR;std::set<std::uint64_t> unique(path.begin(),path.end());if(unique.size()!=path.size())return Status::INVALID;for(auto id:path)if(!p->nodes.count(id))return Status::INVALID;Impl::Event e{at,0,src,dst,4,false,{}};e.hops=static_cast<std::uint32_t>(path.size()-1);e.route_path=path;return p->enqueue(e);}
Status Mesh::advertise_route(std::uint64_t src,std::uint64_t dst,const std::vector<std::uint64_t>& path,std::uint64_t expected,std::uint16_t quality,std::uint64_t expires,std::uint64_t at){if(!p->nodes.count(src)||!p->nodes.count(dst)||src==dst||at<p->time||expires<=at||!quality||quality>1000||path.size()<2||path.size()>100||path.front()!=src||path.back()!=dst)return Status::INVALID;std::set<std::uint64_t> unique(path.begin(),path.end());if(unique.size()!=path.size())return Status::INVALID;for(auto id:path)if(!p->nodes.count(id))return Status::INVALID;Impl::Event e{at,0,src,dst,5,false,{src,dst,0,at,0}};e.route_path=path;e.advertised_forward_energy=expected;e.advertised_quality=quality;e.advertised_expiry=expires;return p->enqueue(e);}
Status Mesh::run_until(std::uint64_t end){if(end<p->time)return Status::INVALID;
 while(!p->events.empty()){
 auto it=std::min_element(p->events.begin(),p->events.end(),[](const auto&a,const auto&b){return std::tie(a.time,a.kind,a.source,a.order)<std::tie(b.time,b.kind,b.source,b.order);});if(it->time>end)break;auto e=*it;
 p->events.erase(it);if(!p->advance_energy(e.time))return Status::OVERFLOW_ERROR;p->time=e.time;p->expire();
 if(e.kind==0){if(!e.destination){auto& n=*p->nodes.at(e.source);n.online=e.up;if(!e.up)n.neighbors.clear();}else {auto pair=std::minmax(e.source,e.destination);if(e.up)p->links.insert(pair);else p->links.erase(pair);}continue;}
 auto& node=*p->nodes.at(e.kind==3||e.kind==6?e.destination:e.source);
 if(!node.online){if(!Impl::can_add(p->totals.drop_offline))return Status::OVERFLOW_ERROR;++p->totals.drop_offline;continue;}
 auto deny_energy=[&](){if(!Impl::can_add(p->totals.drop_energy))return false;++p->totals.drop_energy;return true;};
 if(e.kind==1||e.kind==2||e.kind==4||e.kind==5){
 if(e.time==UINT64_MAX)return Status::OVERFLOW_ERROR;
 const auto receives=e.kind==4?std::size_t{1}:p->nodes.size()-1;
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
 for(const auto& target:p->nodes){if(target.first==e.source)continue;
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
 if(e.hello){if(e.time>UINT64_MAX-100)return Status::OVERFLOW_ERROR;if(!node.neighbors.count(e.source)&&node.neighbors.size()>=p->config.max_neighbors){if(!Impl::can_add(p->totals.drop_capacity))return Status::OVERFLOW_ERROR;++p->totals.drop_capacity;continue;}node.neighbors[e.source]=e.time+100;continue;}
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
 p->expire();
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

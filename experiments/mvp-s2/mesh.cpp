#include "mesh.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <stdexcept>
#include <tuple>
namespace uim_s2 {
struct Mesh::Impl {
 struct Node {uim_s1::Runtime runtime;void* storage=nullptr;uim_s1_device_t* core=nullptr;std::uint64_t next=1;std::map<std::uint64_t,std::uint64_t> neighbors;std::set<std::pair<std::uint64_t,std::uint64_t>> seen;std::vector<Delivery> inbox;
 Node(std::uint64_t id,std::vector<uim_s1::Point> pts):runtime(std::move(pts)){auto a=std::max(uim_s1_storage_alignment(),sizeof(void*));if(posix_memalign(&storage,a,uim_s1_storage_size()))throw std::bad_alloc();auto h=runtime.hal();auto pr=runtime.provider();if(uim_s1_init(storage,uim_s1_storage_size(),id,&h,&pr,&core)||uim_s1_discover(core)){if(core)uim_s1_deinit(core);std::free(storage);throw std::runtime_error("core initialization");}}
 ~Node(){uim_s1_deinit(core);std::free(storage);}};
 struct Event {std::uint64_t time,order,source,destination;int kind;bool up;Delivery data{};};
 std::map<std::uint64_t,std::unique_ptr<Node>> nodes;std::vector<Event> events;std::uint64_t time=0,order=0;bool link=false;Stats totals;Event last{};bool has_last=false;
 Status enqueue(Event e){if(e.time<time)return Status::INVALID;if(events.size()>=4096)return Status::CAPACITY;if(order==UINT64_MAX)return Status::OVERFLOW_ERROR;e.order=order++;events.push_back(e);return Status::OK;}
 void expire(){for(auto& n:nodes)for(auto it=n.second->neighbors.begin();it!=n.second->neighbors.end();)if(time>=it->second)it=n.second->neighbors.erase(it);else ++it;}
};
Mesh::Mesh():p(new Impl){}Mesh::~Mesh()=default;
Status Mesh::add_node(std::uint64_t id,std::vector<uim_s1::Point> pts){if(!id||p->nodes.count(id)||pts.empty()||pts.size()>1024||pts[0].time_ns!=0)return Status::INVALID;for(std::size_t i=1;i<pts.size();++i)if(pts[i].time_ns<=pts[i-1].time_ns)return Status::INVALID;if(p->nodes.size()>=2)return Status::CAPACITY;p->nodes.emplace(id,std::make_unique<Impl::Node>(id,std::move(pts)));return Status::OK;}
Status Mesh::set_link(bool up,std::uint64_t at){return p->enqueue({at,0,0,0,0,up,{}});}
Status Mesh::hello(std::uint64_t src,std::uint64_t at){if(!p->nodes.count(src)||at<p->time)return Status::INVALID;if(at>UINT64_MAX-101||p->nodes.at(src)->next==UINT64_MAX)return Status::OVERFLOW_ERROR;return p->enqueue({at,0,src,0,1,false,{}});}
Status Mesh::send_sample(std::uint64_t src,std::uint64_t dst,std::uint64_t at){if(!p->nodes.count(src)||!p->nodes.count(dst)||src==dst||at<p->time)return Status::INVALID;if(at==UINT64_MAX||p->nodes.at(src)->next==UINT64_MAX)return Status::OVERFLOW_ERROR;return p->enqueue({at,0,src,dst,2,false,{}});}
Status Mesh::run_until(std::uint64_t end){if(end<p->time)return Status::INVALID;while(!p->events.empty()){auto it=std::min_element(p->events.begin(),p->events.end(),[](const auto&a,const auto&b){return std::tie(a.time,a.kind,a.source,a.order)<std::tie(b.time,b.kind,b.source,b.order);});if(it->time>end)break;auto e=*it;p->events.erase(it);p->time=e.time;p->expire();if(e.kind==0){p->link=e.up;continue;}if(e.kind<3){auto& n=*p->nodes.at(e.source);if(n.next==UINT64_MAX)return Status::OVERFLOW_ERROR;const std::size_t receives=p->nodes.size()-1;if(p->events.size()+receives>4096)return Status::CAPACITY;if(p->order>UINT64_MAX-receives)return Status::OVERFLOW_ERROR;Delivery d{e.source,e.destination,n.next,e.time,0};if(e.kind==2){n.runtime.set_time(e.time);uim_s1_sample_t sample{};if(uim_s1_sample(n.core,11,&sample)!=S1_OK)return Status::INVALID;d.temperature_mdegc=sample.temperature_mdegc;}++n.next;++p->totals.tx;if(!p->link){p->totals.drop_link+=receives;continue;}for(const auto& target:p->nodes){if(target.first==e.source)continue;auto copy=e;copy.time=e.time+1;copy.destination=target.first;copy.kind=e.kind==1?3:4;copy.data=d;if(copy.kind==4){p->last=copy;p->has_last=true;}auto status=p->enqueue(copy);if(status!=Status::OK)return status;}continue;}
 if(!p->link){++p->totals.drop_link;continue;}++p->totals.rx;auto& n=*p->nodes.at(e.destination);if(e.kind==3){if(!n.neighbors.count(e.source)&&n.neighbors.size()>=4){++p->totals.drop_capacity;continue;}n.neighbors[e.source]=e.time+100;}else{auto id=std::make_pair(e.data.origin,e.data.sequence);if(n.seen.count(id)){++p->totals.duplicate;continue;}if(n.seen.size()>=1024){++p->totals.drop_capacity;continue;}n.seen.insert(id);if(e.data.destination==e.destination)n.inbox.push_back(e.data);}}
 p->time=end;p->expire();return Status::OK;}
std::vector<std::uint64_t> Mesh::neighbors(std::uint64_t id)const{std::vector<std::uint64_t> out;for(const auto& item:p->nodes.at(id)->neighbors)out.push_back(item.first);return out;}
const std::vector<Delivery>& Mesh::deliveries(std::uint64_t id)const{return p->nodes.at(id)->inbox;}
const void* Mesh::core_handle(std::uint64_t id)const{return p->nodes.at(id)->core;}
Status Mesh::test_set_sequence(std::uint64_t id,std::uint64_t next){if(!p->nodes.count(id)||!next)return Status::INVALID;p->nodes.at(id)->next=next;return Status::OK;}
Status Mesh::test_replay_last(std::uint64_t at){if(!p->has_last||at<p->time)return Status::INVALID;auto e=p->last;e.time=at;return p->enqueue(e);}
Stats Mesh::stats()const{return p->totals;}std::uint64_t Mesh::now()const{return p->time;}
}

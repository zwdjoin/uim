#include "mesh.hpp"
#include <fstream>
#include <iterator>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <iostream>
using uim_s3::Mesh;using uim_s3::Status;
void check(bool x){if(!x)throw std::runtime_error("S3 independent assertion failed");}
void nodes(Mesh&m,unsigned n){for(unsigned i=1;i<=n;++i)check(m.add_node(i,{{0,25000}})==Status::OK);}
void chain(Mesh&m,unsigned n){nodes(m,n);for(unsigned i=1;i<n;++i)check(m.set_link(i,i+1,true,0)==Status::OK);}
int main(int argc,char**argv){try{
 check(argc==2);std::ostringstream actual;Mesh m;chain(m,10);std::set<const void*> handles;
 for(unsigned i=1;i<=10;++i){check(m.neighbors(i).empty());check(m.core_handle(i)!=nullptr);handles.insert(m.core_handle(i));}check(handles.size()==10);actual<<"core instances 10\n";
 for(unsigned i=1;i<=10;++i){check(m.hello(i,0)==Status::OK);}check(m.run_until(1)==Status::OK);
 for(unsigned i=1;i<=10;++i){std::vector<std::uint64_t> expected;if(i>1)expected.push_back(i-1);if(i<10)expected.push_back(i+1);check(m.neighbors(i)==expected);}actual<<"chain local neighbors verified\n";
 check(m.send_sample(1,10,9,2)==Status::OK);check(m.run_until(30)==Status::OK);check(m.deliveries(10).size()==1);auto d=m.deliveries(10).at(0);check(d.origin==1&&d.destination==10&&d.sequence==2&&d.time_ns==2&&d.temperature_mdegc==25000);actual<<"hop 9 destination deliveries 1\n";
 check(m.send_sample(1,10,8,31)==Status::OK);check(m.run_until(60)==Status::OK);check(m.deliveries(10).size()==1);actual<<"hop 8 destination deliveries 0\n";
 check(m.set_online(5,false,61)==Status::OK);check(m.send_sample(1,10,9,61)==Status::OK);check(m.run_until(90)==Status::OK);check(m.deliveries(10).size()==1&&m.neighbors(5).empty());actual<<"offline 5 destination deliveries 0\n";
 check(m.set_online(5,true,91)==Status::OK);check(m.hello(5,91)==Status::OK);check(m.send_sample(1,10,9,92)==Status::OK);check(m.run_until(120)==Status::OK);check(m.deliveries(10).size()==2&&m.deliveries(10).back().sequence==5);actual<<"restored 5 new message deliveries 1\n";
 {Mesh ring;chain(ring,3);check(ring.set_link(1,3,true,0)==Status::OK);check(ring.send_sample(1,3,10,0)==Status::OK);check(ring.run_until(30)==Status::OK);check(ring.deliveries(3).size()==1&&ring.stats().duplicate>0);}actual<<"cycle destination deliveries 1\n";
 {Mesh a,b;chain(a,3);chain(b,3);check(b.add_node(4,{{0,-5000}})==Status::OK);for(Mesh*p:{&a,&b}){check(p->hello(1,0)==Status::OK);check(p->send_sample(1,3,2,2)==Status::OK);check(p->run_until(20)==Status::OK);}check(a.deliveries(3).size()==1&&b.deliveries(3).size()==1);check(a.neighbors(2)==b.neighbors(2));auto x=a.stats(),y=b.stats();check(x.tx==y.tx&&x.rx==y.rx&&x.duplicate==y.duplicate);check(b.deliveries(4).empty()&&b.neighbors(4).empty());}actual<<"isolated node local behavior unchanged\n";
 check(m.add_node(11,{{0,0}})==Status::CAPACITY);check(m.run_until(119)==Status::INVALID);check(m.send_sample(1,10,0,120)==Status::INVALID);check(m.hello(1,std::numeric_limits<std::uint64_t>::max())==Status::OVERFLOW_ERROR);
 {Mesh configured({100,99});for(unsigned i=1;i<=100;++i){check(configured.add_node(i,{{0,25000}})==Status::OK);if(i>1)check(configured.set_link(1,i,true,0)==Status::OK);check(configured.hello(i,0)==Status::OK);}check(configured.add_node(101,{{0,25000}})==Status::CAPACITY);check(configured.run_until(1)==Status::OK);check(configured.neighbors(1).size()==99);check(configured.stats().drop_capacity==0);}
 {Mesh bounded({12,10});for(unsigned i=1;i<=12;++i){check(bounded.add_node(i,{{0,25000}})==Status::OK);if(i>1)check(bounded.set_link(1,i,true,0)==Status::OK);check(bounded.hello(i,0)==Status::OK);}check(bounded.run_until(1)==Status::OK);check(bounded.neighbors(1).size()==10);check(bounded.stats().drop_capacity>0);}
 {bool rejected=false;try{Mesh invalid({101,99});}catch(const std::invalid_argument&){rejected=true;}check(rejected);}
 {Mesh edge;nodes(edge,2);check(edge.test_set_sequence(1,std::numeric_limits<std::uint64_t>::max())==Status::OK);check(edge.send_sample(1,2,1,0)==Status::OVERFLOW_ERROR);check(edge.stats().tx==0);}
 {Mesh ttl;chain(ttl,3);check(ttl.test_set_ttl_drops(std::numeric_limits<std::uint64_t>::max())==Status::OK);check(ttl.send_sample(1,3,1,0)==Status::OK);check(ttl.run_until(10)==Status::OVERFLOW_ERROR);check(ttl.stats().drop_ttl==std::numeric_limits<std::uint64_t>::max());}
 {Mesh queue;nodes(queue,2);for(unsigned i=0;i<65536;++i)check(queue.hello(1,0)==Status::OK);check(queue.hello(1,0)==Status::CAPACITY);check(queue.stats().tx==0);}
 std::ifstream f(argv[1]);std::string expected((std::istreambuf_iterator<char>(f)),{});expected=expected.substr(0,expected.find("---DEMO---\n"));check(actual.str()==expected);std::cout<<actual.str();return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

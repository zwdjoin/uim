#include "mesh.hpp"
#include <fstream>
#include <iterator>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <iostream>
using uim_s2::Mesh;using uim_s2::Status;
void check(bool x){if(!x)throw std::runtime_error("S2 independent contract assertion");}
void setup(Mesh& m){check(m.add_node(1,{{0,25000}})==Status::OK);check(m.add_node(2,{{0,-5000}})==Status::OK);}
int main(int argc,char**argv){try{
 check(argc==2);std::ostringstream actual;Mesh m;setup(m);
 check(m.core_handle(1)!=nullptr&&m.core_handle(2)!=nullptr&&m.core_handle(1)!=m.core_handle(2));
 check(m.neighbors(1).empty()&&m.neighbors(2).empty());actual<<"initial neighbors 0 0\n";
 check(m.set_link(true,0)==Status::OK);check(m.hello(1,0)==Status::OK);check(m.hello(2,0)==Status::OK);check(m.run_until(1)==Status::OK);
 check(m.neighbors(1)==std::vector<std::uint64_t>{2});check(m.neighbors(2)==std::vector<std::uint64_t>{1});actual<<"hello neighbors 2 1\n";
 check(m.send_sample(1,2,2)==Status::OK);check(m.send_sample(2,1,2)==Status::OK);check(m.run_until(3)==Status::OK);
 const auto a=m.deliveries(2).at(0),b=m.deliveries(1).at(0);
 check(a.origin==1&&a.destination==2&&a.sequence==2&&a.time_ns==2&&a.temperature_mdegc==25000);
 check(b.origin==2&&b.destination==1&&b.sequence==2&&b.time_ns==2&&b.temperature_mdegc==-5000);
 actual<<"sample 1 2 25000\nsample 2 1 -5000\n";
 check(m.set_link(false,4)==Status::OK);check(m.send_sample(1,2,4)==Status::OK);check(m.run_until(5)==Status::OK);check(m.deliveries(2).size()==1);actual<<"link down delivery 0\n";
 check(m.set_link(true,6)==Status::OK);check(m.send_sample(1,2,6)==Status::OK);check(m.run_until(7)==Status::OK);check(m.deliveries(2).size()==2&&m.deliveries(2).back().sequence==4);actual<<"link restored delivery 1\n";
 std::ifstream f(argv[1]);std::string expected((std::istreambuf_iterator<char>(f)),{});check(actual.str()==expected);
 check(m.run_until(101)==Status::OK);check(m.neighbors(1).empty()&&m.neighbors(2).empty());
 check(m.hello(1,102)==Status::OK);check(m.run_until(103)==Status::OK);check(m.neighbors(2)==std::vector<std::uint64_t>{1});check(m.neighbors(1).empty());
 check(m.run_until(102)==Status::INVALID);check(m.hello(1,102)==Status::INVALID);
 check(m.send_sample(0,2,103)==Status::INVALID);check(m.add_node(3,{{0,0}})==Status::CAPACITY);
 {Mesh other;setup(other);check(other.neighbors(1).empty());check(other.deliveries(1).empty());}
 check(m.core_handle(1)!=nullptr);check(m.deliveries(2).size()==2);
 {Mesh full;setup(full);for(unsigned i=0;i<4096;++i)check(full.hello(1,0)==Status::OK);check(full.hello(1,0)==Status::CAPACITY);}
 {Mesh edge;setup(edge);check(edge.hello(1,std::numeric_limits<std::uint64_t>::max())==Status::OVERFLOW_ERROR);}
 {Mesh dedup;setup(dedup);check(dedup.set_link(true,0)==Status::OK);
  check(dedup.send_sample(1,2,0)==Status::OK);check(dedup.run_until(1)==Status::OK);
  check(dedup.test_replay_last(2)==Status::OK);check(dedup.run_until(2)==Status::OK);
  check(dedup.deliveries(2).size()==1&&dedup.stats().duplicate==1);
  for(unsigned i=1;i<1025;++i){check(dedup.send_sample(1,2,2*i+1)==Status::OK);check(dedup.run_until(2*i+2)==Status::OK);}
  check(dedup.deliveries(2).size()==1024&&dedup.stats().drop_capacity==1);
 }
 {Mesh seq;setup(seq);check(seq.set_link(true,0)==Status::OK);
  check(seq.test_set_sequence(1,std::numeric_limits<std::uint64_t>::max())==Status::OK);
  check(seq.send_sample(1,2,0)==Status::OVERFLOW_ERROR);
  check(seq.stats().tx==0&&seq.deliveries(2).empty());
 }
 {Mesh down_tx;setup(down_tx);
  check(down_tx.hello(1,0)==Status::OK);
  check(down_tx.send_sample(1,2,0)==Status::OK);
  check(down_tx.set_link(true,1)==Status::OK);
  check(down_tx.run_until(1)==Status::OK);
  check(down_tx.deliveries(2).empty());
  check(down_tx.neighbors(1).empty()&&down_tx.neighbors(2).empty());
 }
 {Mesh down_rx;setup(down_rx);
  check(down_rx.set_link(true,0)==Status::OK);
  check(down_rx.hello(1,0)==Status::OK);
  check(down_rx.send_sample(1,2,0)==Status::OK);
  check(down_rx.set_link(false,1)==Status::OK);
  check(down_rx.run_until(1)==Status::OK);
  check(down_rx.deliveries(2).empty());
  check(down_rx.neighbors(1).empty()&&down_rx.neighbors(2).empty());
 }
 std::cout<<actual.str();return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

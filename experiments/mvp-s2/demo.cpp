#include "mesh.hpp"
#include <iostream>
int main(){using namespace uim_s2;Mesh m;if(m.add_node(1,{{0,25000}})!=Status::OK||m.add_node(2,{{0,-5000}})!=Status::OK)return 1;m.set_link(true,0);m.hello(1,0);m.hello(2,0);m.send_sample(1,2,2);m.send_sample(2,1,3);if(m.run_until(4)!=Status::OK)return 1;for(auto id:{1,2})for(const auto& d:m.deliveries(id))std::cout<<d.origin<<" -> "<<d.destination<<" #"<<d.sequence<<" @"<<d.time_ns<<" "<<d.temperature_mdegc<<"\n";return 0;}

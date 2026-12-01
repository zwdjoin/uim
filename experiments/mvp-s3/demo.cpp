#include "mesh.hpp"
#include <iostream>
int main(){uim_s3::Mesh m;for(std::uint64_t i=1;i<=10;++i){if(m.add_node(i,{{0,25000}})!=uim_s3::Status::OK)return 1;if(i>1)m.set_link(i-1,i,true,0);}m.send_sample(1,10,9,0);if(m.run_until(20)!=uim_s3::Status::OK||m.deliveries(10).size()!=1)return 1;const auto& d=m.deliveries(10)[0];std::cout<<d.origin<<" -> "<<d.destination<<" "<<d.temperature_mdegc<<"\n";return 0;}

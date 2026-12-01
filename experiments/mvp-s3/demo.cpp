#include "mesh.hpp"
#include <iostream>
#include <stdexcept>
namespace {
void checked(uim_s3::Status value){if(value!=uim_s3::Status::OK)throw std::runtime_error("mesh operation failed");}
void hello_all(uim_s3::Mesh& mesh,std::uint64_t at){for(std::uint64_t id=1;id<=10;++id)checked(mesh.hello(id,at));}
}
int main(){try{
 uim_s3::Mesh mesh;
 for(std::uint64_t id=1;id<=10;++id){checked(mesh.add_node(id,{{0,25000}}));if(id>1)checked(mesh.set_link(id-1,id,true,0));}
 hello_all(mesh,0);checked(mesh.run_until(1));
 for(std::uint64_t id=1;id<=10;++id){std::vector<std::uint64_t> expected;if(id>1)expected.push_back(id-1);if(id<10)expected.push_back(id+1);if(mesh.neighbors(id)!=expected)throw std::runtime_error("neighbor mismatch");}
 std::cout<<"neighbors=chain\n";
 checked(mesh.send_sample(1,10,9,2));checked(mesh.run_until(20));
 if(mesh.deliveries(10).size()!=1)throw std::runtime_error("initial delivery mismatch");
 const auto first=mesh.deliveries(10).front();
 if(first.origin!=1||first.destination!=10||first.temperature_mdegc!=25000)throw std::runtime_error("sample mismatch");
 std::cout<<"delivered="<<mesh.deliveries(10).size()<<'\n';
 checked(mesh.set_online(5,false,21));checked(mesh.send_sample(1,10,9,22));checked(mesh.run_until(40));
 if(mesh.deliveries(10).size()!=1)throw std::runtime_error("offline delivery unexpected");
 std::cout<<"offline_delivered="<<mesh.deliveries(10).size()<<'\n';
 checked(mesh.set_online(5,true,41));hello_all(mesh,41);checked(mesh.run_until(42));
 if(mesh.neighbors(5)!=std::vector<std::uint64_t>{4,6})throw std::runtime_error("restored neighbors mismatch");
 checked(mesh.send_sample(1,10,9,43));checked(mesh.run_until(61));
 if(mesh.deliveries(10).size()!=2||mesh.deliveries(10).back().sequence==first.sequence)throw std::runtime_error("recovery delivery mismatch");
 std::cout<<"recovered_delivered="<<mesh.deliveries(10).size()<<'\n';
 return std::cout.flush()?0:1;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

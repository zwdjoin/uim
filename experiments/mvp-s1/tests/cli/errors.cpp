#include "cli.hpp"
#include <sstream>
#include <stdexcept>
#include <iostream>
namespace {
int count=0,calls=0;
void created(void*){++count;}
void fail_host(void*){throw std::runtime_error("fixture host failure");}
uim_s1_status_t fail_sample(uim_s1_device_t*,uint64_t,uim_s1_sample_t*){++calls;return S1_EPROVIDER;}
void require(bool b){if(!b)throw std::runtime_error("CLI error contract failed");}
}
int main(){
 const std::string valid=R"({"scenario_version":1,"device_id":"1","capabilities":[{"capability_id":"11","type":1}],"temperature_points":[{"time_ns":"0","temperature_mdegc":25000}],"samples_ns":["0","0"]})";
 const std::string manifest="{\"kind\":\"manifest\",\"device_id\":\"1\",\"revision\":\"1\",\"capability_count\":1,\"capabilities\":[{\"capability_id\":\"11\",\"type\":1}]}\n";
 try{
  uim_s1_cli::Hooks hooks;hooks.constructed=created;
  std::ostringstream out,err;
  require(uim_s1_cli::run_text("{}",out,err,hooks)==3);require(count==0&&out.str().empty());
  const std::string invalids[]={
   "null", "[]", "{\"scenario_version\":true}",
   valid+"{}", "\xEF\xBB\xBF"+valid,
   std::string(1048577,' '),
   R"({"scenario_version":1,"device_id":"1","capabilities":[],"temperature_points":[],"samples_ns":[]})"
  };
  for(const auto& input:invalids){
   out.str("");err.str("");
   require(uim_s1_cli::run_text(input,out,err,hooks)==3);
   require(count==0&&out.str().empty()&&!err.str().empty());
  }
  hooks.sample=fail_sample;out.str("");err.str("");
  require(uim_s1_cli::run_text(valid,out,err,hooks)==2);require(count==1&&calls==1);
  require(out.str()==manifest+"{\"kind\":\"error\",\"operation\":\"sample\",\"status\":-5}\n");
  hooks.constructed=fail_host;out.str("");err.str("");
  require(uim_s1_cli::run_text(valid,out,err,hooks)==4);require(out.str().empty()&&!err.str().empty());
  std::ostringstream broken;broken.setstate(std::ios::badbit);err.str("");hooks={};
  require(uim_s1_cli::run_text(valid,broken,err,hooks)==4);
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}return 0;
}

#include "cli.hpp"
#include "../third_party/nlohmann/3.11.3/json.hpp"
#include <set>
#include <fstream>
#include <ostream>
#include <limits>
#include <cstdlib>
#include <memory>
#include <stdexcept>
namespace uim_s1_cli {
using J=nlohmann::json;
struct Sax : nlohmann::json_sax<J> {
 J value; std::vector<J*> stack; std::vector<std::set<std::string>> keys; std::string key_name;
 bool put(J v,bool container=false) { if(stack.empty()){if(!value.is_null())return false;value=std::move(v);if(container)stack.push_back(&value);}else {auto* p=stack.back();if(p->is_array()){p->push_back(std::move(v));if(container)stack.push_back(&p->back());}else {(*p)[key_name]=std::move(v);if(container)stack.push_back(&(*p)[key_name]);}} return true; }
 bool null()override{return false;} bool boolean(bool)override{return false;}
 bool number_integer(number_integer_t v)override{return put(v);} bool number_unsigned(number_unsigned_t v)override{return put(v);}
 bool number_float(number_float_t,const string_t&)override{return false;}
 bool string(string_t& v)override{return put(v);} bool binary(binary_t&)override{return false;}
 bool start_object(std::size_t)override{if(stack.size()>=8)return false;keys.emplace_back();return put(J::object(),true);}
 bool key(string_t& k)override{if(!keys.back().insert(k).second)return false;key_name=k;return true;}
 bool end_object()override{keys.pop_back();stack.pop_back();return true;}
 bool start_array(std::size_t)override{if(stack.size()>=8)return false;return put(J::array(),true);} bool end_array()override{stack.pop_back();return true;}
 bool parse_error(std::size_t,const std::string&,const nlohmann::detail::exception&)override{return false;}
};
static void require(bool b){if(!b)throw std::invalid_argument("invalid scenario");}
static void fields(const J& j,std::set<std::string> names){require(j.is_object()&&j.size()==names.size());for(auto it=j.begin();it!=j.end();++it)require(names.count(it.key())!=0);}
static std::uint64_t u64(const J& j){require(j.is_string());auto s=j.get<std::string>();require(!s.empty()&&(s.size()==1||s[0]!='0'));std::uint64_t v=0;for(char c:s){require(c>='0'&&c<='9');auto d=static_cast<unsigned>(c-'0');require(v<=(UINT64_MAX-d)/10);v=v*10+d;}return v;}
static std::int64_t integer(const J& j,std::int64_t lo,std::int64_t hi){require(j.is_number_integer());if(j.is_number_unsigned()){auto v=j.get<std::uint64_t>();require(v<=static_cast<std::uint64_t>(hi));return static_cast<std::int64_t>(v);}auto v=j.get<std::int64_t>();require(v>=lo&&v<=hi);return v;}
static Scenario parse(const std::string& text){require(text.size()<=1048576&&text.compare(0,3,"\xef\xbb\xbf")!=0);Sax sax;require(J::sax_parse(text,&sax,J::input_format_t::json,true,false));const auto& j=sax.value;fields(j,{"scenario_version","device_id","capabilities","temperature_points","samples_ns"});require(integer(j.at("scenario_version"),1,1)==1);Scenario s{};s.device_id=u64(j.at("device_id"));require(s.device_id!=0);const auto& caps=j.at("capabilities");require(caps.is_array()&&caps.size()==1);fields(caps[0],{"capability_id","type"});require(u64(caps[0].at("capability_id"))==11&&integer(caps[0].at("type"),1,1)==1);const auto& pts=j.at("temperature_points");require(pts.is_array()&&!pts.empty()&&pts.size()<=1024);for(const auto& p:pts){fields(p,{"time_ns","temperature_mdegc"});auto t=u64(p.at("time_ns"));require(s.points.empty()?t==0:t>s.points.back().time_ns);s.points.push_back({t,static_cast<std::int32_t>(integer(p.at("temperature_mdegc"),INT32_MIN,INT32_MAX))});}const auto& ev=j.at("samples_ns");require(ev.is_array()&&ev.size()<=1024);for(const auto& e:ev){auto t=u64(e);require(s.events.empty()||t>=s.events.back().time_ns);s.events.push_back({t,s.events.size()});}return s;}
struct Context {uim_s1_device_t* d;std::ostream* out;const Hooks* hooks;int result=0;};
static void error(Context& c,const char* op,int status){*c.out<<"{\"kind\":\"error\",\"operation\":\""<<op<<"\",\"status\":"<<status<<"}\n";c.result=2;}
static void callback(void* u,const uim_s1::Event&) noexcept {auto& c=*static_cast<Context*>(u);if(c.result)return;try{uim_s1_sample_t v{};auto st=c.hooks->sample(c.d,11,&v);if(st){error(c,"sample",st);return;}*c.out<<"{\"kind\":\"sample\",\"device_id\":\""<<v.device_id<<"\",\"capability_id\":\""<<v.capability_id<<"\",\"time_ns\":\""<<v.time_ns<<"\",\"temperature_mdegc\":"<<v.temperature_mdegc<<"}\n";if(!*c.out)c.result=4;}catch(...){c.result=4;}}
static int finish_output(std::ostream& out,std::ostream& err,int result){
 try { out.flush(); if(out && result!=4)return result; } catch(...) {}
 err<<"host output failure\n";
 return 4;
}
int run_text(const std::string& text,std::ostream& out,std::ostream& err,const Hooks& hooks){Scenario s;try{s=parse(text);}catch(const std::bad_alloc&){err<<"host allocation failure\n";return 4;}catch(...){err<<"invalid scenario\n";return 3;}try{if(hooks.constructed)hooks.constructed(hooks.user);uim_s1::Runtime runtime(s.points);auto alignment=uim_s1_storage_alignment();void* raw=nullptr;if(posix_memalign(&raw,alignment<sizeof(void*)?sizeof(void*):alignment,uim_s1_storage_size())!=0)throw std::bad_alloc();std::unique_ptr<void,decltype(&std::free)> storage(raw,&std::free);auto hal=runtime.hal();auto provider=runtime.provider();Context c{nullptr,&out,&hooks};auto st=uim_s1_init(raw,uim_s1_storage_size(),s.device_id,&hal,&provider,&c.d);if(st){error(c,"init",st);return finish_output(out,err,2);}struct Guard{uim_s1_device_t* d;~Guard(){uim_s1_deinit(d);}} guard{c.d};st=uim_s1_discover(c.d);if(st){error(c,"discover",st);return finish_output(out,err,2);}uim_s1_manifest_t m{};st=uim_s1_manifest(c.d,&m);if(st){error(c,"manifest",st);return finish_output(out,err,2);}out<<"{\"kind\":\"manifest\",\"device_id\":\""<<m.device_id<<"\",\"revision\":\""<<m.revision<<"\",\"capability_count\":"<<m.capability_count<<",\"capabilities\":[{\"capability_id\":\""<<m.capabilities[0].capability_id<<"\",\"type\":"<<m.capabilities[0].type<<"}]}\n";runtime.run(s.events,callback,&c);return finish_output(out,err,c.result);}catch(...){err<<"host failure\n";return 4;}}
int main_entry(int argc,char** argv,std::ostream& out,std::ostream& err){if(argc!=3||std::string(argv[1])!="--scenario"){err<<"usage: uim-s1-cli --scenario FILE\n";return 3;}try{std::ifstream f(argv[2],std::ios::binary);if(!f){err<<"cannot read scenario\n";return 3;}std::string s;char b[4096];while(f){f.read(b,sizeof b);s.append(b,static_cast<std::size_t>(f.gcount()));if(s.size()>1048576){err<<"scenario too large\n";return 3;}}if(!f.eof()){err<<"cannot read scenario\n";return 3;}return run_text(s,out,err);}catch(...){err<<"host failure\n";return 4;}}
}

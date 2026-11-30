#pragma once
#include <iosfwd>
#include <string>
#include "runtime.hpp"
namespace uim_s1_cli {
struct Scenario { std::uint64_t device_id; std::vector<uim_s1::Point> points; std::vector<uim_s1::Event> events; };
struct Hooks { void (*constructed)(void*) = nullptr; uim_s1_status_t (*sample)(uim_s1_device_t*,std::uint64_t,uim_s1_sample_t*) = uim_s1_sample; void* user=nullptr; };
int run_text(const std::string&,std::ostream&,std::ostream&,const Hooks& = {});
int main_entry(int,char**,std::ostream&,std::ostream&);
}

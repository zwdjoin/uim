#include "engine.hpp"
#include <iostream>
int main(){try{const auto r=uim_s4::run();std::cout<<"cores="<<r.cores<<"\nbaseline_samples="<<r.baseline_samples<<"\noffline_samples="<<r.offline_samples<<"\nreplay="<<(r.replay_equal?"match":"mismatch")<<'\n';return r.replay_equal?0:1;}catch(...){std::cerr<<"S4 partial experiment failed\n";return 1;}}

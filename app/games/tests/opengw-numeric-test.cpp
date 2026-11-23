// SPDX-License-Identifier: MIT
#include <cassert>
#include <initializer_list>
#include <cmath>
#include <limits>
#include <cstdio>
#include "sincos.h"
int main(){
    make_sin_cos_tables();
    for(int i=-10000;i<=10000;++i){
        const float angle=i*.01f;
        assert(std::isfinite(get_sin(angle))&&std::isfinite(get_cos(angle)));
        assert(std::fabs(get_sin(angle)-std::sin(angle))<.005f);
        assert(std::fabs(get_cos(angle)-std::cos(angle))<.005f);
    }
    assert(std::fabs(get_cos(-1e-15f)-1.f)<.005f);
    for(float value:{std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}){
        assert(get_sin(value)==0.f);assert(get_cos(value)==1.f);
    }
    puts("OpenGW numeric test passed: rotations, wrap boundaries and invalid angles");
}

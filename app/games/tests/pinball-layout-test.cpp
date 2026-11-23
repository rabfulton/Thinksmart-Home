// Original ThinkSmart Home viewport checks, MIT. No game data required.
#include "../pinball-layout.h"
#include <cassert>
#include <cstdio>
int main() {
    using thinksmart_pinball::layout;
    for(auto size:{std::pair<int,int>{800,1280},{1280,800},{600,1024},{1024,600},{800,800}}) {
        const auto view=layout(size.first,size.second,600,416,376);
        assert(view.portrait==(size.first<size.second));
        assert(view.sourceWidth==(view.portrait?376:600)&&view.sourceHeight==416);
        assert(view.w>0&&view.h>0&&view.x>=0&&view.y>=0);
        assert(view.x+view.w<=size.first&&view.y+view.h<=size.second);
        assert(std::abs(double(view.w)/view.h-double(view.sourceWidth)/view.sourceHeight)<0.005);
        assert(std::abs((size.first-view.w)-2*view.x)<=1);
        assert(std::abs((size.second-view.h)-2*view.y)<=1);
    }
    assert(layout(800,1280,600,416,900).sourceWidth==600);
    assert(layout(800,1280,600,416,0).sourceWidth==600);
    assert(layout(0,1280,600,416,376).w==0);
    assert(layout(800,1280,600,0,376).h==0);
    puts("Pinball portrait crop, complete-table fit, aspect ratio and rotation checks passed");
}

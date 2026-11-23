// Original ThinkSmart Home viewport geometry, MIT.
#pragma once
#include <algorithm>
#include <cmath>

namespace thinksmart_pinball {
struct View {
    int x=0,y=0,w=0,h=0,sourceWidth=0,sourceHeight=0;
    float scale=0;
    bool portrait=false;
};
inline View layout(int width,int height,int textureWidth,int textureHeight,int boardWidth) {
    View result;
    if(width<=0||height<=0||textureWidth<=0||textureHeight<=0)return result;
    result.portrait=width<height;
    result.sourceWidth=result.portrait&&boardWidth>0?std::min(boardWidth,textureWidth):textureWidth;
    result.sourceHeight=textureHeight;
    result.scale=std::min(float(width)/result.sourceWidth,float(height)/result.sourceHeight);
    result.w=std::min(width,int(std::lround(result.sourceWidth*result.scale)));
    result.h=std::min(height,int(std::lround(result.sourceHeight*result.scale)));
    result.x=(width-result.w)/2;result.y=(height-result.h)/2;
    return result;
}
}

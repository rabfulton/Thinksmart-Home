/* SPDX-License-Identifier: MIT
 * Userspace Venus controls for the fixed, baseline low-latency call profile.
 * FFmpeg requests separate headers; this firmware needs joined SPS/PPS.
 */
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/ioctl.h>
#include <linux/videodev2.h>

int thinksmart_venus_configure_encoder(void);
int thinksmart_venus_configure_encoder(void)
{
    DIR *directory=opendir("/proc/self/fd");
    if(!directory)return errno;
    struct dirent *entry;
    int result=ENODEV;
    while((entry=readdir(directory))) {
        char *end=NULL;long descriptor=strtol(entry->d_name,&end,10);
        if(!entry->d_name[0]||*end||descriptor<0)continue;
        struct v4l2_capability capability={0};
        if(ioctl((int)descriptor,VIDIOC_QUERYCAP,&capability)<0)continue;
        if(strcmp((const char*)capability.driver,"qcom-venus") ||
           !strstr((const char*)capability.card,"encoder"))continue;
        struct v4l2_ext_control controls[]={
            {.id=V4L2_CID_MPEG_VIDEO_HEADER_MODE,.value=V4L2_MPEG_VIDEO_HEADER_MODE_JOINED_WITH_1ST_FRAME},
            {.id=V4L2_CID_MPEG_VIDEO_H264_PROFILE,.value=V4L2_MPEG_VIDEO_H264_PROFILE_BASELINE},
            {.id=V4L2_CID_MPEG_VIDEO_H264_LEVEL,.value=V4L2_MPEG_VIDEO_H264_LEVEL_3_2}
        };
        struct v4l2_ext_controls set={.ctrl_class=V4L2_CTRL_CLASS_MPEG,.count=3,.controls=controls};
        result=ioctl((int)descriptor,VIDIOC_S_EXT_CTRLS,&set)<0?errno:0;
        break;
    }
    closedir(directory);
    return result;
}

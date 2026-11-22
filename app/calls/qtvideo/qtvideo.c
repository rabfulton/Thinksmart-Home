/* SPDX-License-Identifier: MIT
 * Native Qt video bridge. Frames live only in the private runtime directory.
 * Baresip/libre are separate BSD-licensed dependencies, not imported code here.
 */
#include <re.h>
#include <rem.h>
#include <baresip.h>
#include "../../callframe.h"
#include <gst/app/gstappsink.h>
#include <gst/video/video.h>
#include <libswscale/swscale.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <linux/input.h>
#include <unistd.h>

struct vidsrc_st {
    GstElement *pipeline;
    vidsrc_frame_h *frameh;
    void *arg;
    int coverfd;
    struct tmr privacy;
};
struct vidisp_st { int fd; struct vidframe *rgb; struct SwsContext *conversion; uint32_t sequence; };
static struct vidsrc *source;
static struct vidisp *display_device;
static struct vidsrc_st *preview_source;
static struct vidisp_st *preview_display;
static void preview_stop(void);

/* Discover by switch capability, not a changing event number. This is our own
   implementation of the Linux input ABI; a covered/unknown lens fails closed. */
static int cover_device(void)
{
    for (int i=0;i<32;++i) {
        char path[64]; re_snprintf(path,sizeof(path),"/dev/input/event%d",i);
        int fd=open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
        if(fd<0)continue;
        unsigned long bits=0;
        if(ioctl(fd,EVIOCGBIT(EV_SW,sizeof(bits)),&bits)>=0 && (bits & (1UL<<SW_CAMERA_LENS_COVER)))return fd;
        close(fd);
    }
    return -1;
}
static bool covered(int fd)
{
    unsigned long state=0;
    return fd<0 || ioctl(fd,EVIOCGSW(sizeof(state)),&state)<0 || (state & (1UL<<SW_CAMERA_LENS_COVER));
}
static void privacy_check(void *arg)
{
    struct vidsrc_st *st=arg;
    if(covered(st->coverfd)) {
        if(st==preview_source){preview_stop();return;}
        gst_element_set_state(st->pipeline,GST_STATE_NULL);
        return; /* Only a fresh explicit video call may reopen the camera. */
    }
    tmr_start(&st->privacy,250,privacy_check,st);
}

static GstFlowReturn sample_ready(GstAppSink *sink, gpointer arg)
{
    struct vidsrc_st *st = arg;
    GstSample *sample = gst_app_sink_pull_sample(sink);
    GstVideoInfo info;
    GstVideoFrame image;
    struct vidframe frame = {0};
    if (!sample) return GST_FLOW_ERROR;
    if (!gst_video_info_from_caps(&info, gst_sample_get_caps(sample)) ||
        !gst_video_frame_map(&image, &info, gst_sample_get_buffer(sample), GST_MAP_READ)) {
        gst_sample_unref(sample); return GST_FLOW_ERROR;
    }
    frame.fmt = VID_FMT_NV12;
    frame.size.w = GST_VIDEO_INFO_WIDTH(&info);
    frame.size.h = GST_VIDEO_INFO_HEIGHT(&info);
    for (int i = 0; i < 2; ++i) {
        frame.data[i] = GST_VIDEO_FRAME_PLANE_DATA(&image, i);
        frame.linesize[i] = GST_VIDEO_FRAME_PLANE_STRIDE(&image, i);
    }
    st->frameh(&frame, tmr_jiffies_usec(), st->arg);
    gst_video_frame_unmap(&image);
    gst_sample_unref(sample);
    return GST_FLOW_OK;
}

static void source_destroy(void *arg)
{
    struct vidsrc_st *st = arg;
    tmr_cancel(&st->privacy);
    if (st->pipeline) {
        gst_element_set_state(st->pipeline, GST_STATE_NULL);
        gst_object_unref(st->pipeline);
    }
    if(st->coverfd>=0)close(st->coverfd);
}

static int source_alloc(struct vidsrc_st **out, const struct vidsrc *vs,
    struct vidsrc_prm *prm, const struct vidsz *size, const char *fmt,
    const char *device, vidsrc_frame_h *frameh, vidsrc_packet_h *packeth,
    vidsrc_error_h *errorh, void *arg)
{
    (void)vs; (void)fmt; (void)device; (void)packeth; (void)errorh;
    if (!out || !prm || !size || !frameh || size->w > TS_CALL_FRAME_MAX_WIDTH || size->h > TS_CALL_FRAME_MAX_HEIGHT)
        return EINVAL;
    struct vidsrc_st *st = mem_zalloc(sizeof(*st), source_destroy);
    if (!st) return ENOMEM;
    st->coverfd=cover_device();tmr_init(&st->privacy);
    if(covered(st->coverfd)){mem_deref(st);return EACCES;}
    st->frameh = frameh; st->arg = arg;
    char pipeline[1024];
    /* libcamera handles sensor rotation and the RAW10 GPU ISP. Never guess a /dev/video index. */
    re_snprintf(pipeline, sizeof(pipeline),
        "libcamerasrc ! video/x-raw,width=1280,height=960,format=RGBA ! "
        "videoconvert ! videoscale ! videorate ! "
        "video/x-raw,format=NV12,width=%u,height=%u,framerate=15/1 ! "
        "appsink name=frames max-buffers=1 drop=true sync=false", size->w, size->h);
    GError *error = NULL;
    st->pipeline = gst_parse_launch(pipeline, &error);
    if (error || !st->pipeline) {
        if (error) g_error_free(error);
        mem_deref(st); return ENODEV;
    }
    GstElement *sink = gst_bin_get_by_name(GST_BIN(st->pipeline), "frames");
    GstAppSinkCallbacks callbacks = {.new_sample = sample_ready};
    gst_app_sink_set_callbacks(GST_APP_SINK(sink), &callbacks, st, NULL);
    gst_object_unref(sink);
    if (gst_element_set_state(st->pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        mem_deref(st); return ENODEV;
    }
    tmr_start(&st->privacy,250,privacy_check,st);
    *out = st; return 0;
}

static void display_destroy(void *arg)
{
    struct vidisp_st *st = arg;
    if (st->fd >= 0) { ftruncate(st->fd, 0); close(st->fd); }
    mem_deref(st->rgb);
    sws_freeContext(st->conversion);
}

static int display_alloc(struct vidisp_st **out, const struct vidisp *vd,
    struct vidisp_prm *prm, const char *device, vidisp_resize_h *resizeh, void *arg)
{
    (void)vd; (void)prm; (void)resizeh; (void)arg;
    if (!out || !device || device[0] != '/') return EINVAL;
    struct vidisp_st *st = mem_zalloc(sizeof(*st), display_destroy);
    if (!st) return ENOMEM;
    st->fd = open(device, O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (st->fd < 0) { mem_deref(st); return EACCES; }
    *out = st; return 0;
}

static int display_frame(struct vidisp_st *st, const char *title,
    const struct vidframe *frame, uint64_t timestamp)
{
    (void)title; (void)timestamp;
    if (!frame || !frame->size.w || !frame->size.h || frame->size.w > TS_CALL_FRAME_MAX_WIDTH || frame->size.h > TS_CALL_FRAME_MAX_HEIGHT)
        return EINVAL;
    if (!st->rgb || !vidsz_cmp(&st->rgb->size, &frame->size)) {
        st->rgb = mem_deref(st->rgb);
        if (vidframe_alloc(&st->rgb, VID_FMT_RGB32, &frame->size)) return ENOMEM;
    }
    if (frame->fmt == VID_FMT_YUV420P || frame->fmt == VID_FMT_NV12 || frame->fmt == VID_FMT_NV21) {
        /* The generic libre converter serialises the receive loop at larger
           sizes. Use FFmpeg's ARM-optimised conversion and retain its context. */
        enum AVPixelFormat format=frame->fmt==VID_FMT_NV12?AV_PIX_FMT_NV12:frame->fmt==VID_FMT_NV21?AV_PIX_FMT_NV21:AV_PIX_FMT_YUV420P;
        st->conversion = sws_getCachedContext(st->conversion,
            frame->size.w,frame->size.h,format,
            frame->size.w,frame->size.h,AV_PIX_FMT_BGRA,
            SWS_FAST_BILINEAR,NULL,NULL,NULL);
        if (!st->conversion) return ENOMEM;
        const uint8_t *planes[4]={frame->data[0],frame->data[1],frame->data[2],frame->data[3]};
        int input_stride[4]={frame->linesize[0],frame->linesize[1],frame->linesize[2],frame->linesize[3]};
        int output_stride[4]={st->rgb->linesize[0],0,0,0};
        if(sws_scale(st->conversion,planes,input_stride,0,frame->size.h,
                     st->rgb->data,output_stride)!=(int)frame->size.h)return EIO;
    }
    else vidconv(st->rgb, frame, NULL);
    /* Little-endian native uint32 header: magic, width, height, stride, sequence.
       flock makes a complete frame visible atomically; no growing files or disk writes. */
    uint32_t header[5] = {TS_CALL_FRAME_MAGIC, frame->size.w, frame->size.h, st->rgb->linesize[0], ++st->sequence};
    if (flock(st->fd, LOCK_EX | LOCK_NB)) return 0; /* Drop, never stall RTP. */
    size_t bytes = (size_t)header[3] * header[2];
    if (pwrite(st->fd, header, sizeof(header), 0) != sizeof(header) ||
        pwrite(st->fd, st->rgb->data[0], bytes, sizeof(header)) != (ssize_t)bytes) {
        flock(st->fd, LOCK_UN); return EIO;
    }
    ftruncate(st->fd, sizeof(header) + bytes);
    flock(st->fd, LOCK_UN);
    return 0;
}

/* Local preview reuses the same capture/colour path without SIP, codecs or
   microphone capture. It is requested only by the visible Calls view. */
static void preview_frame(struct vidframe *frame, uint64_t timestamp, void *arg)
{
    display_frame(arg,"Local preview",frame,timestamp);
}
static void preview_stop(void)
{
    preview_source=mem_deref(preview_source);
    preview_display=mem_deref(preview_display);
}
static int preview_command(struct re_printf *pf, void *arg)
{
    (void)pf;
    const struct cmd_arg *command=arg;
    if(!command || !command->prm)return EINVAL;
    if(!str_cmp(command->prm,"stop")){preview_stop();return 0;}
    if(str_cmp(command->prm,"start"))return EINVAL;
    if(preview_source)return 0;
    if(uag_call_count())return EBUSY;
    char path[1024];
    if(conf_get_str(conf_cur(),"qtvideo_preview",path,sizeof(path)))return ENOENT;
    struct vidisp_prm display_prm={0};
    int err=display_alloc(&preview_display,NULL,&display_prm,path,NULL,NULL);
    if(err)return err;
    struct vidsrc_prm source_prm={0};source_prm.fps=15;
    const struct vidsz size={640,480};
    err=source_alloc(&preview_source,NULL,&source_prm,&size,NULL,"camera",preview_frame,NULL,NULL,preview_display);
    if(err)preview_stop();
    return err;
}
static const struct cmd preview_commands[]={
    {"qtpreview",0,CMD_PRM,"Local camera preview",preview_command}
};

static int init(void)
{
    gst_init(NULL, NULL);
    int err = vidsrc_register(&source, baresip_vidsrcl(), "qtvideo", source_alloc, NULL);
    err |= vidisp_register(&display_device, baresip_vidispl(), "qtvideo", display_alloc, NULL, display_frame, NULL);
    err |= cmd_register(baresip_commands(),preview_commands,RE_ARRAY_SIZE(preview_commands));
    return err;
}
static int close_module(void) { cmd_unregister(baresip_commands(),preview_commands);preview_stop();source = mem_deref(source); display_device = mem_deref(display_device); return 0; }
EXPORT_SYM const struct mod_export DECL_EXPORTS(qtvideo) = {"qtvideo", "video", init, close_module};

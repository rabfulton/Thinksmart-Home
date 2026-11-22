/* SPDX-License-Identifier: MIT
 * Generated-pattern-only hardware check. Writes no microphone/camera data.
 */
#include <libavcodec/avcodec.h>
#include <libavutil/opt.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int thinksmart_venus_configure_encoder(void);
static FILE *packet_file;
static int packets(AVCodecContext *context,FILE *file)
{
    AVPacket *packet=av_packet_alloc();int count=0,error;
    while((error=avcodec_receive_packet(context,packet))>=0){
        if(fwrite(packet->data,1,packet->size,file)!=(size_t)packet->size){av_packet_free(&packet);return -1;}
        if(packet_file){uint32_t size=packet->size;fwrite(&size,4,1,packet_file);fwrite(packet->data,1,size,packet_file);}
        ++count;av_packet_unref(packet);
    }
    av_packet_free(&packet);
    return error==AVERROR(EAGAIN)||error==AVERROR_EOF?count:-1;
}
static int decode(const char *path,int width,int height)
{
    const AVCodec *codec=avcodec_find_decoder_by_name("h264_v4l2m2m");
    AVCodecContext *context=avcodec_alloc_context3(codec);
    /* Match the successful demuxed probe's known stream metadata. */
    context->width=context->coded_width=width;
    context->height=context->coded_height=height;
    context->profile=AV_PROFILE_H264_BASELINE;context->level=32;
    context->pix_fmt=AV_PIX_FMT_YUV420P;
    context->pkt_timebase=(AVRational){1,90000};
    if(avcodec_open2(context,codec,NULL)<0)return 12;
    FILE *file=fopen(path,"rb");if(!file)return 13;
    AVPacket *packet=av_packet_alloc();AVFrame *frame=av_frame_alloc();
    int count=0,number=0;uint32_t size;
    while(fread(&size,4,1,file)==1){
        if(size>4*1024*1024||av_new_packet(packet,size)<0)return 14;
        if(fread(packet->data,1,size,file)!=size)return 15;
        packet->pts=packet->dts=(int64_t)number++*6000;
        int error=avcodec_send_packet(context,packet);av_packet_unref(packet);
        if(error<0){fprintf(stderr,"send packet %d: %d\n",number,error);return 16;}
        while(avcodec_receive_frame(context,frame)>=0){++count;av_frame_unref(frame);}
        usleep(67000);
    }
    fclose(file);av_packet_free(&packet);av_frame_free(&frame);avcodec_free_context(&context);
    printf("{\"hardwareDecoder\":true,\"frames\":%d,\"packets\":%d}\n",count,number);
    return count>=20?0:17;
}
int main(int argc,char **argv)
{
    int width=1280,height=960;const char *path=NULL;
    if(argc==4){
        char extra;
        if(sscanf(argv[3],"%dx%d%c",&width,&height,&extra)!=2 ||
           !((width==640&&height==480)||(width==960&&height==720)||(width==1024&&height==768)||(width==1280&&height==960)))return 2;
        if(!strcmp(argv[1],"--decode"))return decode(argv[2],width,height);
        if(strcmp(argv[1],"--encode"))return 2;path=argv[2];
    }else if(argc==3&&!strcmp(argv[1],"--decode"))return decode(argv[2],width,height);
    else if(argc==2)path=argv[1];
    else {fprintf(stderr,"Usage: thinksmart-venus-check [--encode|--decode] /run/pattern [640x480|960x720|1024x768|1280x960]\n");return 2;}
    const AVCodec *codec=avcodec_find_encoder_by_name("h264_v4l2m2m");
    if(!codec)return 3;
    AVCodecContext *context=avcodec_alloc_context3(codec);
    context->width=width;context->height=height;context->pix_fmt=AV_PIX_FMT_NV12;
    context->time_base=(AVRational){1,1000000};context->framerate=(AVRational){15,1};
    context->profile=AV_PROFILE_H264_BASELINE;context->level=32;
    context->bit_rate=2000000;context->gop_size=15;context->max_b_frames=0;
    av_opt_set_int(context->priv_data,"num_output_buffers",4,0);
    if(avcodec_open2(context,codec,NULL)<0)return 4;
    int controls=thinksmart_venus_configure_encoder();
    if(controls){fprintf(stderr,"Venus controls: %s\n",strerror(controls));return 5;}
    AVFrame *frame=av_frame_alloc();frame->format=context->pix_fmt;frame->width=context->width;frame->height=context->height;
    if(av_frame_get_buffer(frame,32)<0)return 6;
    FILE *file=fopen(path,"wb");if(!file)return 7;
    char packet_path[4096];snprintf(packet_path,sizeof(packet_path),"%s.packets",path);packet_file=fopen(packet_path,"wb");if(!packet_file)return 18;
    int count=0;
    for(int i=0;i<30;++i){
        av_frame_make_writable(frame);
        for(int y=0;y<frame->height;++y)for(int x=0;x<frame->width;++x)
            frame->data[0][y*frame->linesize[0]+x]=(unsigned char)(16+(x+y+i*5)%220);
        for(int y=0;y<frame->height/2;++y)memset(frame->data[1]+y*frame->linesize[1],128,frame->width);
        frame->pts=(int64_t)i*1000000/15;if(avcodec_send_frame(context,frame)<0)return 8;
        int written=packets(context,file);if(written<0)return 9;count+=written;
    }
    avcodec_send_frame(context,NULL);int written=packets(context,file);if(written<0)return 10;count+=written;
    fclose(file);fclose(packet_file);av_frame_free(&frame);avcodec_free_context(&context);
    printf("{\"hardwareEncoder\":true,\"packets\":%d,\"width\":%d,\"height\":%d}\n",count,width,height);
    return count==30?0:11;
}

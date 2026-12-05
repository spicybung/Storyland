#pragma once

#include "src/storyland/storyland_compressed_audio.h"

class StorylandCompressedAudioStream {
public:
    StorylandCompressedAudioStream()=default;
    StorylandCompressedAudioStream(const StorylandCompressedAudioStream&)=delete;
    StorylandCompressedAudioStream& operator=(const StorylandCompressedAudioStream&)=delete;
    ~StorylandCompressedAudioStream() {close();}

    bool open(const std::filesystem::path& path,std::string& error,
            const std::function<bool()>& cancellation={}) {
        close();
        filePath=path;
        cancelled=cancellation;
        format=avformat_alloc_context();
        if(!format) {error="Could not allocate the streaming audio input.";return false;}
        format->interrupt_callback.callback=[](void* value) -> int {
            const auto& stream=*static_cast<StorylandCompressedAudioStream*>(value);
            return stream.cancelled&&stream.cancelled()?1:0;
        };
        format->interrupt_callback.opaque=this;
        const auto filename=path.u8string();
        int result=avformat_open_input(&format,filename.c_str(),nullptr,nullptr);
        if(result<0) {error="Could not open streaming audio: "+storylandAudioCodecError(result);return false;}
        result=avformat_find_stream_info(format,nullptr);
        if(result<0) {error="Could not read streaming audio metadata: "+storylandAudioCodecError(result);return false;}
        streamIndex=av_find_best_stream(format,AVMEDIA_TYPE_AUDIO,-1,-1,nullptr,0);
        if(streamIndex<0) {error="The file contains no decodable audio stream.";return false;}
        const auto* stream=format->streams[streamIndex];
        const auto* decoder=avcodec_find_decoder(stream->codecpar->codec_id);
        if(!decoder) {error="No decoder is available for this streaming audio codec.";return false;}
        codec=avcodec_alloc_context3(decoder);
        if(!codec) {error="Could not allocate the streaming audio decoder.";return false;}
        result=avcodec_parameters_to_context(codec,stream->codecpar);
        if(result>=0)result=avcodec_open2(codec,decoder,nullptr);
        if(result<0) {error="Could not initialize streaming audio: "+storylandAudioCodecError(result);return false;}
        packet=av_packet_alloc();frame=av_frame_alloc();
        if(!packet||!frame) {error="Could not allocate streaming audio buffers.";return false;}
        if(stream->duration>0&&stream->time_base.num>0&&stream->time_base.den>0)
            length=double(stream->duration)*av_q2d(stream->time_base);
        else if(format->duration>0)length=double(format->duration)/AV_TIME_BASE;
        bool eof=false;
        if(!decodeFrame(primed,eof,error)||eof||primed.empty()) {
            if(error.empty())error="The stream contains no playable audio.";
            return false;
        }
        error.clear();
        return true;
    }

    uint32_t rate() const {return sampleRate;}
    uint16_t channelCount() const {return outputChannels;}
    double duration() const {return length;}

    bool read(std::vector<int16_t>& pcm,bool& eof,std::string& error) {
        if(cancelled&&cancelled()) {pcm.clear();eof=false;error="Streaming audio was cancelled.";return false;}
        if(!primed.empty()) {
            pcm=std::move(primed);primed.clear();eof=false;error.clear();
            return true;
        }
        return decodeFrame(pcm,eof,error);
    }

    bool seek(double seconds,std::string& error) {
        if(!format||!codec||!sampleRate||!std::isfinite(seconds)||seconds<0) {
            error="Invalid streaming audio seek.";
            return false;
        }
        if(length>0)seconds=std::fmod(seconds,length);
        if(seconds==0) {
            const auto path=filePath;
            const auto cancellation=cancelled;
            return open(path,error,cancellation);
        }
        const auto* stream=format->streams[streamIndex];
        const int64_t start=stream->start_time==AV_NOPTS_VALUE?0:stream->start_time;
        const double preroll=std::max(.25,double(stream->codecpar->seek_preroll)/sampleRate);
        const int64_t target=start+int64_t(std::max(0.0,seconds-preroll)/av_q2d(stream->time_base));
        const int result=av_seek_frame(format,streamIndex,target,AVSEEK_FLAG_BACKWARD);
        if(result<0) {error="Could not seek streaming audio: "+storylandAudioCodecError(result);return false;}
        // ATRAC overlap history survives some codecs' flush callbacks.
        const auto* decoder=avcodec_find_decoder(stream->codecpar->codec_id);
        avcodec_free_context(&codec);
        codec=avcodec_alloc_context3(decoder);
        if(!codec) {error="Could not reset the streaming audio decoder.";return false;}
        int initialized=avcodec_parameters_to_context(codec,stream->codecpar);
        if(initialized>=0)initialized=avcodec_open2(codec,decoder,nullptr);
        if(initialized<0) {error="Could not reset streaming audio: "+storylandAudioCodecError(initialized);return false;}
        av_packet_unref(packet);av_frame_unref(frame);
        inputEof=flushed=packetPending=false;
        packetClockPending=true;
        nextFrame=uint64_t(std::max(0.0,seconds-preroll)*sampleRate);
        primed.clear();
        bool eof=false;
        for(;;) {
            if(!decodeFrame(primed,eof,error)||eof) {
                if(error.empty())error="No audio remains at the requested stream position.";
                return false;
            }
            if(frameStart<0||frameStart>=seconds)break;
            const size_t frames=primed.size()/outputChannels;
            const double skip=(seconds-frameStart)*sampleRate;
            if(skip>=double(frames)) {primed.clear();continue;}
            const size_t discarded=std::min(frames,size_t(std::max(0.0,std::floor(skip))));
            primed.erase(primed.begin(),primed.begin()+discarded*outputChannels);
            break;
        }
        error.clear();
        return true;
    }

private:
    AVFormatContext* format=nullptr;
    AVCodecContext* codec=nullptr;
    AVPacket* packet=nullptr;
    AVFrame* frame=nullptr;
    int streamIndex=-1;
    uint32_t sampleRate=0;
    uint16_t sourceChannels=0,outputChannels=0;
    double length=0,frameStart=-1;
    bool inputEof=false,flushed=false,packetPending=false;
    bool packetClockPending=true;
    int64_t audioOffset=-1;
    uint64_t nextFrame=0;
    std::vector<int16_t> primed;
    std::filesystem::path filePath;
    std::function<bool()> cancelled;

    void close() {
        if(packet)av_packet_free(&packet);
        if(frame)av_frame_free(&frame);
        if(codec)avcodec_free_context(&codec);
        if(format)avformat_close_input(&format);
        streamIndex=-1;sampleRate=0;sourceChannels=outputChannels=0;
        length=0;frameStart=-1;inputEof=flushed=packetPending=false;
        packetClockPending=true;audioOffset=-1;nextFrame=0;
        primed.clear();cancelled={};
    }

    bool decodeFrame(std::vector<int16_t>& pcm,bool& eof,std::string& error) {
        pcm.clear();eof=false;
        if(!codec||!packet||!frame) {error="No streaming audio decoder is open.";return false;}
        for(;;) {
            if(cancelled&&cancelled()) {error="Streaming audio was cancelled.";return false;}
            int result=avcodec_receive_frame(codec,frame);
            if(result==0) {
                const int rate=frame->sample_rate>0?frame->sample_rate:codec->sample_rate;
                const int channels=frame->ch_layout.nb_channels;
                if(rate<=0||rate>384000||channels<1||channels>32||
                        (sampleRate&&(sampleRate!=uint32_t(rate)||sourceChannels!=uint16_t(channels)))) {
                    error="Streaming audio has unsupported or changing channel/rate metadata.";
                    av_frame_unref(frame);
                    return false;
                }
                sampleRate=uint32_t(rate);sourceChannels=uint16_t(channels);
                outputChannels=uint16_t(std::min(channels,2));
                const auto* stream=format->streams[streamIndex];
                const int64_t start=stream->start_time==AV_NOPTS_VALUE?0:stream->start_time;
                const auto timestamp=frame->best_effort_timestamp;
                const bool atrac=codec->codec_id==AV_CODEC_ID_ATRAC3||codec->codec_id==AV_CODEC_ID_ATRAC3P;
                frameStart=atrac||timestamp==AV_NOPTS_VALUE?double(nextFrame)/sampleRate:
                    double(timestamp-start)*av_q2d(stream->time_base);
                nextFrame+=uint64_t(frame->nb_samples);
                const bool decoded=storylandAppendAudioFrameS16(frame,pcm,error);
                av_frame_unref(frame);
                if(!decoded)return false;
                if(atrac&&length>0&&frameStart>=0) {
                    const uint64_t remaining=uint64_t(std::max(0.0,std::round((length-frameStart)*sampleRate)));
                    const uint64_t frames=pcm.size()/sourceChannels;
                    if(remaining<frames)pcm.resize(size_t(remaining)*sourceChannels);
                    if(pcm.empty()) {eof=true;error.clear();return true;}
                }
                if(channels>2) {
                    const size_t frames=pcm.size()/sourceChannels;
                    for(size_t index=0;index<frames;++index) {
                        int left=0,right=0;
                        for(int channel=0;channel<channels;++channel)
                            if(channel&1)right+=pcm[index*sourceChannels+size_t(channel)];
                            else left+=pcm[index*sourceChannels+size_t(channel)];
                        pcm[index*2]=int16_t(left/((channels+1)/2));
                        pcm[index*2+1]=int16_t(right/(channels/2));
                    }
                    pcm.resize(frames*2);
                }
                if(!pcm.empty()) {error.clear();return true;}
                continue;
            }
            if(result==AVERROR_EOF) {eof=true;error.clear();return true;}
            if(result!=AVERROR(EAGAIN)) {
                error="Streaming audio decode failed: "+storylandAudioCodecError(result);return false;
            }
            if(packetPending) {
                result=avcodec_send_packet(codec,packet);
                if(result==AVERROR(EAGAIN))continue;
                av_packet_unref(packet);packetPending=false;
                if(result<0) {error="Could not submit streaming audio: "+storylandAudioCodecError(result);return false;}
                continue;
            }
            if(inputEof) {
                if(flushed) {eof=true;error.clear();return true;}
                result=avcodec_send_packet(codec,nullptr);
                if(result==AVERROR(EAGAIN))continue;
                if(result<0&&result!=AVERROR_EOF) {
                    error="Could not flush streaming audio: "+storylandAudioCodecError(result);return false;
                }
                flushed=true;
                continue;
            }
            result=av_read_frame(format,packet);
            if(result==AVERROR_EOF) {inputEof=true;continue;}
            if(result<0) {error="Could not read streaming audio: "+storylandAudioCodecError(result);return false;}
            if(packet->stream_index==streamIndex) {
                if(packetClockPending) {
                    if(audioOffset<0)audioOffset=packet->pos;
                    const auto* parameters=format->streams[streamIndex]->codecpar;
                    const bool atrac=parameters->codec_id==AV_CODEC_ID_ATRAC3||
                        parameters->codec_id==AV_CODEC_ID_ATRAC3P;
                    if(atrac&&audioOffset>=0&&packet->pos>=audioOffset&&parameters->block_align>0) {
                        const int frames=av_get_audio_frame_duration2(
                            format->streams[streamIndex]->codecpar,parameters->block_align);
                        if(frames>0)nextFrame=uint64_t(packet->pos-audioOffset)/parameters->block_align*uint64_t(frames);
                    }
                    packetClockPending=false;
                }
                packetPending=true;
            }
            else av_packet_unref(packet);
        }
    }
};

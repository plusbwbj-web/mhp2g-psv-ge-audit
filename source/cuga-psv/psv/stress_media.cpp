#include "time.hpp"
// sceDisplay / sceCtrl / sceGe_user / sceAudio / sceSasCore HLE for the PS
// Vita boot host. GE lists are decoded with BridgeLab's GeState and their draw
// calls are sent to the existing GXM "vita_renderer" backend. The renderer is a
// first step: it currently covers the direct-colour triangles the regression
// tests exercised, so unsupported draws are counted instead of aborting boot.
#include "gpu/ge_state.hpp"
#include "audio/sas_core.hpp"
#include "hle/hle_common.hpp"
#include "kernel/kernel.hpp"
#include "psprecomp/common.hpp"
#include "psprecomp/runtime.hpp"
#include "gpu/texture_decode.hpp"
#define __ARM_NEON 1
#include "perf/stress.hpp"
#include <deque>
#include <chrono>
#include "stress_media.hpp"
#undef __ARM_NEON

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>





#include "audio_out.hpp"
#include "game_mixer.hpp"
unsigned pathFrame=0;
namespace psvhost {
bool automatic=true;
namespace {

using namespace mhp2g;

constexpr std::uint32_t kEdramBase = 0x04000000u;
constexpr std::uint32_t kEdramSize = 0x00200000u;

struct DisplayState {
    std::uint32_t mode{};
    std::uint32_t width{480u};
    std::uint32_t height{272u};
    std::uint32_t framebuffer{};
    std::uint32_t buffer_width{};
    std::uint32_t pixel_format{};
};

struct GeCallback {
    std::uint32_t signal_function{};
    std::uint32_t signal_argument{};
    std::uint32_t finish_function{};
    std::uint32_t finish_argument{};
};

struct GeList {
    std::uint32_t pc{};
    std::uint32_t stall{};
    std::int32_t callback{-1};
    bool done{};
};

struct AudioChannel {
    bool reserved{};
    std::uint32_t samples{};
    std::uint32_t format{};
    std::uint64_t queued_until_us{};
};

struct PadState {
    std::uint32_t buttons{};
    std::uint8_t lx{0x80u};
    std::uint8_t ly{0x80u};
};

struct MediaState {
    DisplayState display;
    std::uint32_t ctrl_cycle{};
    std::uint32_t ctrl_mode{};
    std::map<std::int32_t, GeCallback> ge_callbacks;
    std::int32_t next_ge_callback{};
    std::map<std::uint32_t, GeList> ge_lists;
    std::uint32_t next_ge_list{1u};
    gpu::GeState ge;
    std::array<AudioChannel, 8> audio{};
    std::uint32_t sas_grain{256u};
    std::unique_ptr<vita_bridge::Renderer> renderer;
    bool drawing{};
    std::uint32_t rendered_frames{};
    std::uint32_t display_sets{};
    std::uint32_t clear_logged{};
    std::uint32_t content_logged{};
    std::uint32_t frame_clear{};
    std::uint32_t frame_content{};
    std::uint32_t rejection_logged{};
    bool input_logged{};
};

MediaState &media() {
    static MediaState state;
    return state;
}

bool log_first(bool &seen, const char *text) {
    if (seen) return false;
    seen = true;
    std::fprintf(stderr, "[psv-media] %s\n", text);
    std::fflush(stderr);
    return true;
}

void log_draw(const gpu::DrawCall &d) {
    const std::uint32_t vertex_color = d.vertices.empty() ? 0u : d.vertices.front().color;
    std::fprintf(stderr,
        "[game-render] draw prim=%u through=%d v=%u i=%u tex=%d %ux%u bw=%u fmt=%u swz=%d addr=%08X clut=%08X "
        "depth=%d/%u/%d clear=%d/%08X blend=%d/%u/%u a=%d/%u/%u/%u mat=%08X col=%08X cull=%d\n",
        static_cast<unsigned>(d.primitive), d.through ? 1 : 0, static_cast<unsigned>(d.vertices.size()),
        static_cast<unsigned>(d.indices.size()), d.texture.enabled ? 1 : 0, unsigned(d.texture.width),
        unsigned(d.texture.height), unsigned(d.texture.buffer_width), static_cast<unsigned>(d.texture.format),
        d.texture.swizzled ? 1 : 0, unsigned(d.texture.address), unsigned(d.texture.clut_address),
        d.depth.test_enabled ? 1 : 0, unsigned(d.depth.function), d.depth.write_enabled ? 1 : 0,
        d.clear_mode ? 1 : 0, unsigned(d.clear_flags), d.blend.enabled ? 1 : 0, unsigned(d.blend.source_factor),
        unsigned(d.blend.destination_factor), d.alpha_test.enabled ? 1 : 0, unsigned(d.alpha_test.function),
        unsigned(d.alpha_test.reference), unsigned(d.alpha_test.mask), unsigned(d.material_color),
        unsigned(vertex_color), d.culling_enabled ? 1 : 0);
    if (!d.clear_mode && d.vertices.size() >= 2u) {
        const auto &a = d.vertices.front();
        const auto &b = d.vertices.back();
        std::fprintf(stderr,
            "[game-render] draw-uv v0=(%.3f,%.3f,%.3f) uv0=(%.3f,%.3f) n0=(%.3f,%.3f,%.3f) "
            "v1=(%.3f,%.3f,%.3f) uv1=(%.3f,%.3f) n1=(%.3f,%.3f,%.3f) c0=%08X c1=%08X\n",
            a.position[0], a.position[1], a.position[2], a.texcoord[0], a.texcoord[1],
            a.normal[0], a.normal[1], a.normal[2], b.position[0], b.position[1], b.position[2],
            b.texcoord[0], b.texcoord[1], b.normal[0], b.normal[1], b.normal[2], unsigned(a.color),
            unsigned(b.color));
    }
    std::fflush(stderr);
}

std::uint32_t capture_frame(const char*){return 0;}
void present_game() {
    auto &state = media();
    if (!state.renderer || !state.drawing) return;
    const std::uint32_t calls = state.renderer->draws;
    const std::uint32_t triangles = state.renderer->submitted;
    const bool good = state.renderer->good;
    state.renderer->end();
    state.drawing = false;
    pathFrame=++state.rendered_frames;pm::finish(pathFrame);
    if (state.rendered_frames <= 3u || state.rendered_frames % 60u == 0u) {
        std::fprintf(stderr, "[game-render] frame=%u calls=%u triangles=%u good=%d clear=%u content=%u\n",
            unsigned(state.rendered_frames), unsigned(calls), unsigned(triangles), good ? 1 : 0,
            unsigned(state.frame_clear), unsigned(state.frame_content));
        std::fflush(stderr);
    }
    if(automatic && (state.rendered_frames==60||state.rendered_frames==200||state.rendered_frames==320||state.rendered_frames==480||state.rendered_frames==600||state.rendered_frames==800||state.rendered_frames==1000||state.rendered_frames==1260||state.rendered_frames==1400)){
        char path[96];std::snprintf(path,sizeof(path),"./probe144_%u.ppm",unsigned(state.rendered_frames));
        capture_frame(path);
    }
}

void draw_game(const gpu::DrawCall &call) {
    auto &state = media();
    if (!state.renderer) return;
    if (!state.drawing) {
        if (!state.renderer->begin(0xff000000u)) {
            std::fprintf(stderr, "[game-render] begin failed\n");
            std::fflush(stderr);
            return;
        }
        state.drawing = true;
        state.frame_clear = 0u;
        state.frame_content = 0u;
    }
    if (call.clear_mode) {
        ++state.frame_clear;
        if (state.clear_logged < 4u) {
            ++state.clear_logged;
            log_draw(call);
        }
    } else {
        ++state.frame_content;
        if (state.content_logged < 32u) {
            ++state.content_logged;
            log_draw(call);
        }
    }
    bool ok = false;
    try {
        ok = state.renderer->draw(call);
    } catch (const std::exception &error) {
        std::fprintf(stderr, "[game-render] draw exception: %s\n", error.what());
        std::fflush(stderr);
    }
    if (state.renderer->good) state.renderer->good = ok;
    if (!ok && state.rejection_logged < 8u) {
        ++state.rejection_logged;
        std::fprintf(stderr, "[game-render] rejected prim=%u tex=%d %ux%u fmt=%u swz=%d depth=%d/%u through=%d\n",
            static_cast<unsigned>(call.primitive), call.texture.enabled ? 1 : 0, unsigned(call.texture.width),
            unsigned(call.texture.height), static_cast<unsigned>(call.texture.format), call.texture.swizzled ? 1 : 0,
            call.depth.test_enabled ? 1 : 0, unsigned(call.depth.function), call.through ? 1 : 0);
        std::fflush(stderr);
    }
}

PadState sample_pad(){return PadState{0,128,128};}

void block_transfer(Runtime &rt, const gpu::BlockTransfer &transfer) {
    psprecomp::GuestMemory &memory = rt.memory();

    const std::size_t row_bytes = static_cast<std::size_t>(transfer.width) * transfer.bytes_per_pixel;
    for (std::uint32_t row = 0; row < transfer.height; ++row) {
        const std::uint32_t from = transfer.source +
            ((transfer.source_y + row) * transfer.source_stride + transfer.source_x) * transfer.bytes_per_pixel;
        const std::uint32_t to = transfer.destination +
            ((transfer.destination_y + row) * transfer.destination_stride + transfer.destination_x) *
                transfer.bytes_per_pixel;
        const std::uint8_t *source = memory.raw_pointer(from, row_bytes);
        std::uint8_t *destination = memory.raw_pointer(to, row_bytes);
        if (source == nullptr || destination == nullptr) {
            log_once("ge-transfer-range", "[ge] block transfer outside guest memory skipped");
            return;
        }
        std::memmove(destination, source, row_bytes);
    }

}
void run_ge_list(psprecomp::Runtime &rt, std::uint32_t id) {
    auto found = media().ge_lists.find(id);
    if (found == media().ge_lists.end()) return;
    GeList &list = found->second;
    const GeCallback *callback = nullptr;
    if (const auto cb = media().ge_callbacks.find(list.callback); cb != media().ge_callbacks.end())
        callback = &cb->second;

    media().ge.set_signal_sink([callback](std::uint32_t signal, std::uint32_t pc) {
        if (callback == nullptr) return;
        const bool finish = (signal & 0x10000u) != 0u;
        const std::uint32_t function = finish ? callback->finish_function : callback->signal_function;
        if(media().rendered_frames<3)std::fprintf(stderr, "[psv-media] ge signal=%08X %s pc=%08X function=%08X\n", unsigned(signal),
            finish ? "finish" : "signal", unsigned(pc), unsigned(function));
        std::fflush(stderr);
        if (function == 0u) return;
        InterruptCall call{};
        call.function = function;
        call.arguments = {signal & 0xFFFFu, finish ? callback->finish_argument : callback->signal_argument, pc, 0u};
        kernel().queue_interrupt(std::move(call));
    });
    if(media().renderer)media().renderer->invalidate_key();
    media().ge.set_raw_vertices(true,true);
    media().ge.set_draw_sink([](const gpu::DrawCall &call) { draw_game(call); });
    media().ge.set_transfer_sink([&rt](const gpu::BlockTransfer &t){if(media().renderer)media().renderer->invalidate_key();block_transfer(rt,t);});

    bool finished = false;
    try {
        const std::uint32_t start = list.pc;
        if(media().renderer)media().renderer->finish_gpu();
        list.pc = media().ge.execute(rt.memory(), list.pc, list.stall, finished);
        if (id<6 && (start != list.pc || finished))
            std::fprintf(stderr, "[psv-media] ge list id=%u start=%08X stop=%08X finished=%d\n", unsigned(id),
                unsigned(start), unsigned(list.pc), finished ? 1 : 0);
    } catch (const std::exception &error) {
        std::fprintf(stderr, "[psv-media] ge list id=%u aborted: %s\n", unsigned(id), error.what());
        finished = true;
    }
    std::fflush(stderr);
    list.done = finished;
    media().ge.set_signal_sink(nullptr);
    media().ge.set_draw_sink(nullptr);
    media().ge.set_transfer_sink(nullptr);
}

void register_display_ctrl(HleRegistrar &hle) {
    
    hle.add("sceDisplay", "sceDisplaySetMode", [](Runtime &, AllegrexContext &ctx) {
        media().display.mode = arg(ctx, 0u);
        media().display.width = arg(ctx, 1u);
        media().display.height = arg(ctx, 2u);
        std::fprintf(stderr, "[psv-media] display mode=%u %ux%u\n", unsigned(media().display.mode),
            unsigned(media().display.width), unsigned(media().display.height));
        std::fflush(stderr);
        kernel().finish(ctx, 0u);
    });
    hle.add("sceDisplay", "sceDisplaySetFrameBuf", [](Runtime &, AllegrexContext &ctx) {
        media().display.framebuffer = arg(ctx, 0u);
        media().display.buffer_width = arg(ctx, 1u);
        media().display.pixel_format = arg(ctx, 2u);
        ++media().display_sets;
        if (media().display_sets <= 4u) {
            std::fprintf(stderr, "[psv-media] display frame buffer set #%u =%08X stride=%u format=%u\n",
                unsigned(media().display_sets), unsigned(media().display.framebuffer),
                unsigned(media().display.buffer_width), unsigned(media().display.pixel_format));
            std::fflush(stderr);
        }
        present_game();
        kernel().finish(ctx, 0u);
    });
    hle.add("sceCtrl", "sceCtrlSetSamplingCycle", [](Runtime &, AllegrexContext &ctx) {
        const std::uint32_t previous = media().ctrl_cycle;
        media().ctrl_cycle = arg(ctx, 0u);
        kernel().finish(ctx, previous);
    });
    hle.add("sceCtrl", "sceCtrlSetSamplingMode", [](Runtime &, AllegrexContext &ctx) {
        const std::uint32_t previous = media().ctrl_mode;
        media().ctrl_mode = arg(ctx, 0u);
        kernel().finish(ctx, previous);
    });
    hle.add("sceCtrl", "sceCtrlReadBufferPositive", [](Runtime &rt, AllegrexContext &ctx) {
        const std::uint32_t address = arg(ctx, 0u);
        const std::uint32_t count = std::clamp<std::uint32_t>(arg(ctx, 1u), 1u, 64u);
        PadState pad = sample_pad();
        const auto f=media().rendered_frames;
        if(automatic){
        
        if(auto *keys=std::getenv("TESTPAD")){
            while(*keys){unsigned a,b,mask;int len=0;
                if(std::sscanf(keys,"%u-%u-%x%n",&a,&b,&mask,&len)!=3)break;
                if(f>=a&&f<b){if(mask==0x1000000)pad.ly=0;else pad.buttons|=mask;}
                keys+=len;if(*keys==',')keys++;else break;
            }
        }
        
        }
        auto &memory = rt.memory();
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint32_t entry = address + i * 16u;
            memory.store32(entry, static_cast<std::uint32_t>(kernel().now_us()));
            memory.store32(entry + 4u, pad.buttons);
            memory.store8(entry + 8u, pad.lx);
            memory.store8(entry + 9u, pad.ly);
            memory.store8(entry + 10u, 0x80u);
            memory.store8(entry + 11u, 0x80u);
            for (std::uint32_t j = 12u; j < 16u; ++j) memory.store8(entry + j, 0u);
        }
        if (!media().input_logged) {
            media().input_logged = true;
            std::fprintf(stderr, "[psv-media] ctrl read address=%08X count=%u buttons=%08X lx=%u ly=%u\n",
                unsigned(address), unsigned(count), unsigned(pad.buttons), unsigned(pad.lx), unsigned(pad.ly));
            std::fflush(stderr);
        } else if (automatic && pad.buttons != 0u) {
            std::fprintf(stderr, "[psv-media] ctrl buttons=%08X\n", unsigned(pad.buttons));
            std::fflush(stderr);
        }
        WaitState wait{};
        wait.type = WaitType::VBlank;
        kernel().block(ctx, wait, count);
    });
}

void audio_output(psprecomp::Runtime &rt, AllegrexContext &ctx) {pm::T watch164(10);
    const std::uint32_t channel = arg(ctx, 0u);
    if (channel >= media().audio.size()) {
        kernel().finish(ctx, 0x80260002u);
        return;
    }
    AudioChannel &state = media().audio[channel];
    const std::uint32_t frames = state.samples;
    static unsigned blocks=0,active=0,peak=0,invalid=0;
    const auto ptr=arg(ctx,3u);
    unsigned bytes=frames<=4096?frames*(state.format==0?4:2):0;
    const auto* samples=ptr&&bytes?rt.memory().raw_pointer(ptr,bytes):nullptr;
    if(!samples)++invalid;
    else{
        unsigned high=0;
        for(unsigned i=0;i<bytes;i+=2){std::int16_t v;std::memcpy(&v,samples+i,2);high=std::max(high,unsigned(v<0?-int(v):int(v)));}
        if(high)++active;
        static unsigned seen[8]={};
        if(channel<8){
          auto fr=media().rendered_frames;
          if(true)std::fprintf(stderr,"[probe] %u %u %u %u %u %u\n",unsigned(fr),unsigned(channel),unsigned(frames),high,unsigned(arg(ctx,1)),unsigned(arg(ctx,2)));
          seen[channel]=fr;
        }
        if(state.format==0 && channel>=1 && channel<=3){
            output.submit(rt,channel,ptr,frames,false,arg(ctx,1),arg(ctx,2),true);
            static GameMixer mix,mute;
            std::vector<std::int16_t> a(frames*2);
            std::memcpy(a.data(),samples,bytes);auto b=a;
            bool out=mix.feed(channel,a.data(),frames,arg(ctx,1),arg(ctx,2),false);
            mute.feed(channel,b.data(),frames,arg(ctx,1),arg(ctx,2),true);
            static unsigned changes=0,leaks=0;
            if(out){
                if(std::memcmp(samples,a.data(),bytes))++changes;
                for(auto v:b)if(v)++leaks;
                if(mix.mixed && (mix.mixed%256)==0)std::fprintf(stderr,"[mix-test] mixed=%u changed=%u silent_leaks=%u\n",mix.mixed,changes,leaks);
            }
        }
        if(media().rendered_frames>=1260){
            static unsigned count[8]={},active_ch[8]={};
            count[channel]++; if(high)++active_ch[channel];
            if(count[channel]==1||count[channel]%256==0)std::fprintf(stderr,"[mix] ch=%u frames=%u count=%u active=%u peak=%u gain=%u/%u\n",unsigned(channel),unsigned(frames),count[channel],active_ch[channel],high,unsigned(arg(ctx,1)),unsigned(arg(ctx,2)));
        }
#ifdef __vita__
        // The 256-sample SAS output runs at 44.1 kHz. Keep diagnostics silent.
        if(frames==media().sas_grain && (high||output.port>=0))
            output.submit(rt,ptr,frames,state.format!=0,arg(ctx,1),arg(ctx,2),automatic);
#endif
        peak=std::max(peak,high);
    }
    if(++blocks%256==0)std::fprintf(stderr,"[pcm] blocks=%u active=%u peak=%u invalid=%u\n",blocks,active,peak,invalid);
    const std::uint64_t now = kernel().now_us();
    if (state.queued_until_us < now) state.queued_until_us = now;
    const std::uint64_t previous_end = state.queued_until_us;
    state.queued_until_us += static_cast<std::uint64_t>(frames) * 1'000'000u / 44100u;
    if (previous_end > now)
        kernel().delay_current(ctx, previous_end - now, frames);
    else
        kernel().finish(ctx, frames);
}

void sas_render(Runtime &rt, std::uint32_t core, std::uint32_t output, bool mix, std::uint32_t left_volume,
    std::uint32_t right_volume) {pm::T watch164(10);
    audio::SasCore &sas = audio::sas_core(core);
    const std::size_t frames = sas.grain();
    static std::vector<std::int16_t> staging;
    staging.resize(frames * 2u);
    sas.render(rt.memory(), staging.data(), frames);

    std::uint8_t *destination = rt.memory().raw_pointer(output, frames * 4u);
    if (destination == nullptr) {
        log_once("sas-output", "[sas] output buffer is not a single mapped range; dropping the grain");
        return;
    }
    for (std::size_t frame = 0; frame < frames; ++frame) {
        for (std::size_t side = 0; side < 2u; ++side) {
            const std::size_t index = frame * 2u + side;
            std::int32_t value = staging[index];
            if (mix) {
                const std::uint32_t gain = side == 0u ? left_volume : right_volume;
                value = (value * static_cast<std::int32_t>(std::min(gain, 0x1000u))) >> 12;
                value += static_cast<std::int16_t>(destination[index * 2u] | (destination[index * 2u + 1u] << 8));
                value = std::clamp(value, -32768, 32767);
            }
            destination[index * 2u] = static_cast<std::uint8_t>(value);
            destination[index * 2u + 1u] = static_cast<std::uint8_t>(static_cast<std::uint32_t>(value) >> 8u);
        }
    }
}
void register_audio(HleRegistrar &hle) {
    hle.add("sceAudio", "sceAudioChReserve", [](Runtime &, AllegrexContext &ctx) {
        auto channel = static_cast<std::int32_t>(arg(ctx, 0u));
        auto &channels = media().audio;
        if (channel < 0) {
            channel = -1;
            for (std::size_t i = 0; i < channels.size(); ++i) {
                if (!channels[i].reserved) {
                    channel = static_cast<std::int32_t>(i);
                    break;
                }
            }
        }
        if (channel < 0 || channel >= static_cast<std::int32_t>(channels.size()) ||
            channels[static_cast<std::size_t>(channel)].reserved) {
            kernel().finish(ctx, 0x80260002u);
            return;
        }
        channels[static_cast<std::size_t>(channel)] = AudioChannel{true, arg(ctx, 1u), arg(ctx, 2u), 0u};
        std::fprintf(stderr, "[psv-media] audio reserve channel=%d samples=%u format=%u\n", channel,
            unsigned(arg(ctx, 1u)), unsigned(arg(ctx, 2u)));
        std::fflush(stderr);
        kernel().finish(ctx, static_cast<std::uint32_t>(channel));
    });
    hle.add("sceAudio", "sceAudioChRelease", [](Runtime &, AllegrexContext &ctx) {
        if (arg(ctx, 0u) < media().audio.size()) media().audio[arg(ctx, 0u)].reserved = false;
        kernel().finish(ctx, 0u);
    });
    hle.add("sceAudio", "sceAudioSetChannelDataLen", [](Runtime &, AllegrexContext &ctx) {
        if (arg(ctx, 0u) < media().audio.size()) media().audio[arg(ctx, 0u)].samples = arg(ctx, 1u);
        kernel().finish(ctx, 0u);
    });
    hle.add("sceAudio", "sceAudioChangeChannelConfig", [](Runtime &, AllegrexContext &ctx) {
        if (arg(ctx, 0u) < media().audio.size()) media().audio[arg(ctx, 0u)].format = arg(ctx, 1u);
        kernel().finish(ctx, 0u);
    });
    hle.add("sceAudio", "sceAudioChangeChannelVolume", [](Runtime &, AllegrexContext &ctx) {
        kernel().finish(ctx, 0u);
    });
    hle.add("sceAudio","sceAudioGetChannelRestLength",[](Runtime &, AllegrexContext &ctx){
        const auto ch=arg(ctx,0u);
        if(ch>=media().audio.size()){kernel().finish(ctx,0x80260002u);return;}
        auto until=media().audio[ch].queued_until_us,now=kernel().now_us();
        kernel().finish(ctx,until>now?std::uint32_t((until-now)*44100u/1000000u):0u);
    });
    hle.add("sceAudio", "sceAudioOutputPannedBlocking", audio_output);
    hle.try_add("sceSasCore", "__sceSasInit", [](Runtime &, AllegrexContext &ctx) {
        audio::sas_core(arg(ctx, 0)).init(arg(ctx, 1), arg(ctx, 2), arg(ctx, 3));
        kernel().finish(ctx, 0u);
    });
    hle.try_add("sceSasCore", "__sceSasSetVoice", [](Runtime &, AllegrexContext &ctx) {
        audio::sas_core(arg(ctx, 0)).set_voice(arg(ctx, 1), arg(ctx, 2), arg(ctx, 3), arg(ctx, 4) != 0u);
        kernel().finish(ctx, 0u);
    });
    hle.try_add("sceSasCore", "__sceSasSetVoicePCM", [](Runtime &, AllegrexContext &ctx) {
        audio::sas_core(arg(ctx, 0))
            .set_voice_pcm(arg(ctx, 1), arg(ctx, 2), arg(ctx, 3), static_cast<std::int32_t>(arg(ctx, 4)));
        kernel().finish(ctx, 0u);
    });
    hle.try_add("sceSasCore", "__sceSasSetPitch", [](Runtime &, AllegrexContext &ctx) {
        audio::sas_core(arg(ctx, 0)).set_pitch(arg(ctx, 1), arg(ctx, 2));
        kernel().finish(ctx, 0u);
    });
    hle.try_add("sceSasCore", "__sceSasSetVolume", [](Runtime &, AllegrexContext &ctx) {
        audio::sas_core(arg(ctx, 0))
            .set_volume(arg(ctx, 1), static_cast<std::int32_t>(arg(ctx, 2)), static_cast<std::int32_t>(arg(ctx, 3)));
        kernel().finish(ctx, 0u);
    });
    hle.try_add("sceSasCore", "__sceSasSetSimpleADSR", [](Runtime &, AllegrexContext &ctx) {
        audio::sas_core(arg(ctx, 0)).set_simple_adsr(arg(ctx, 1), arg(ctx, 2), arg(ctx, 3));
        kernel().finish(ctx, 0u);
    });
    hle.try_add("sceSasCore", "__sceSasSetKeyOn", [](Runtime &, AllegrexContext &ctx) {
        audio::sas_core(arg(ctx, 0)).key_on(arg(ctx, 1));
        kernel().finish(ctx, 0u);
    });
    hle.try_add("sceSasCore", "__sceSasSetKeyOff", [](Runtime &, AllegrexContext &ctx) {
        audio::sas_core(arg(ctx, 0)).key_off(arg(ctx, 1));
        kernel().finish(ctx, 0u);
    });
    hle.try_add("sceSasCore", "__sceSasSetPause", [](Runtime &, AllegrexContext &ctx) {
        audio::sas_core(arg(ctx, 0)).set_pause(arg(ctx, 1), arg(ctx, 2) != 0u);
        kernel().finish(ctx, 0u);
    });
    hle.try_add("sceSasCore", "__sceSasGetEnvelopeHeight", [](Runtime &, AllegrexContext &ctx) {
        kernel().finish(ctx, static_cast<std::uint32_t>(audio::sas_core(arg(ctx, 0)).envelope_height(arg(ctx, 1))));
    });
    // Reverb is not modelled, so the sends are accepted and dropped.
    for (const char *name : {"__sceSasRevType", "__sceSasRevParam", "__sceSasRevEVOL", "__sceSasRevVON"})
        hle.try_add("sceSasCore", name, [](Runtime &, AllegrexContext &ctx) { kernel().finish(ctx, 0u); });
    hle.try_add("sceSasCore", "__sceSasGetOutputmode",
        [](Runtime &, AllegrexContext &ctx) { kernel().finish(ctx, audio::sas_core(arg(ctx, 0)).output_mode()); });
    hle.try_add("sceSasCore", "__sceSasGetEndFlag",
        [](Runtime &, AllegrexContext &ctx) { kernel().finish(ctx, audio::sas_core(arg(ctx, 0)).end_flag()); });
    hle.try_add("sceSasCore", "__sceSasCore", [](Runtime &rt, AllegrexContext &ctx) {
        sas_render(rt, arg(ctx, 0), arg(ctx, 1), false, 0u, 0u);
        kernel().finish(ctx, 0u);
    });
    hle.try_add("sceSasCore", "__sceSasCoreWithMix", [](Runtime &rt, AllegrexContext &ctx) {
        sas_render(rt, arg(ctx, 0), arg(ctx, 1), true, arg(ctx, 2), arg(ctx, 3));
        kernel().finish(ctx, 0u);
    });
}

void register_ge(HleRegistrar &hle) {
    hle.add("sceGe_user", "sceGeEdramGetAddr", [](Runtime &, AllegrexContext &ctx) {
        kernel().finish(ctx, kEdramBase);
    });
    hle.add("sceGe_user", "sceGeEdramGetSize", [](Runtime &, AllegrexContext &ctx) {
        kernel().finish(ctx, kEdramSize);
    });
    hle.add("sceGe_user", "sceGeEdramSetAddrTranslation", [](Runtime &, AllegrexContext &ctx) {
        kernel().finish(ctx, 0u);
    });
    hle.add("sceGe_user", "sceGeSetCallback", [](Runtime &rt, AllegrexContext &ctx) {
        const std::uint32_t data = arg(ctx, 0u);
        auto &memory = rt.memory();
        const std::int32_t id = media().next_ge_callback++;
        media().ge_callbacks[id] = GeCallback{memory.load32(data), memory.load32(data + 4u),
            memory.load32(data + 8u), memory.load32(data + 12u)};
        std::fprintf(stderr, "[psv-media] ge callback id=%d data=%08X signal=%08X/%08X finish=%08X/%08X\n",
            id, unsigned(data), unsigned(media().ge_callbacks[id].signal_function),
            unsigned(media().ge_callbacks[id].signal_argument),
            unsigned(media().ge_callbacks[id].finish_function),
            unsigned(media().ge_callbacks[id].finish_argument));
        std::fflush(stderr);
        kernel().finish(ctx, static_cast<std::uint32_t>(id));
    });
    hle.add("sceGe_user", "sceGeUnsetCallback", [](Runtime &, AllegrexContext &ctx) {
        media().ge_callbacks.erase(static_cast<std::int32_t>(arg(ctx, 0u)));
        kernel().finish(ctx, 0u);
    });
    const auto enqueue = [](Runtime &rt, AllegrexContext &ctx) {
        const std::uint32_t id = media().next_ge_list++;
        GeList list{};
        list.pc = arg(ctx, 0u) & 0x0FFFFFFFu;
        list.stall = arg(ctx, 1u) & 0x0FFFFFFFu;
        list.callback = static_cast<std::int32_t>(arg(ctx, 2u));
        if(id<6)std::fprintf(stderr, "[psv-media] ge enqueue id=%u pc=%08X stall=%08X callback=%d\n", unsigned(id),
            unsigned(list.pc), unsigned(list.stall), list.callback);
        std::fflush(stderr);
        media().ge_lists[id] = std::move(list);
        run_ge_list(rt, id);
        kernel().finish(ctx, id);
    };
    hle.add("sceGe_user", "sceGeListEnQueue", enqueue);
    hle.add("sceGe_user", "sceGeListEnQueueHead", enqueue);
    hle.add("sceGe_user", "sceGeListUpdateStallAddr", [](Runtime &rt, AllegrexContext &ctx) {
        const std::uint32_t id = arg(ctx, 0u);
        auto found = media().ge_lists.find(id);
        if (found == media().ge_lists.end()) {
            kernel().finish(ctx, error::kIllegalArgument);
            return;
        }
        found->second.stall = arg(ctx, 1u) & 0x0FFFFFFFu;
        run_ge_list(rt, id);
        kernel().finish(ctx, 0u);
    });
    hle.add("sceGe_user", "sceGeListSync", [](Runtime &, AllegrexContext &ctx) {
        const std::uint32_t id = arg(ctx, 0u);
        const auto found = media().ge_lists.find(id);
        const std::uint32_t state = found == media().ge_lists.end() || found->second.done ? 0u : 2u;
        kernel().finish(ctx, state);
    });
    hle.add("sceGe_user", "sceGeDrawSync", [](Runtime &, AllegrexContext &ctx) {
        std::erase_if(media().ge_lists, [](const auto &entry) { return entry.second.done; });
        kernel().finish(ctx, 0u);
    });
    hle.add("sceGe_user", "sceGeBreak", [](Runtime &, AllegrexContext &ctx) { kernel().finish(ctx, 0u); });
    hle.add("sceGe_user", "sceGeContinue", [](Runtime &, AllegrexContext &ctx) { kernel().finish(ctx, 0u); });
}

} // namespace

void attach_renderer(const psprecomp::GuestMemory &memory) {
    auto &state = media();
    state.renderer = std::make_unique<vita_bridge::Renderer>(memory);
    state.renderer->permissive = true;
    state.drawing = false;
    state.rendered_frames = 0u;
    state.display_sets = 0u;
    state.clear_logged = 0u;
    state.content_logged = 0u;
    state.frame_clear = 0u;
    state.frame_content = 0u;
    state.rejection_logged = 0u;
    state.input_logged = false;
    std::fprintf(stderr, "[game-render] GXM renderer attached (permissive GE mode)\n");
    std::fflush(stderr);
}

void detach_renderer() {
#if 1
    output.close();
#endif
    auto &state = media();
    if (!state.renderer) return;
    if (state.drawing) present_game();
    if (automatic && state.rendered_frames > 0u) capture_frame("./frame_last.ppm");
    state.renderer->finish_gpu();if(candidate::busy)abort();state.renderer.reset();
    state.drawing = false;
    std::fprintf(stderr, "[game-render] GXM renderer detached after %u frames\n", unsigned(state.rendered_frames));
    std::fflush(stderr);
}

void register_movie_skip(HleRegistrar &hle) {
    const auto succeed = [](Runtime &, AllegrexContext &ctx) { kernel().finish(ctx, 0u); };
    const auto no_data = [](Runtime &, AllegrexContext &ctx) {
        static bool once=false;if(!once){once=true;std::fprintf(stderr,"[mpeg] end of stream (decoder unavailable)\n");}
        kernel().finish(ctx, 0x80618001u);
    };
    for (const char *name : {"sceMpegInit", "sceMpegFinish", "sceMpegDelete", "sceMpegRegistStream",
             "sceMpegUnRegistStream", "sceMpegFlushAllStream", "sceMpegInitAu", "sceMpegAvcInitYCbCr",
             "sceMpegRingbufferDestruct", "sceMpegFreeAvcEsBuf"})
        hle.try_add("sceMpeg", name, succeed);
    for (const char *name :
        {"sceMpegGetAvcAu", "sceMpegGetAtracAu", "sceMpegAvcDecode", "sceMpegAtracDecode", "sceMpegAvcDecodeYCbCr",
            "sceMpegAvcDecodeStopYCbCr", "sceMpegAvcDecodeDetail", "sceMpegAvcConvertToYuv420"})
        hle.try_add("sceMpeg", name, no_data);
}
void register_media(HleRegistrar &hle) {
    register_movie_skip(hle);
    register_display_ctrl(hle);
    register_audio(hle);
    register_ge(hle);
}

bool position_only_skin(){return media().content_logged>=32u;}
} // namespace psvhost


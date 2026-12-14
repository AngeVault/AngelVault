#include "audio/audio_engine.h"

#include <miniaudio.h>
#include <extras/nodes/ma_reverb_node/ma_reverb_node.h>

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <type_traits>
#include <unordered_set>
#include <vector>

namespace {

struct Slot {
    std::unique_ptr<ma_sound> sound;   // ma_sound garde des pointeurs sur lui-même : jamais déplacé
    uint32_t generation = 1;
    bool paused = false;
};

struct EffectNode {
    std::variant<ma_lpf_node, ma_hpf_node, ma_delay_node, ma_reverb_node> node;
    ma_node* base() { return std::visit([](auto& n) { return static_cast<ma_node*>(&n); }, node); }
};

struct Bus {
    std::string name;
    ma_sound_group group{};
    uint32_t parent = 0;
    std::vector<std::unique_ptr<EffectNode>> effects;
};

ma_attenuation_model toMa(Attenuation a) {
    switch (a) {
        case Attenuation::None: return ma_attenuation_model_none;
        case Attenuation::Linear: return ma_attenuation_model_linear;
        case Attenuation::Exponential: return ma_attenuation_model_exponential;
        default: return ma_attenuation_model_inverse;
    }
}

void uninitEffect(EffectNode& e) {
    std::visit([](auto& n) {
        using T = std::decay_t<decltype(n)>;
        if constexpr (std::is_same_v<T, ma_lpf_node>) ma_lpf_node_uninit(&n, nullptr);
        else if constexpr (std::is_same_v<T, ma_hpf_node>) ma_hpf_node_uninit(&n, nullptr);
        else if constexpr (std::is_same_v<T, ma_delay_node>) ma_delay_node_uninit(&n, nullptr);
        else ma_reverb_node_uninit(&n, nullptr);
    }, e.node);
}

uint32_t filterOrder(uint32_t order) { return std::clamp<uint32_t>(order, 1, MA_MAX_FILTER_ORDER); }

// wet et dry de verblib sont mis à l'échelle en interne
void applyReverb(ma_reverb_node& n, const Reverb& rv) {
    verblib_set_room_size(&n.reverb, std::clamp(rv.roomSize, 0.f, 1.f));
    verblib_set_damping(&n.reverb, std::clamp(rv.damping, 0.f, 1.f));
    verblib_set_width(&n.reverb, std::clamp(rv.width, 0.f, 1.f));
    verblib_set_wet(&n.reverb, std::max(rv.wet, 0.f) / verblib_scalewet);
    verblib_set_dry(&n.reverb, std::max(rv.dry, 0.f) / verblib_scaledry);
}

ma_result initEffect(EffectNode& e, const AudioEffect& effect, ma_node_graph* graph, ma_uint32 channels, ma_uint32 rate) {
    if (auto* lp = std::get_if<LowPass>(&effect)) {
        auto& n = e.node.emplace<ma_lpf_node>();
        ma_lpf_node_config c = ma_lpf_node_config_init(channels, rate, lp->cutoff, filterOrder(lp->order));
        return ma_lpf_node_init(graph, &c, nullptr, &n);
    }
    if (auto* hp = std::get_if<HighPass>(&effect)) {
        auto& n = e.node.emplace<ma_hpf_node>();
        ma_hpf_node_config c = ma_hpf_node_config_init(channels, rate, hp->cutoff, filterOrder(hp->order));
        return ma_hpf_node_init(graph, &c, nullptr, &n);
    }
    if (auto* dl = std::get_if<Delay>(&effect)) {
        auto& n = e.node.emplace<ma_delay_node>();
        const auto frames = static_cast<ma_uint32>(std::max(dl->time, 0.001f) * rate);
        ma_delay_node_config c = ma_delay_node_config_init(channels, rate, frames, std::clamp(dl->decay, 0.f, 1.f));
        const ma_result r = ma_delay_node_init(graph, &c, nullptr, &n);
        if (r == MA_SUCCESS) {
            ma_delay_node_set_wet(&n, dl->wet);
            ma_delay_node_set_dry(&n, dl->dry);
        }
        return r;
    }
    // verblib ne gère que le mono et la stéréo
    const Reverb& rv = std::get<Reverb>(effect);
    auto& n = e.node.emplace<ma_reverb_node>();
    ma_reverb_node_config c = ma_reverb_node_config_init(channels, rate);
    const ma_result r = ma_reverb_node_init(graph, &c, nullptr, &n);
    if (r == MA_SUCCESS) applyReverb(n, rv);
    return r;
}

#ifdef _WIN32
// chemins utf-8 : la version char de miniaudio passe par la page de code ansi sous windows
std::wstring widen(const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())).wstring(); }
#endif

}

struct AudioEngine::Impl {
    ma_engine engine{};
    bool ready = false;
    std::vector<Slot> slots;
    std::vector<uint32_t> freeSlots;
    std::vector<std::unique_ptr<Bus>> buses;   // un parent est toujours avant ses enfants
    std::unordered_set<std::string> loaded;

    ma_resource_manager* resources() { return ma_engine_get_resource_manager(&engine); }

    Bus* bus(BusHandle h) { return h.index < buses.size() ? buses[h.index].get() : nullptr; }

    ma_sound* sound(SoundHandle h) {
        if (!ready || !h.valid() || h.index >= slots.size()) return nullptr;
        Slot& s = slots[h.index];
        return s.generation == h.generation ? s.sound.get() : nullptr;
    }

    void release(uint32_t index) {
        Slot& s = slots[index];
        if (!s.sound) return;
        ma_sound_uninit(s.sound.get());
        s.sound.reset();
        s.paused = false;
        if (++s.generation == 0) s.generation = 1;
        freeSlots.push_back(index);
    }

    ma_node* output(const Bus& b) { return &b == buses[0].get() ? ma_engine_get_endpoint(&engine) : reinterpret_cast<ma_node*>(&buses[b.parent]->group); }

    void clearEffects(Bus& b) {
        for (auto& e : b.effects) uninitEffect(*e);
        b.effects.clear();
    }

    ma_result registerFile(const std::string& path, ma_uint32 flags) {
#ifdef _WIN32
        return ma_resource_manager_register_file_w(resources(), widen(path).c_str(), flags);
#else
        return ma_resource_manager_register_file(resources(), path.c_str(), flags);
#endif
    }

    void unregisterFile(const std::string& path) {
#ifdef _WIN32
        ma_resource_manager_unregister_file_w(resources(), widen(path).c_str());
#else
        ma_resource_manager_unregister_file(resources(), path.c_str());
#endif
    }
};

AudioEngine::AudioEngine() : m_impl(std::make_unique<Impl>()) {}

AudioEngine::~AudioEngine() { shutdown(); }

bool AudioEngine::init(const AudioSettings& settings) {
    if (m_impl->ready) return true;
    ma_engine_config config = ma_engine_config_init();
    config.sampleRate = settings.sampleRate;
    config.channels = settings.channels;
    config.noDevice = settings.noDevice ? MA_TRUE : MA_FALSE;
    // sans périphérique miniaudio ne peut pas deviner le format
    if (settings.noDevice) {
        if (config.sampleRate == 0) config.sampleRate = 48000;
        if (config.channels == 0) config.channels = 2;
    }
    if (ma_engine_init(&config, &m_impl->engine) != MA_SUCCESS) {
        std::cerr << "[audio] pas de périphérique audio, son désactivé\n";
        return false;
    }
    m_impl->ready = true;

    auto master = std::make_unique<Bus>();
    master->name = "master";
    ma_sound_group_init(&m_impl->engine, 0, nullptr, &master->group);
    m_impl->buses.push_back(std::move(master));
    return true;
}

void AudioEngine::shutdown() {
    Impl& d = *m_impl;
    if (!d.ready) return;
    for (uint32_t i = 0; i < d.slots.size(); ++i) d.release(i);
    d.slots.clear();
    d.freeSlots.clear();
    // enfants d'abord : chacun est attaché à son parent
    for (auto it = d.buses.rbegin(); it != d.buses.rend(); ++it) {
        ma_sound_group_uninit(&(*it)->group);
        d.clearEffects(**it);
    }
    d.buses.clear();
    unloadAll();
    ma_engine_uninit(&d.engine);
    d.ready = false;
}

bool AudioEngine::initialized() const { return m_impl->ready; }

void AudioEngine::update() {
    Impl& d = *m_impl;
    if (!d.ready) return;
    // un son fini ou coupé en fondu n'est plus en lecture : on rend sa place
    for (uint32_t i = 0; i < d.slots.size(); ++i) {
        Slot& s = d.slots[i];
        if (s.sound && !s.paused && !ma_sound_is_playing(s.sound.get())) d.release(i);
    }
}

BusHandle AudioEngine::createBus(const std::string& name, BusHandle parent) {
    Impl& d = *m_impl;
    if (!d.ready) return {};
    if (auto existing = findBus(name)) return *existing;
    if (!d.bus(parent)) parent = {};
    Bus* p = d.bus(parent);

    auto b = std::make_unique<Bus>();
    b->name = name;
    b->parent = parent.index;
    if (ma_sound_group_init(&d.engine, 0, &p->group, &b->group) != MA_SUCCESS) return {};
    d.buses.push_back(std::move(b));
    return { static_cast<uint32_t>(d.buses.size() - 1) };
}

std::optional<BusHandle> AudioEngine::findBus(const std::string& name) const {
    const auto& buses = m_impl->buses;
    for (uint32_t i = 0; i < buses.size(); ++i)
        if (buses[i]->name == name) return BusHandle{ i };
    return std::nullopt;
}

void AudioEngine::setBusVolume(BusHandle bus, float volume) {
    if (Bus* b = m_impl->bus(bus)) ma_sound_group_set_volume(&b->group, std::max(volume, 0.f));
}

float AudioEngine::busVolume(BusHandle bus) const {
    Bus* b = m_impl->bus(bus);
    return b ? ma_sound_group_get_volume(&b->group) : 0.f;
}

void AudioEngine::setBusPaused(BusHandle bus, bool paused) {
    // un groupe arrêté ne tire plus ses entrées : les sons n'avancent plus
    if (Bus* b = m_impl->bus(bus)) paused ? ma_sound_group_stop(&b->group) : ma_sound_group_start(&b->group);
}

void AudioEngine::setBusEffects(BusHandle bus, std::span<const AudioEffect> effects) {
    Impl& d = *m_impl;
    Bus* b = d.bus(bus);
    if (!b) return;
    ma_node* groupNode = reinterpret_cast<ma_node*>(&b->group);
    ma_node_detach_output_bus(groupNode, 0);
    d.clearEffects(*b);

    const ma_uint32 channels = ma_engine_get_channels(&d.engine);
    const ma_uint32 rate = ma_engine_get_sample_rate(&d.engine);
    ma_node_graph* graph = ma_engine_get_node_graph(&d.engine);
    ma_node* prev = groupNode;
    for (const AudioEffect& effect : effects) {
        auto e = std::make_unique<EffectNode>();
        if (initEffect(*e, effect, graph, channels, rate) != MA_SUCCESS) {
            std::cerr << "[audio] effet impossible sur le bus " << b->name << "\n";
            continue;
        }
        ma_node_attach_output_bus(prev, 0, e->base(), 0);
        prev = e->base();
        b->effects.push_back(std::move(e));
    }
    ma_node_attach_output_bus(prev, 0, d.output(*b), 0);
}

bool AudioEngine::setBusEffect(BusHandle bus, std::size_t index, const AudioEffect& effect) {
    Impl& d = *m_impl;
    Bus* b = d.bus(bus);
    if (!b || index >= b->effects.size()) return false;
    auto& node = b->effects[index]->node;
    const ma_uint32 channels = ma_engine_get_channels(&d.engine);
    const ma_uint32 rate = ma_engine_get_sample_rate(&d.engine);
    // reinit garde l'état des filtres : pas de clic pendant un fondu
    if (auto* lp = std::get_if<LowPass>(&effect); lp && std::holds_alternative<ma_lpf_node>(node)) {
        ma_lpf_config c = ma_lpf_config_init(ma_format_f32, channels, rate, lp->cutoff, filterOrder(lp->order));
        return ma_lpf_node_reinit(&c, &std::get<ma_lpf_node>(node)) == MA_SUCCESS;
    }
    if (auto* hp = std::get_if<HighPass>(&effect); hp && std::holds_alternative<ma_hpf_node>(node)) {
        ma_hpf_config c = ma_hpf_config_init(ma_format_f32, channels, rate, hp->cutoff, filterOrder(hp->order));
        return ma_hpf_node_reinit(&c, &std::get<ma_hpf_node>(node)) == MA_SUCCESS;
    }
    if (auto* dl = std::get_if<Delay>(&effect); dl && std::holds_alternative<ma_delay_node>(node)) {
        auto& n = std::get<ma_delay_node>(node);
        ma_delay_node_set_decay(&n, std::clamp(dl->decay, 0.f, 1.f));
        ma_delay_node_set_wet(&n, dl->wet);
        ma_delay_node_set_dry(&n, dl->dry);
        return true;
    }
    if (auto* rv = std::get_if<Reverb>(&effect); rv && std::holds_alternative<ma_reverb_node>(node)) {
        applyReverb(std::get<ma_reverb_node>(node), *rv);
        return true;
    }
    return false;
}

bool AudioEngine::preload(const std::string& path) {
    Impl& d = *m_impl;
    if (!d.ready) return false;
    if (d.loaded.contains(path)) return true;
    if (d.registerFile(path, MA_RESOURCE_MANAGER_DATA_SOURCE_FLAG_DECODE) != MA_SUCCESS) {
        std::cerr << "[audio] impossible de charger " << path << "\n";
        return false;
    }
    d.loaded.insert(path);
    return true;
}

void AudioEngine::unload(const std::string& path) {
    Impl& d = *m_impl;
    if (d.ready && d.loaded.erase(path)) d.unregisterFile(path);
}

void AudioEngine::unloadAll() {
    Impl& d = *m_impl;
    if (d.ready)
        for (const auto& path : d.loaded) d.unregisterFile(path);
    d.loaded.clear();
}

SoundHandle AudioEngine::play(const std::string& path, const PlayParams& params) {
    Impl& d = *m_impl;
    if (!d.ready) return {};
    if (!params.stream && !preload(path)) return {};

    ma_uint32 flags = params.stream ? MA_SOUND_FLAG_STREAM : MA_SOUND_FLAG_DECODE;
    if (!params.spatial.enabled) flags |= MA_SOUND_FLAG_NO_SPATIALIZATION;
    Bus* bus = d.bus(params.bus);
    if (!bus) bus = d.buses[0].get();

    auto sound = std::make_unique<ma_sound>();
#ifdef _WIN32
    ma_result r = ma_sound_init_from_file_w(&d.engine, widen(path).c_str(), flags, &bus->group, nullptr, sound.get());
#else
    ma_result r = ma_sound_init_from_file(&d.engine, path.c_str(), flags, &bus->group, nullptr, sound.get());
#endif
    if (r != MA_SUCCESS) {
        std::cerr << "[audio] impossible de lire " << path << "\n";
        return {};
    }

    ma_sound* s = sound.get();
    ma_sound_set_volume(s, std::max(params.volume, 0.f));
    ma_sound_set_pitch(s, std::max(params.pitch, 0.01f));
    ma_sound_set_pan(s, std::clamp(params.pan, -1.f, 1.f));
    ma_sound_set_looping(s, params.loop ? MA_TRUE : MA_FALSE);
    if (params.spatial.enabled) {
        const SpatialParams& sp = params.spatial;
        ma_sound_set_attenuation_model(s, toMa(sp.attenuation));
        ma_sound_set_min_distance(s, sp.minDistance);
        ma_sound_set_max_distance(s, sp.maxDistance);
        ma_sound_set_rolloff(s, sp.rolloff);
        ma_sound_set_doppler_factor(s, sp.doppler);
        ma_sound_set_position(s, params.position.x, params.position.y, params.position.z);
    }
    if (params.fadeIn > 0.f) ma_sound_set_fade_in_milliseconds(s, 0.f, 1.f, static_cast<ma_uint64>(params.fadeIn * 1000.f));
    ma_sound_start(s);

    uint32_t index;
    if (!d.freeSlots.empty()) {
        index = d.freeSlots.back();
        d.freeSlots.pop_back();
    } else {
        index = static_cast<uint32_t>(d.slots.size());
        d.slots.emplace_back();
    }
    d.slots[index].sound = std::move(sound);
    return { index, d.slots[index].generation };
}

void AudioEngine::stop(SoundHandle sound, float fadeOut) {
    Impl& d = *m_impl;
    ma_sound* s = d.sound(sound);
    if (!s) return;
    // en fondu, update() le recycle une fois le silence atteint
    if (fadeOut > 0.f && !d.slots[sound.index].paused) ma_sound_stop_with_fade_in_milliseconds(s, static_cast<ma_uint64>(fadeOut * 1000.f));
    else d.release(sound.index);
}

void AudioEngine::stopAll() {
    Impl& d = *m_impl;
    for (uint32_t i = 0; i < d.slots.size(); ++i) d.release(i);
}

void AudioEngine::setPaused(SoundHandle sound, bool paused) {
    Impl& d = *m_impl;
    ma_sound* s = d.sound(sound);
    if (!s || d.slots[sound.index].paused == paused) return;
    d.slots[sound.index].paused = paused;
    paused ? ma_sound_stop(s) : ma_sound_start(s);
}

bool AudioEngine::exists(SoundHandle sound) const { return m_impl->sound(sound) != nullptr; }

bool AudioEngine::isPlaying(SoundHandle sound) const {
    ma_sound* s = m_impl->sound(sound);
    return s && ma_sound_is_playing(s);
}

void AudioEngine::setVolume(SoundHandle sound, float volume) {
    if (ma_sound* s = m_impl->sound(sound)) ma_sound_set_volume(s, std::max(volume, 0.f));
}

float AudioEngine::volume(SoundHandle sound) const {
    ma_sound* s = m_impl->sound(sound);
    return s ? ma_sound_get_volume(s) : 0.f;
}

void AudioEngine::setPitch(SoundHandle sound, float pitch) {
    if (ma_sound* s = m_impl->sound(sound)) ma_sound_set_pitch(s, std::max(pitch, 0.01f));
}

void AudioEngine::setPan(SoundHandle sound, float pan) {
    if (ma_sound* s = m_impl->sound(sound)) ma_sound_set_pan(s, std::clamp(pan, -1.f, 1.f));
}

void AudioEngine::setPosition(SoundHandle sound, glm::vec3 position, glm::vec3 velocity) {
    if (ma_sound* s = m_impl->sound(sound)) {
        ma_sound_set_position(s, position.x, position.y, position.z);
        ma_sound_set_velocity(s, velocity.x, velocity.y, velocity.z);
    }
}

std::size_t AudioEngine::activeSounds() const { return m_impl->slots.size() - m_impl->freeSlots.size(); }

void AudioEngine::setListener(glm::vec3 position, glm::vec3 forward, glm::vec3 up, glm::vec3 velocity) {
    Impl& d = *m_impl;
    if (!d.ready) return;
    ma_engine_listener_set_position(&d.engine, 0, position.x, position.y, position.z);
    ma_engine_listener_set_direction(&d.engine, 0, forward.x, forward.y, forward.z);
    ma_engine_listener_set_world_up(&d.engine, 0, up.x, up.y, up.z);
    ma_engine_listener_set_velocity(&d.engine, 0, velocity.x, velocity.y, velocity.z);
}

uint32_t AudioEngine::sampleRate() const { return m_impl->ready ? ma_engine_get_sample_rate(&m_impl->engine) : 0; }

uint32_t AudioEngine::channels() const { return m_impl->ready ? ma_engine_get_channels(&m_impl->engine) : 0; }

std::size_t AudioEngine::readFrames(float* out, std::size_t frameCount) {
    Impl& d = *m_impl;
    if (!d.ready) return 0;
    ma_uint64 read = 0;
    ma_engine_read_pcm_frames(&d.engine, out, frameCount, &read);
    return static_cast<std::size_t>(read);
}

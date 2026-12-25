// Funciones audio_* de GMS1 sobre el mezclador propio.
#include "runtime.h"
#include "audio.h"

namespace vs {

static const int kInstBase = 400000; // ids de instancias de sonido: como el original de GMS 1.4 (medido en M4: 400000 + n, docs/M4_HUELLA.md)
static std::map<int, int> gEmitterGain; // emitter -> gain*1000
static float gEmitter[64] = {};
static int gNextEmitter = 0;
static int gMusicVoice = 0; static float gMusicGain = 1;

static bool soundPath(Game& g, int snd, std::string& path, bool& ogg) {
    if (snd < 0 || snd >= (int)g.d.sounds.size()) return false;
    const Sound& s = g.d.sounds[snd];
    if (s.embedded >= 0) { path = g.dataDir + "/snd/" + std::to_string(s.embedded) + ".wav"; ogg = false; return true; }
    if (!s.file.empty()) {
        path = g.gameDir + "/" + s.file;
        ogg = s.file.size() > 4 && (s.file.substr(s.file.size() - 4) == ".ogg" || s.file.substr(s.file.size() - 4) == ".OGG");
        if (s.file.size() > 5 && s.file.substr(s.file.size() - 5) == ".oggx") ogg = true;   // Momodora: Ogg con otra extension
        if (!ogg && s.file.find('.') == std::string::npos) { path += ".ogg"; ogg = true; }
        return true;
    }
    return false;
}

static std::map<int, float> gSndGain;   // volumen puesto con sound_volume / audio_sound_gain sobre el sonido (no la voz)
static int gDetId = 1;
// Partida en red: el sonido se oye, pero los identificadores y "sigue sonando" salen del numero de paso (cada consola mezcla a su ritmo)
struct SonRed { int snd, desde, voz; bool loop; };
static std::map<int, SonRed> gRed;
static int vozDe(Game& g, int id) { if (!g.enRed) return id - kInstBase; auto it = gRed.find(id); return it == gRed.end() ? 0 : it->second.voz; }
static bool soundPath(Game& g, int snd, std::string& path, bool& ogg);
static bool redSuena(Game& g, int id) {
    for (auto it = gRed.begin(); it != gRed.end();) {
        if (id >= kInstBase ? it->first != id : it->second.snd != id) { ++it; continue; }
        std::string p; bool ogg; if (it->second.loop) return true;
        if (soundPath(g, it->second.snd, p, ogg) && g.frame - it->second.desde < audio::lengthSeconds(p, ogg) * 60) return true;
        it = gRed.erase(it);
    }
    return false;
}
static void redPara(int id) { for (auto it = gRed.begin(); it != gRed.end();) if (id < 0 || (id >= kInstBase ? it->first == id : it->second.snd == id)) it = gRed.erase(it); else ++it; }
static int playSnd(Game& g, int snd, bool loop, float gain) {
    if (g.det && !g.enRed) return kInstBase + gDetId++;   // modo determinista: el audio no influye en la logica
    std::string path; bool ogg;
    if (!soundPath(g, snd, path, ogg)) { g.warnOnce("sonido invalido " + std::to_string(snd)); return -1; }
    float vol = g.d.sounds[snd].volume > 0 ? g.d.sounds[snd].volume : 1.0f;
    if (auto it = gSndGain.find(snd); it != gSndGain.end()) vol = it->second;
    double t0 = Game::profNow();
    int v = audio::play(path, ogg, loop, gain * vol, 1.0f, snd);
    double ms = (Game::profNow() - t0) / 1000.0; g.audioMs += ms; g.audioCalls++;
    if (ms > 20 || g.perfVerbose) logf("[audio] play %.1f ms %s\n", ms, path.c_str());
    if (g.enRed) { int id = kInstBase + gDetId++; gRed[id] = {snd, g.frame, v, loop}; return id; }
    return v > 0 ? kInstBase + v : -1;
}

// Momodora: musica por streams (audio_create_stream con los .oggx de music/) y sonidos con posicion (sin posicion de momento)
VS_FN(audio_create_stream) {
    Sound snd; snd.name = a[0].toString(); snd.file = a[0].toString(); snd.embedded = -1; snd.volume = 1;
    g.d.sounds.push_back(snd); return Value((double)(g.d.sounds.size() - 1));
}
VS_FN(audio_destroy_stream) { return Value(); }
VS_FN(audio_play_sound_at) { return Value((double)playSnd(g, a[0].ival(), a[7].truthy(), 1.0f)); }
VS_FN(audio_sound_gain) {
    int id = a[0].ival();
    if (id >= kInstBase) audio::setGain(vozDe(g, id), (float)a[1].num(), (int)a[2].num());
    else { gSndGain[id] = (float)a[1].num(); audio::setGainTag(id, gSndGain[id]); }
    return Value();
}
VS_FN(sound_volume) { int id = a[0].ival(); gSndGain[id] = (float)a[1].num(); audio::setGainTag(id, gSndGain[id]); return Value(); }
VS_FN(audio_sound_get_gain) { return Value(1.0); }

void Game::audioInit() { audio::init(); }
void Game::audioUpdate() {}

VS_FN(audio_play_sound) { return Value((double)playSnd(g, a[0].ival(), a[2].truthy(), 1.0f)); }
VS_FN(sound_play) { return Value((double)playSnd(g, a[0].ival(), false, 1.0f)); }
VS_FN(audio_play_sound_on) {
    int em = a[0].ival(); float gain = (em >= 0 && em < 64) ? gEmitter[em] : 1.0f;
    return Value((double)playSnd(g, a[1].ival(), a[2].truthy(), gain));
}
VS_FN(audio_play_music) {
    if (gMusicVoice) audio::stop(vozDe(g, gMusicVoice));
    gMusicVoice = playSnd(g, a[0].ival(), a[1].truthy(), gMusicGain);
    return Value((double)gMusicVoice);
}
VS_FN(audio_stop_music) { if (gMusicVoice > 0) audio::stop(vozDe(g, gMusicVoice)); gMusicVoice = 0; return Value(); }
VS_FN(audio_music_gain) {
    gMusicGain = (float)a[0].num();
    if (gMusicVoice > 0) audio::setGain(vozDe(g, gMusicVoice), gMusicGain, (int)a[1].num());
    return Value();
}
VS_FN(audio_stop_sound) {
    int id = a[0].ival();
    if (id >= kInstBase) audio::stop(vozDe(g, id)); else audio::stopTag(id);
    if (g.enRed) redPara(id);
    return Value();
}
VS_FN(audio_stop_all) { audio::stopAll(); gRed.clear(); gMusicVoice = 0; return Value(); }
VS_FN(audio_is_playing) {
    int id = a[0].ival();
    if (g.enRed) return Value(redSuena(g, id) ? 1.0 : 0.0);
    if (g.det) return Value(0.0);
    return Value((id >= kInstBase ? audio::playing(id - kInstBase) : audio::playingTag(id)) ? 1.0 : 0.0);
}
VS_FN(audio_sound_pitch) {
    int id = a[0].ival();
    if (id >= kInstBase) audio::setPitch(vozDe(g, id), (float)a[1].num());
    return Value();
}
VS_FN(audio_sound_length) {
    std::string path; bool ogg; int id = a[0].ival();
    if (!soundPath(g, id, path, ogg)) return Value(0.0);
    double t0 = Game::profNow();
    float len = audio::lengthSeconds(path, ogg);
    double ms = (Game::profNow() - t0) / 1000.0; g.audioMs += ms; g.audioCalls++;
    if (ms > 20 || g.perfVerbose) logf("[audio] length %.1f ms %s\n", ms, path.c_str());
    return Value((double)len);
}
void audioResetForRestart() { audio::stopAll(); gRed.clear(); gMusicVoice = 0; gMusicGain = 1; }
VS_FN(audio_emitter_create) { int e = gNextEmitter++ % 64; gEmitter[e] = 1; return Value((double)e); }
VS_FN(audio_emitter_gain) { int e = a[0].ival(); if (e >= 0 && e < 64) gEmitter[e] = (float)a[1].num(); return Value(); }
VS_FN(audio_emitter_position) { return Value(); }
VS_FN(audio_listener_position) { return Value(); }

} // namespace vs

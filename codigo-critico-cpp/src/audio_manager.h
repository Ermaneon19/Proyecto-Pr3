// Gestor central de musica adaptativa y efectos de sonido (SFX).
//
// Estructuras de datos de DeSiGNAR aplicadas:
// 1. Designar::Digraph<MusicNodeInfo, MusicTransitionInfo, int>:
//    Modela los estados musicales (Menu, Ambientacion, Amenaza/Jefe-Elite, Muerte)
//    como nodos y las reglas validas de transicion (con su tiempo de crossfade)
//    como arcos dirigidos. En cada cambio solo se recorren los arcos salientes
//    del nodo actual con AdjacentArcIterator en O(grado_salida).
// 2. Designar::HashMap<int, SfxDef> y Designar::HashMap<int, MusicGraph::Node *>:
//    Indexan en O(1) esperado el catalogo de efectos y los nodos del grafo musical.
// 3. Designar::DynHeap<SfxRequest, SfxRequestMaxCmp> (Max-Heap) +
//    Designar::FixedHeap<ActiveVoice, ActiveVoiceMinCmp, SFX_POOL_SIZE> (Min-Heap):
//    Despachan las peticiones de sonido del frame de mayor a menor prioridad y,
//    si los canales del pool estan ocupados, consultan en O(1) la voz activa mas
//    debil (top()) para aplicar robo de voces (voice stealing) en O(log K).
#pragma once

#include <graph.hpp>
#include <heap.hpp>
#include <map.hpp>

#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_player.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/ref.hpp>

#include <cstdint>

namespace cc {

enum MusicState {
	MUSIC_NONE = -1,
	MUSIC_MENU = 0, // menu.mp3: menu principal, crear/cargar partida y ranking
	MUSIC_AMBIENT = 1, // ambientacion.wav: exploracion y oleadas normales
	MUSIC_THREAT = 2, // oleada.wav: enemigo elite vivo o batalla de jefe (1000 pts)
	MUSIC_DEATH = 3, // silencio musical al morir / pantalla de Game Over
	MUSIC_COUNT = 4
};

enum SfxId {
	SFX_LASER = 0, // laser.mp3: disparo del rifle
	SFX_DASH = 1, // dash.mp3: impulso con Espacio / Shift
	SFX_LEVEL_UP = 2, // level_up.mp3: subida de nivel
	SFX_DEATH = 3, // muerte.mp3: muerte del soldado
	SFX_COUNT = 4
};

struct MusicNodeInfo {
	int state = MUSIC_NONE;
	const char *path = nullptr;
	float volume_db = -3.0f;
	bool loop = true;
	godot::Ref<godot::AudioStream> stream;
};

struct MusicTransitionInfo {
	float crossfade_sec = 0.8f;
};

struct SfxDef {
	int id = SFX_LASER;
	const char *path = nullptr;
	float base_priority = 20.0f;
	float cooldown_sec = 0.05f;
	float volume_db = -3.0f;
	float pitch_jitter = 0.0f;
	godot::Ref<godot::AudioStream> stream;
};

struct SfxRequest {
	int sfx_id = SFX_LASER;
	float priority = 0.0f;
	float volume_db = 0.0f;
	float pitch_scale = 1.0f;
	uint64_t sequence = 0;
};

// DeSiGNAR implementa un Min-Heap respecto a cmp(hijo, padre):
// devolver true cuando a tiene MAYOR prioridad convierte DynHeap en un Max-Heap.
struct SfxRequestMaxCmp {
	bool operator()(const SfxRequest &a, const SfxRequest &b) const {
		if (a.priority != b.priority) {
			return a.priority > b.priority;
		}
		return a.sequence < b.sequence;
	}
};

struct ActiveVoice {
	int channel = 0;
	float priority = 0.0f;
	double started_at = 0.0;
};

// Min-Heap para que top() exponga en O(1) el canal activo de MENOR prioridad
// (y, a igual prioridad, el mas antiguo) para el robo de voces.
struct ActiveVoiceMinCmp {
	bool operator()(const ActiveVoice &a, const ActiveVoice &b) const {
		if (a.priority != b.priority) {
			return a.priority < b.priority;
		}
		return a.started_at < b.started_at;
	}
};

class AudioManager : public godot::Node {
	GDCLASS(AudioManager, godot::Node)

public:
	static constexpr Designar::nat_t SFX_POOL_SIZE = 12;

	AudioManager() = default;
	~AudioManager() override;

	void _ready() override;
	void _exit_tree() override;
	void _process(double delta) override;

	// Obtiene o crea el AudioManager persistente colgado de SceneTree::get_root().
	static AudioManager *ensure(godot::Node *context);
	static void play_music(godot::Node *context, MusicState state);
	static void play_sfx(godot::Node *context, SfxId id, float priority_bonus = 0.0f);
	static void stop_sfx(godot::Node *context, SfxId id);

	void request_music(MusicState target);
	void enqueue_sfx(SfxId id, float priority_bonus = 0.0f);
	void cancel_sfx(SfxId id);

protected:
	static void _bind_methods() {}

private:
	using MusicGraph = Designar::Digraph<MusicNodeInfo, MusicTransitionInfo, int>;

	static AudioManager *s_instance;

	bool initialized = false;
	double clock_sec = 0.0;
	uint64_t next_sequence = 1;

	// --- DeSiGNAR: Grafo dirigido de estados musicales ---
	MusicGraph music_graph;
	Designar::HashMap<int, MusicGraph::Node *> music_nodes;
	MusicGraph::Node *current_music_node = nullptr;
	MusicState current_music_state = MUSIC_NONE;
	MusicState pending_initial_music = MUSIC_NONE;

	godot::AudioStreamPlayer *music_active = nullptr;
	godot::AudioStreamPlayer *music_fading = nullptr;
	float active_target_db = -3.0f;
	float fade_from_gain = 1.0f;
	float crossfade_duration = 0.0f;
	float crossfade_elapsed = 0.0f;
	bool crossfading = false;
	bool music_paused = false;

	// --- DeSiGNAR: Catalogo y colas de prioridad de SFX ---
	Designar::HashMap<int, SfxDef> sfx_catalog;
	Designar::DynHeap<SfxRequest, SfxRequestMaxCmp> pending_sfx;
	Designar::FixedHeap<ActiveVoice, ActiveVoiceMinCmp, SFX_POOL_SIZE> active_voices;
	godot::AudioStreamPlayer *sfx_pool[SFX_POOL_SIZE] = {};
	int channel_sfx_id[SFX_POOL_SIZE] = {};
	double last_sfx_time[SFX_COUNT] = { -10.0, -10.0, -10.0, -10.0 };

	void init();
	void build_music_graph();
	void build_sfx_catalog();
	void apply_music_pause(bool paused);
	void update_crossfade(float delta);
	void flush_sfx_queue();
	void trigger_voice(int channel, const SfxDef &def, const SfxRequest &req);

	static godot::Ref<godot::AudioStream> load_audio_stream(const char *res_path, bool loop);
	static godot::Ref<godot::AudioStream> load_mp3_stream(const char *res_path, bool loop);
	static godot::Ref<godot::AudioStream> load_wav_stream(const char *res_path, bool loop);
	static float gain_to_db(float gain);
	static float db_to_gain(float db);
};

} // namespace cc

#include "audio_manager.h"

#include "util.h"

#include <godot_cpp/classes/audio_stream_mp3.hpp>
#include <godot_cpp/classes/audio_stream_wav.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>

using namespace godot;

namespace cc {

AudioManager *AudioManager::s_instance = nullptr;

namespace {

constexpr float SILENT_DB = -60.0f;

inline uint16_t read_le16(const uint8_t *p) {
	return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
}

inline uint32_t read_le32(const uint8_t *p) {
	return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

} // namespace

AudioManager::~AudioManager() {
	if (s_instance == this) {
		s_instance = nullptr;
	}
}

AudioManager *AudioManager::ensure(Node *context) {
	if (Engine::get_singleton()->is_editor_hint()) {
		return nullptr;
	}
	if (s_instance != nullptr) {
		return s_instance;
	}
	if (context == nullptr) {
		return nullptr;
	}
	SceneTree *tree = context->get_tree();
	if (tree == nullptr || tree->get_root() == nullptr) {
		return nullptr;
	}

	s_instance = memnew(AudioManager);
	s_instance->set_name("AudioManager");
	// Sigue procesando crossfades y efectos aunque el arbol este en pausa (subida de nivel / pausa).
	s_instance->set_process_mode(Node::PROCESS_MODE_ALWAYS);
	s_instance->init();
	tree->get_root()->call_deferred("add_child", s_instance);
	return s_instance;
}

void AudioManager::play_music(Node *context, MusicState state) {
	if (AudioManager *mgr = ensure(context)) {
		mgr->request_music(state);
	}
}

void AudioManager::play_sfx(Node *context, SfxId id, float priority_bonus) {
	if (AudioManager *mgr = ensure(context)) {
		mgr->enqueue_sfx(id, priority_bonus);
	}
}

void AudioManager::stop_sfx(Node *context, SfxId id) {
	if (AudioManager *mgr = ensure(context)) {
		mgr->cancel_sfx(id);
	}
}

float AudioManager::gain_to_db(float gain) {
	if (gain <= 0.001f) {
		return SILENT_DB;
	}
	return 20.0f * std::log10(gain);
}

float AudioManager::db_to_gain(float db) {
	if (db <= SILENT_DB) {
		return 0.0f;
	}
	return std::pow(10.0f, db / 20.0f);
}

Ref<AudioStream> AudioManager::load_mp3_stream(const char *res_path, bool loop) {
	const String path(res_path);
	PackedByteArray bytes = FileAccess::get_file_as_bytes(path);
	if (bytes.is_empty()) {
		if (ResourceLoader::get_singleton()->exists(path)) {
			Ref<AudioStream> loaded = ResourceLoader::get_singleton()->load(path);
			Ref<AudioStreamMP3> mp3 = loaded;
			if (mp3.is_valid()) {
				mp3->set_loop(loop);
			}
			return loaded;
		}
		UtilityFunctions::push_warning(String("AudioManager: no se pudo leer MP3: ") + path);
		return Ref<AudioStream>();
	}
	Ref<AudioStreamMP3> mp3;
	mp3.instantiate();
	mp3->set_data(bytes);
	mp3->set_loop(loop);
	return mp3;
}

Ref<AudioStream> AudioManager::load_wav_stream(const char *res_path, bool loop) {
	const String path(res_path);
	PackedByteArray bytes = FileAccess::get_file_as_bytes(path);
	if (bytes.size() < 44) {
		if (ResourceLoader::get_singleton()->exists(path)) {
			return ResourceLoader::get_singleton()->load(path);
		}
		UtilityFunctions::push_warning(String("AudioManager: no se pudo leer WAV: ") + path);
		return Ref<AudioStream>();
	}

	const uint8_t *ptr = bytes.ptr();
	const size_t total_size = size_t(bytes.size());
	if (std::memcmp(ptr, "RIFF", 4) != 0 || std::memcmp(ptr + 8, "WAVE", 4) != 0) {
		UtilityFunctions::push_warning(String("AudioManager: encabezado RIFF/WAVE invalido en ") + path);
		return Ref<AudioStream>();
	}

	bool found_fmt = false;
	bool found_data = false;
	uint16_t audio_format = 1;
	uint16_t channels = 2;
	uint32_t sample_rate = 48000;
	uint16_t bits_per_sample = 16;
	size_t pcm_offset = 0;
	size_t pcm_size = 0;

	size_t offset = 12;
	while (offset + 8 <= total_size) {
		const uint8_t *chunk_hdr = ptr + offset;
		uint32_t chunk_size = read_le32(chunk_hdr + 4);
		const size_t data_pos = offset + 8;
		if (data_pos + chunk_size > total_size) {
			chunk_size = uint32_t(total_size - data_pos);
		}

		if (std::memcmp(chunk_hdr, "fmt ", 4) == 0 && chunk_size >= 16) {
			audio_format = read_le16(ptr + data_pos);
			channels = read_le16(ptr + data_pos + 2);
			sample_rate = read_le32(ptr + data_pos + 4);
			bits_per_sample = read_le16(ptr + data_pos + 14);
			found_fmt = true;
		} else if (std::memcmp(chunk_hdr, "data", 4) == 0) {
			pcm_offset = data_pos;
			pcm_size = size_t(chunk_size);
			found_data = true;
			if (found_fmt) {
				break;
			}
		}

		const size_t pad = (chunk_size & 1u) != 0 ? 1u : 0u;
		offset = data_pos + size_t(chunk_size) + pad;
	}

	if (!found_fmt || !found_data || pcm_size == 0) {
		UtilityFunctions::push_warning(String("AudioManager: chunks fmt/data incompletos en ") + path);
		return Ref<AudioStream>();
	}

	Ref<AudioStreamWAV> wav;
	wav.instantiate();
	wav->set_stereo(channels >= 2);
	wav->set_mix_rate(int32_t(sample_rate));

	PackedByteArray pcm;
	int bytes_per_sample = 2;

	if (audio_format == 1 && bits_per_sample == 16) {
		pcm.resize(int64_t(pcm_size));
		std::memcpy(pcm.ptrw(), ptr + pcm_offset, pcm_size);
		wav->set_format(AudioStreamWAV::FORMAT_16_BITS);
		bytes_per_sample = 2;
	} else if (audio_format == 1 && bits_per_sample == 8) {
		// WAV PCM de 8 bits es sin signo (0..255); AudioStreamWAV espera 8 bits con signo (-128..127).
		pcm.resize(int64_t(pcm_size));
		uint8_t *dst = pcm.ptrw();
		const uint8_t *src = ptr + pcm_offset;
		for (size_t i = 0; i < pcm_size; i++) {
			dst[i] = uint8_t(int(src[i]) - 128);
		}
		wav->set_format(AudioStreamWAV::FORMAT_8_BITS);
		bytes_per_sample = 1;
	} else if (audio_format == 1 && bits_per_sample == 24) {
		const size_t samples = pcm_size / 3;
		pcm.resize(int64_t(samples * 2));
		uint8_t *dst = pcm.ptrw();
		const uint8_t *src = ptr + pcm_offset;
		for (size_t i = 0; i < samples; i++) {
			dst[i * 2] = src[i * 3 + 1];
			dst[i * 2 + 1] = src[i * 3 + 2];
		}
		wav->set_format(AudioStreamWAV::FORMAT_16_BITS);
		bytes_per_sample = 2;
	} else if (audio_format == 3 && bits_per_sample == 32) {
		const size_t samples = pcm_size / 4;
		pcm.resize(int64_t(samples * 2));
		uint8_t *dst = pcm.ptrw();
		const uint8_t *src = ptr + pcm_offset;
		for (size_t i = 0; i < samples; i++) {
			float sample = 0.0f;
			std::memcpy(&sample, src + i * 4, sizeof(float));
			sample = std::clamp(sample, -1.0f, 1.0f);
			const int16_t s16 = int16_t(std::lround(sample * 32767.0f));
			dst[i * 2] = uint8_t(s16 & 0xFF);
			dst[i * 2 + 1] = uint8_t((uint16_t(s16) >> 8) & 0xFF);
		}
		wav->set_format(AudioStreamWAV::FORMAT_16_BITS);
		bytes_per_sample = 2;
	} else {
		UtilityFunctions::push_warning(String("AudioManager: formato WAV no soportado en ") + path);
		return Ref<AudioStream>();
	}

	wav->set_data(pcm);
	if (loop) {
		const int32_t frame_bytes = std::max(1, int32_t(channels) * int32_t(bytes_per_sample));
		wav->set_loop_begin(0);
		wav->set_loop_end(int32_t(pcm.size()) / frame_bytes);
		wav->set_loop_mode(AudioStreamWAV::LOOP_FORWARD);
	} else {
		wav->set_loop_mode(AudioStreamWAV::LOOP_DISABLED);
	}
	return wav;
}

Ref<AudioStream> AudioManager::load_audio_stream(const char *res_path, bool loop) {
	if (res_path == nullptr || res_path[0] == '\0') {
		return Ref<AudioStream>();
	}
	const size_t len = std::strlen(res_path);
	if (len >= 4 && std::strcmp(res_path + len - 4, ".wav") == 0) {
		return load_wav_stream(res_path, loop);
	}
	return load_mp3_stream(res_path, loop);
}

void AudioManager::init() {
	if (initialized) {
		return;
	}
	initialized = true;

	music_active = memnew(AudioStreamPlayer);
	music_active->set_name("MusicDeckA");
	add_child(music_active);

	music_fading = memnew(AudioStreamPlayer);
	music_fading->set_name("MusicDeckB");
	add_child(music_fading);

	for (Designar::nat_t i = 0; i < SFX_POOL_SIZE; i++) {
		AudioStreamPlayer *player = memnew(AudioStreamPlayer);
		player->set_name(String("SfxVoice") + String::num_int64(int64_t(i)));
		add_child(player);
		sfx_pool[i] = player;
		channel_sfx_id[i] = -1;
	}

	build_music_graph();
	build_sfx_catalog();
}

void AudioManager::build_music_graph() {
	music_graph.clear();
	music_nodes.clear();

	static const struct {
		MusicState state;
		const char *path;
		float volume_db;
		bool loop;
	} STATES[] = {
		{ MUSIC_MENU, "res://audio/menu.mp3", -3.0f, true },
		{ MUSIC_AMBIENT, "res://audio/ambientacion.wav", -4.5f, true },
		{ MUSIC_THREAT, "res://audio/oleada.wav", -2.5f, true },
		{ MUSIC_DEATH, nullptr, SILENT_DB, false },
	};

	for (const auto &entry : STATES) {
		MusicNodeInfo info;
		info.state = entry.state;
		info.path = entry.path;
		info.volume_db = entry.volume_db;
		info.loop = entry.loop;
		info.stream = load_audio_stream(entry.path, entry.loop);
		MusicGraph::Node *node = music_graph.insert_node(std::move(info));
		music_nodes.insert(int(entry.state), node);
	}

	auto add_rule = [&](MusicState from, MusicState to, float fade_sec) {
		MusicGraph::Node **src = music_nodes.search(int(from));
		MusicGraph::Node **tgt = music_nodes.search(int(to));
		if (src != nullptr && tgt != nullptr) {
			music_graph.insert_arc(*src, *tgt, MusicTransitionInfo{ fade_sec });
		}
	};

	// Reglas dirigidas de musica adaptativa:
	add_rule(MUSIC_MENU, MUSIC_AMBIENT, 0.8f); // comenzar o cargar partida
	add_rule(MUSIC_AMBIENT, MUSIC_THREAT, 0.55f); // aparece un elite o inicia duelo de jefe (1000 pts)
	add_rule(MUSIC_THREAT, MUSIC_AMBIENT, 1.35f); // jefe o elite derrotado, vuelve la calma
	add_rule(MUSIC_AMBIENT, MUSIC_DEATH, 0.2f); // el jugador muere en oleada normal
	add_rule(MUSIC_THREAT, MUSIC_DEATH, 0.2f); // el jugador muere frente a un elite
	add_rule(MUSIC_DEATH, MUSIC_AMBIENT, 0.7f); // boton Reintentar desde Game Over
	add_rule(MUSIC_DEATH, MUSIC_MENU, 0.8f); // volver al menu o ver ranking tras Game Over
	add_rule(MUSIC_AMBIENT, MUSIC_MENU, 0.8f); // salir al menu desde la pausa
	add_rule(MUSIC_THREAT, MUSIC_MENU, 0.8f); // salir al menu durante combate intenso
}

void AudioManager::build_sfx_catalog() {
	sfx_catalog.clear();

	static const struct {
		SfxId id;
		const char *path;
		float priority;
		float cooldown_sec;
		float volume_db;
		float pitch_jitter;
	} DEFS[] = {
		{ SFX_LASER, "res://audio/laser.mp3", 20.0f, 0.065f, -8.5f, 0.06f },
		{ SFX_DASH, "res://audio/dash.mp3", 60.0f, 0.08f, -1.5f, 0.04f },
		{ SFX_LEVEL_UP, "res://audio/level_up.mp3", 80.0f, 0.12f, -1.0f, 0.0f },
		{ SFX_DEATH, "res://audio/muerte.mp3", 100.0f, 0.0f, 0.0f, 0.0f },
	};

	for (const auto &entry : DEFS) {
		SfxDef def;
		def.id = entry.id;
		def.path = entry.path;
		def.base_priority = entry.priority;
		def.cooldown_sec = entry.cooldown_sec;
		def.volume_db = entry.volume_db;
		def.pitch_jitter = entry.pitch_jitter;
		def.stream = load_audio_stream(entry.path, false);
		sfx_catalog.insert(int(entry.id), std::move(def));
	}
}

void AudioManager::_ready() {
	init();
	if (pending_initial_music != MUSIC_NONE) {
		const MusicState target = pending_initial_music;
		pending_initial_music = MUSIC_NONE;
		request_music(target);
	}
	flush_sfx_queue();
}

void AudioManager::_exit_tree() {
	if (music_active != nullptr) {
		music_active->stop();
		music_active->set_stream(Ref<AudioStream>());
	}
	if (music_fading != nullptr) {
		music_fading->stop();
		music_fading->set_stream(Ref<AudioStream>());
	}
	for (Designar::nat_t i = 0; i < SFX_POOL_SIZE; i++) {
		if (sfx_pool[i] != nullptr) {
			sfx_pool[i]->stop();
			sfx_pool[i]->set_stream(Ref<AudioStream>());
		}
	}
	active_voices.clear();
	pending_sfx.clear();
	music_nodes.clear();
	music_graph.clear();
	sfx_catalog.clear();
	current_music_node = nullptr;
	current_music_state = MUSIC_NONE;
	initialized = false;
	if (s_instance == this) {
		s_instance = nullptr;
	}
}

void AudioManager::apply_music_pause(bool paused) {
	if (music_paused == paused) {
		return;
	}
	music_paused = paused;
	if (music_active != nullptr) {
		music_active->set_stream_paused(paused);
	}
	if (music_fading != nullptr) {
		music_fading->set_stream_paused(paused);
	}
}

void AudioManager::_process(double p_delta) {
	const float delta = std::min(float(p_delta), 0.1f);
	clock_sec += double(delta);

	// Pausa las bandejas de musica cuando el arbol de escenas esta en pausa
	// (arbol de habilidades, menu de pausa, guia o recompensa), dejando activos los SFX.
	const bool tree_paused = (get_tree() != nullptr && get_tree()->is_paused());
	apply_music_pause(tree_paused);

	if (!music_paused && crossfading) {
		update_crossfade(delta);
	}
	flush_sfx_queue();
}

void AudioManager::request_music(MusicState target) {
	init();
	if (!is_inside_tree()) {
		pending_initial_music = target;
		return;
	}
	if (target == current_music_state) {
		return;
	}

	MusicGraph::Node **target_ptr = music_nodes.search(int(target));
	if (target_ptr == nullptr || *target_ptr == nullptr) {
		return;
	}
	MusicGraph::Node *next_node = *target_ptr;

	// Despausa temporalmente las bandejas antes de consultar is_playing() o iniciar nuevo stream.
	apply_music_pause(false);

	// Primera pista reproducida al arrancar el juego: sin crossfade previo.
	if (current_music_node == nullptr) {
		current_music_node = next_node;
		current_music_state = target;
		const MusicNodeInfo &info = next_node->get_info();
		active_target_db = info.volume_db;
		crossfading = false;
		music_fading->stop();
		if (info.stream.is_valid()) {
			music_active->set_stream(info.stream);
			music_active->set_volume_db(info.volume_db);
			music_active->play();
		} else {
			music_active->stop();
		}
		if (get_tree() != nullptr && get_tree()->is_paused()) {
			apply_music_pause(true);
		}
		return;
	}

	// DeSiGNAR: recorre unicamente los arcos salientes del estado musical actual
	// en O(grado_salida) para validar la transicion y obtener su tiempo de mezcla.
	float fade_sec = 0.7f;
	for (MusicGraph::AdjacentArcIterator it(music_graph, current_music_node); it.has_current(); it.next()) {
		if (it.get_tgt_node() == next_node) {
			fade_sec = it.get_current()->get_info().crossfade_sec;
			break;
		}
	}

	current_music_node = next_node;
	current_music_state = target;
	const MusicNodeInfo &next_info = next_node->get_info();

	// Intercambia las bandejas A/B: la pista actual pasa a desvanecerse y la nueva entra.
	std::swap(music_active, music_fading);
	fade_from_gain = music_fading->is_playing() ? db_to_gain(float(music_fading->get_volume_db())) : 0.0f;
	active_target_db = next_info.volume_db;

	if (fade_sec <= 0.02f) {
		music_fading->stop();
		crossfading = false;
		if (next_info.stream.is_valid()) {
			music_active->set_stream(next_info.stream);
			music_active->set_volume_db(active_target_db);
			music_active->play();
		} else {
			music_active->stop();
		}
		if (get_tree() != nullptr && get_tree()->is_paused()) {
			apply_music_pause(true);
		}
		return;
	}

	crossfade_duration = fade_sec;
	crossfade_elapsed = 0.0f;
	crossfading = true;

	if (next_info.stream.is_valid()) {
		music_active->set_stream(next_info.stream);
		music_active->set_volume_db(SILENT_DB);
		music_active->play();
	} else {
		music_active->stop();
	}
	if (get_tree() != nullptr && get_tree()->is_paused()) {
		apply_music_pause(true);
	}
}

void AudioManager::update_crossfade(float delta) {
	crossfade_elapsed += delta;
	const float t = crossfade_duration > 0.001f ? clampf(crossfade_elapsed / crossfade_duration, 0.0f, 1.0f) : 1.0f;

	if (music_fading->is_playing()) {
		const float out_gain = fade_from_gain * (1.0f - t);
		music_fading->set_volume_db(gain_to_db(out_gain));
		if (t >= 1.0f) {
			music_fading->stop();
		}
	}

	if (music_active->is_playing()) {
		const float target_gain = db_to_gain(active_target_db);
		music_active->set_volume_db(gain_to_db(target_gain * t));
	}

	if (t >= 1.0f) {
		if (music_active->is_playing()) {
			music_active->set_volume_db(active_target_db);
		}
		crossfading = false;
	}
}

void AudioManager::enqueue_sfx(SfxId id, float priority_bonus) {
	init();
	if (id < 0 || id >= SFX_COUNT) {
		return;
	}
	const SfxDef *def = sfx_catalog.search(int(id));
	if (def == nullptr || !def->stream.is_valid()) {
		return;
	}
	if (clock_sec - last_sfx_time[id] < double(def->cooldown_sec)) {
		return;
	}

	SfxRequest req;
	req.sfx_id = int(id);
	req.priority = def->base_priority + priority_bonus;
	req.volume_db = def->volume_db;
	req.pitch_scale = def->pitch_jitter > 0.0f
			? 1.0f + frange(-def->pitch_jitter, def->pitch_jitter)
			: 1.0f;
	req.sequence = next_sequence++;

	// DeSiGNAR: encola en el Max-Heap en O(log M).
	pending_sfx.insert(req);
}

void AudioManager::flush_sfx_queue() {
	if (!is_inside_tree() || pending_sfx.is_empty()) {
		return;
	}

	// 1. Depura el Min-Heap conservando solo las voces que siguen reproduciendose
	//    e identifica los canales libres del pool fijo.
	bool channel_busy[SFX_POOL_SIZE] = {};
	ActiveVoice alive_voices[SFX_POOL_SIZE];
	Designar::nat_t alive_count = 0;

	while (!active_voices.is_empty()) {
		const ActiveVoice v = active_voices.get();
		if (v.channel >= 0 && Designar::nat_t(v.channel) < SFX_POOL_SIZE &&
				sfx_pool[v.channel] != nullptr && sfx_pool[v.channel]->is_playing()) {
			channel_busy[v.channel] = true;
			alive_voices[alive_count++] = v;
		}
	}
	for (Designar::nat_t i = 0; i < alive_count; i++) {
		active_voices.insert(alive_voices[i]);
	}

	int free_channels[SFX_POOL_SIZE];
	int free_count = 0;
	for (Designar::nat_t ch = 0; ch < SFX_POOL_SIZE; ch++) {
		if (!channel_busy[ch] && sfx_pool[ch] != nullptr) {
			free_channels[free_count++] = int(ch);
		}
	}

	// 2. Despacha las peticiones desde la mas prioritaria (Max-Heap::get() en O(log M)).
	while (!pending_sfx.is_empty()) {
		const SfxRequest req = pending_sfx.get();
		if (req.sfx_id < 0 || req.sfx_id >= SFX_COUNT) {
			continue;
		}
		const SfxDef *def = sfx_catalog.search(req.sfx_id);
		if (def == nullptr || !def->stream.is_valid()) {
			continue;
		}
		// Evita que varios disparos generados en el mismo frame se superpongan con fase identica.
		if (clock_sec - last_sfx_time[req.sfx_id] < double(def->cooldown_sec)) {
			continue;
		}

		if (free_count > 0) {
			const int channel = free_channels[--free_count];
			trigger_voice(channel, *def, req);
			continue;
		}

		// DeSiGNAR: Pool lleno -> consulta en O(1) la voz activa mas debil en el Min-Heap.
		// Si el sonido entrante tiene mayor o igual prioridad que el mas debil/antiguo, le roba el canal.
		if (!active_voices.is_empty() && req.priority >= active_voices.top().priority) {
			const ActiveVoice stolen = active_voices.get();
			trigger_voice(stolen.channel, *def, req);
		}
	}
}

void AudioManager::trigger_voice(int channel, const SfxDef &def, const SfxRequest &req) {
	AudioStreamPlayer *player = sfx_pool[channel];
	player->stop();
	player->set_stream(def.stream);
	player->set_volume_db(req.volume_db);
	player->set_pitch_scale(req.pitch_scale);
	player->play();

	channel_sfx_id[channel] = req.sfx_id;
	last_sfx_time[req.sfx_id] = clock_sec;
	active_voices.insert(ActiveVoice{ channel, req.priority, clock_sec });
}

void AudioManager::cancel_sfx(SfxId id) {
	for (Designar::nat_t ch = 0; ch < SFX_POOL_SIZE; ch++) {
		if (channel_sfx_id[ch] == int(id) && sfx_pool[ch] != nullptr && sfx_pool[ch]->is_playing()) {
			sfx_pool[ch]->stop();
			channel_sfx_id[ch] = -1;
		}
	}
}

} // namespace cc

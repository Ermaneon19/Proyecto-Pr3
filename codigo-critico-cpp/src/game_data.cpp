#include "game_data.h"
#include "util.h"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/global_constants.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_map.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/variant.hpp>

// DeSiGNAR: DynArray y merge_sort usados para ordenar el ranking.
#include <array.hpp>
#include <sort.hpp>

#include <algorithm>
#include <cmath>
#include <string>

using namespace godot;

namespace cc {

static const char *SAVE_PATH = "user://save.json";
static const char *SAVE_SLOTS_PATH = "user://save_slots.json";
static const char *RANKING_PATH = "user://ranking.json";

static std::string to_utf8_key(const String &name) {
	CharString encoded = name.utf8();
	return std::string(encoded.get_data(), size_t(encoded.length()));
}

static bool same_save_slot_name(const String &a, const String &b) {
	return a.strip_edges().nocasecmp_to(b.strip_edges()) == 0;
}

static bool ranks_before(const RankEntry &a, const RankEntry &b) {
	if (a.score != b.score) return a.score > b.score;
	if (a.time != b.time) return a.time > b.time;
	if (a.level != b.level) return a.level > b.level;
	return a.kills > b.kills;
}

static void sort_ranking(std::vector<RankEntry> &ranking) {
	// DeSiGNAR: convierte el vector al formato DynArray y ordena con merge_sort.
	Designar::DynArray<RankEntry> entries;
	for (const RankEntry &entry : ranking) {
		entries.append(entry);
	}
	Designar::merge_sort(entries, ranks_before);
	ranking.clear();
	for (const RankEntry &entry : entries) {
		ranking.push_back(entry);
	}
}

const MetaUpgradeDef GameData::UPGRADES[M_COUNT] = {
	{ "damage", "Munición perforante", "+10% daño", 15, 20 },
	{ "fire_rate", "Cargador rápido", "+8% cadencia de fuego", 15, 15 },
	{ "max_hp", "Blindaje pesado", "+20 vida máxima", 10, 20 },
	{ "speed", "Servomotores", "+5% velocidad", 12, 10 },
	{ "magnet", "Imán de núcleos", "+15% radio de recolección", 8, 10 },
	{ "greed", "Contrato de minería", "+10% núcleos obtenidos", 25, 20 },
	{ "regen", "Estimulantes", "+0.3 vida por segundo", 30, 10 },
};

GameData &GameData::get() {
	static GameData instance;
	static bool loaded = false;
	if (!loaded) {
		loaded = true;
		instance.load_ranking();
		instance.load_save_slots();
		if (!instance.save_slots.empty()) {
			String preferred_id = instance.active_save_id;
			if (preferred_id.is_empty()) {
				preferred_id = instance.save_slots.back().id;
			}
			if (!instance.load_save_slot(preferred_id)) {
				for (auto it = instance.save_slots.rbegin(); it != instance.save_slots.rend(); ++it) {
					if (it->id != preferred_id && instance.load_save_slot(it->id)) {
						break;
					}
				}
			}
		} else if (FileAccess::file_exists(SAVE_PATH) && instance.load_game(SAVE_PATH)) {
			SaveSlot legacy_slot;
			legacy_slot.id = "1";
			legacy_slot.name = instance.player_name.strip_edges();
			if (legacy_slot.name.is_empty()) {
				legacy_slot.name = "Partida anterior";
				instance.player_name = legacy_slot.name;
			}
			instance.save_slots.push_back(legacy_slot);
			instance.active_save_id = legacy_slot.id;
			instance.save_save_slots();
			instance.save_game();
		}
	}
	return instance;
}

int GameData::get_cost(int id) const {
	return int(std::round(UPGRADES[id].base_cost * std::pow(1.6, double(levels[id]))));
}

void GameData::reset_progress() {
	cores = 0;
	std::fill(levels, levels + M_COUNT, 0);
	best_time = 0.0f;
	best_kills = 0;
	best_score = 0;
	player_name = "";
	last_run = RunResult();
	player_stats.clear();
	player_stats_index = Designar::HashMap<std::string, size_t>();
}

bool GameData::has_save_slot_name(const String &name) const {
	String clean_name = name.strip_edges();
	if (clean_name.is_empty()) {
		return false;
	}
	for (const SaveSlot &slot : save_slots) {
		if (same_save_slot_name(slot.name, clean_name)) {
			return true;
		}
	}
	return false;
}

bool GameData::create_save_slot(const String &name) {
	String clean_name = name.strip_edges();
	if (clean_name.is_empty() || has_save_slot_name(clean_name)) {
		return false;
	}

	int next_id = 1;
	bool id_in_use = true;
	while (id_in_use) {
		id_in_use = false;
		String candidate = String::num_int64(next_id);
		for (const SaveSlot &slot : save_slots) {
			if (slot.id == candidate) {
				id_in_use = true;
				next_id++;
				break;
			}
		}
	}

	reset_progress();
	player_name = clean_name;
	SaveSlot slot;
	slot.id = String::num_int64(next_id);
	slot.name = clean_name;
	save_slots.push_back(slot);
	active_save_id = slot.id;
	save_save_slots();
	save_game();
	return true;
}

bool GameData::overwrite_save_slot(const String &name) {
	String clean_name = name.strip_edges();
	for (const SaveSlot &slot : save_slots) {
		if (!same_save_slot_name(slot.name, clean_name)) {
			continue;
		}

		reset_progress();
		player_name = slot.name;
		active_save_id = slot.id;
		save_game();
		save_save_slots();
		return true;
	}
	return false;
}

bool GameData::load_save_slot(const String &id) {
	const SaveSlot *selected = nullptr;
	for (const SaveSlot &slot : save_slots) {
		if (slot.id == id) {
			selected = &slot;
			break;
		}
	}
	if (selected == nullptr) {
		return false;
	}

	String path = String("user://save_slot_") + selected->id + ".json";
	if (!FileAccess::file_exists(path)) {
		return false;
	}

	reset_progress();
	if (!load_game(path)) {
		return false;
	}
	active_save_id = selected->id;
	save_save_slots();
	return true;
}

bool GameData::delete_save_slot(const String &id) {
	auto slot = std::find_if(save_slots.begin(), save_slots.end(), [&id](const SaveSlot &entry) {
		return entry.id == id;
	});
	if (slot == save_slots.end()) {
		return false;
	}

	const String deleted_name = slot->name;
	const String file_name = String("save_slot_") + id + ".json";
	const String save_path = String("user://") + file_name;
	if (FileAccess::file_exists(save_path)) {
		Ref<DirAccess> dir = DirAccess::open("user://");
		if (dir.is_null() || dir->remove(file_name) != OK) {
			return false;
		}
	}

	const bool was_active = active_save_id == id;
	save_slots.erase(slot);
	ranking.erase(std::remove_if(ranking.begin(), ranking.end(), [&deleted_name](const RankEntry &entry) {
		return same_save_slot_name(entry.name, deleted_name);
	}), ranking.end());
	if (last_run.valid && same_save_slot_name(last_run.name, deleted_name)) {
		last_run = RunResult();
	}

	if (was_active) {
		reset_progress();
		active_save_id = "";
		for (auto it = save_slots.rbegin(); it != save_slots.rend(); ++it) {
			if (load_save_slot(it->id)) {
				break;
			}
		}
	}

	save_save_slots();
	save_ranking();
	return true;
}

bool GameData::is_maxed(int id) const {
	return levels[id] >= UPGRADES[id].max;
}

bool GameData::can_buy(int id) const {
	return !is_maxed(id) && cores >= get_cost(id);
}

bool GameData::buy(int id) {
	if (!can_buy(id)) {
		return false;
	}
	cores -= get_cost(id);
	levels[id] += 1;
	save_game();
	return true;
}

void GameData::add_run_result(int score, int earned, float time_s, int kills, int level) {
	cores += earned;
	best_time = std::max(best_time, time_s);
	best_kills = std::max(best_kills, kills);
	best_score = std::max(best_score, score);

	RankEntry e;
	e.name = player_name.strip_edges();
	if (e.name.is_empty()) {
		e.name = U8("Anónimo");
	}
	e.score = score;
	e.kills = kills;
	e.level = level;
	e.time = time_s;

	RankEntry personal_best = e;
	for (const RankEntry &entry : ranking) {
		if (same_save_slot_name(entry.name, e.name) && ranks_before(entry, personal_best)) {
			personal_best = entry;
		}
	}
	ranking.erase(std::remove_if(ranking.begin(), ranking.end(), [&e](const RankEntry &entry) {
		return same_save_slot_name(entry.name, e.name);
	}), ranking.end());

	// El orden coincide con el comparador usado por el merge sort de DeSiGNAR.
	size_t pos = 0;
	while (pos < ranking.size() && !ranks_before(personal_best, ranking[pos])) {
		pos++;
	}
	ranking.insert(ranking.begin() + pos, personal_best);
	// DeSiGNAR: ordena el ranking completo con el algoritmo merge_sort.
	sort_ranking(ranking);
	if (int(ranking.size()) > MAX_RANKING) {
		ranking.resize(MAX_RANKING);
	}

	std::string key = to_utf8_key(e.name);
	// DeSiGNAR: busca o crea el registro historico del jugador por HashMap.
	size_t *stats_index = player_stats_index.search(key);
	if (stats_index == nullptr) {
		PlayerStats stats;
		stats.name = e.name;
		stats.games_played = 1;
		stats.best_score = score;
		stats.total_kills = kills;
		player_stats.push_back(stats);
		player_stats_index.insert(std::move(key), player_stats.size() - 1);
	} else {
		PlayerStats &stats = player_stats[*stats_index];
		stats.games_played++;
		stats.best_score = std::max(stats.best_score, score);
		stats.total_kills += kills;
	}

	last_run.valid = true;
	last_run.name = e.name;
	last_run.score = score;
	last_run.kills = kills;
	last_run.level = level;
	last_run.earned = earned;
	last_run.time = time_s;
	last_run.rank = int(pos) + 1;

	save_game();
	save_ranking();
}

const PlayerStats *GameData::find_player_stats(const String &name) const {
	// DeSiGNAR: consulta el indice HashMap para recuperar estadisticas sin recorrer el vector.
	const size_t *index = player_stats_index.search(to_utf8_key(name.strip_edges()));
	if (index == nullptr || *index >= player_stats.size()) {
		return nullptr;
	}
	return &player_stats[*index];
}

void GameData::save_game() const {
	if (active_save_id.is_empty()) {
		return;
	}
	String path = String("user://save_slot_") + active_save_id + ".json";
	Ref<FileAccess> f = FileAccess::open(path, FileAccess::WRITE);
	if (f.is_null()) {
		return;
	}
	Dictionary lv;
	for (int i = 0; i < M_COUNT; i++) {
		lv[String(UPGRADES[i].id)] = levels[i];
	}
	Dictionary d;
	d["cores"] = cores;
	d["levels"] = lv;
	d["best_time"] = best_time;
	d["best_kills"] = best_kills;
	d["best_score"] = best_score;
	d["last_name"] = player_name;
	Array stats;
	for (const PlayerStats &entry : player_stats) {
		Dictionary item;
		item["name"] = entry.name;
		item["games_played"] = entry.games_played;
		item["best_score"] = entry.best_score;
		item["total_kills"] = entry.total_kills;
		stats.push_back(item);
	}
	d["player_stats"] = stats;
	f->store_string(JSON::stringify(d));
}

bool GameData::load_game(const String &path) {
	if (!FileAccess::file_exists(path)) {
		return false;
	}
	Ref<FileAccess> f = FileAccess::open(path, FileAccess::READ);
	if (f.is_null()) {
		return false;
	}
	Variant data = JSON::parse_string(f->get_as_text());
	if (data.get_type() != Variant::DICTIONARY) {
		return false;
	}
	Dictionary d = data;
	cores = int(d.get("cores", 0));
	best_time = float(d.get("best_time", 0.0));
	best_kills = int(d.get("best_kills", 0));
	best_score = int(d.get("best_score", 0));
	player_name = String(d.get("last_name", ""));
	Variant lvv = d.get("levels", Dictionary());
	if (lvv.get_type() == Variant::DICTIONARY) {
		Dictionary lv = lvv;
		for (int i = 0; i < M_COUNT; i++) {
			int v = int(lv.get(String(UPGRADES[i].id), 0));
			levels[i] = std::clamp(v, 0, UPGRADES[i].max);
		}
	}
	Variant stats_value = d.get("player_stats", Array());
	if (stats_value.get_type() == Variant::ARRAY) {
		Array stats = stats_value;
		for (int i = 0; i < stats.size(); i++) {
			Variant value = stats[i];
			if (value.get_type() != Variant::DICTIONARY) {
				continue;
			}
			Dictionary item = value;
			PlayerStats entry;
			entry.name = String(item.get("name", ""));
			entry.games_played = std::max(0, int(item.get("games_played", 0)));
			entry.best_score = std::max(0, int(item.get("best_score", 0)));
			entry.total_kills = std::max(0, int(item.get("total_kills", 0)));
			if (entry.name.strip_edges().is_empty()) {
				continue;
			}
			const size_t index = player_stats.size();
			player_stats.push_back(entry);
			// DeSiGNAR: reconstruye el HashMap al cargar las estadisticas guardadas.
			player_stats_index.insert(to_utf8_key(entry.name), index);
		}
	}
	return true;
}

void GameData::save_save_slots() const {
	Ref<FileAccess> f = FileAccess::open(SAVE_SLOTS_PATH, FileAccess::WRITE);
	if (f.is_null()) {
		return;
	}
	Dictionary data;
	data["active_id"] = active_save_id;
	Array slots;
	for (const SaveSlot &slot : save_slots) {
		Dictionary item;
		item["id"] = slot.id;
		item["name"] = slot.name;
		slots.push_back(item);
	}
	data["slots"] = slots;
	f->store_string(JSON::stringify(data));
}

void GameData::load_save_slots() {
	save_slots.clear();
	active_save_id = "";
	if (!FileAccess::file_exists(SAVE_SLOTS_PATH)) {
		return;
	}
	Ref<FileAccess> f = FileAccess::open(SAVE_SLOTS_PATH, FileAccess::READ);
	if (f.is_null()) {
		return;
	}
	Variant data = JSON::parse_string(f->get_as_text());
	if (data.get_type() != Variant::DICTIONARY) {
		return;
	}
	Dictionary index = data;
	Variant slots_value = index.get("slots", Array());
	if (slots_value.get_type() == Variant::ARRAY) {
		Array slots = slots_value;
		for (int i = 0; i < slots.size(); i++) {
			Variant value = slots[i];
			if (value.get_type() != Variant::DICTIONARY) {
				continue;
			}
			Dictionary item = value;
			SaveSlot slot;
			slot.id = String(item.get("id", ""));
			slot.name = String(item.get("name", "")).strip_edges();
			if (!slot.id.is_valid_int() || slot.id.to_int() < 1 || slot.name.is_empty()) {
				continue;
			}
			save_slots.push_back(slot);
		}
	}
	active_save_id = String(index.get("active_id", ""));
}

void GameData::save_ranking() const {
	Ref<FileAccess> f = FileAccess::open(RANKING_PATH, FileAccess::WRITE);
	if (f.is_null()) {
		return;
	}
	Array arr;
	for (const RankEntry &e : ranking) {
		Dictionary d;
		d["name"] = e.name;
		d["score"] = e.score;
		d["kills"] = e.kills;
		d["level"] = e.level;
		d["time"] = e.time;
		arr.push_back(d);
	}
	f->store_string(JSON::stringify(arr, "\t"));
}

void GameData::load_ranking() {
	ranking.clear();
	if (!FileAccess::file_exists(RANKING_PATH)) {
		return;
	}
	Ref<FileAccess> f = FileAccess::open(RANKING_PATH, FileAccess::READ);
	if (f.is_null()) {
		return;
	}
	Variant data = JSON::parse_string(f->get_as_text());
	if (data.get_type() != Variant::ARRAY) {
		return;
	}
	Array arr = data;
	for (int i = 0; i < arr.size(); i++) {
		Variant v = arr[i];
		if (v.get_type() != Variant::DICTIONARY) {
			continue;
		}
		Dictionary d = v;
		RankEntry e;
		e.name = String(d.get("name", "?"));
		e.score = int(d.get("score", 0));
		e.kills = int(d.get("kills", 0));
		e.level = int(d.get("level", 1));
		e.time = float(d.get("time", 0.0));
		ranking.push_back(e);
	}
	// DeSiGNAR: ordena nuevamente el ranking cargado desde el archivo.
	sort_ranking(ranking);
	std::vector<RankEntry> unique_ranking;
	for (const RankEntry &entry : ranking) {
		const bool has_player = std::any_of(unique_ranking.begin(), unique_ranking.end(), [&entry](const RankEntry &existing) {
			return same_save_slot_name(existing.name, entry.name);
		});
		if (!has_player) {
			unique_ranking.push_back(entry);
		}
	}
	const bool had_duplicates = unique_ranking.size() != ranking.size();
	ranking.swap(unique_ranking);
	if (int(ranking.size()) > MAX_RANKING) {
		ranking.resize(MAX_RANKING);
	}
	if (had_duplicates) {
		save_ranking();
	}
}

void GameData::setup_input() {
	static bool done = false;
	if (done) {
		return;
	}
	done = true;
	struct Bind {
		const char *action;
		Key keys[2];
	};
	static const Bind binds[] = {
		{ "move_left", { KEY_A, KEY_LEFT } },
		{ "move_right", { KEY_D, KEY_RIGHT } },
		{ "move_up", { KEY_W, KEY_UP } },
		{ "move_down", { KEY_S, KEY_DOWN } },
		{ "dash", { KEY_SPACE, KEY_SHIFT } },
		{ "pause", { KEY_ESCAPE, KEY_P } },
	};
	InputMap *im = InputMap::get_singleton();
	for (const Bind &b : binds) {
		StringName action(b.action);
		if (!im->has_action(action)) {
			im->add_action(action);
		}
		for (Key k : b.keys) {
			Ref<InputEventKey> ev;
			ev.instantiate();
			ev->set_physical_keycode(k);
			im->action_add_event(action, ev);
		}
	}
}

String GameData::format_time(float seconds) {
	int t = int(seconds);
	return vformat("%02d:%02d", t / 60, t % 60);
}

} // namespace cc

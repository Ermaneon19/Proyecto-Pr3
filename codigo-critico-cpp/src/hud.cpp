#include "hud.h"

#include "audio_manager.h"
#include "game.h"
#include "game_data.h"
#include "mesh_util.h"
#include "player.h"
#include "skill_tree_ui.h"
#include "ui_util.h"
#include "util.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/center_container.hpp>
#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/margin_container.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>

using namespace godot;

namespace cc {

// Vineta roja que late cuando la vida esta baja.
static const char *SHADER_VIGNETTE = R"(
shader_type canvas_item;
uniform float intensity = 0.0;
void fragment() {
	float d = length(UV - 0.5);
	COLOR = vec4(0.9, 0.05, 0.05, smoothstep(0.3, 0.8, d) * intensity);
}
)";

static Control *full_rect(Control *c, bool ignore_mouse = true) {
	c->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	if (ignore_mouse) {
		c->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	}
	return c;
}

void Hud::_ready() {
	if (Engine::get_singleton()->is_editor_hint()) {
		set_process(false);
		return;
	}
	set_process_mode(Node::PROCESS_MODE_ALWAYS);

	root = memnew(Control);
	full_rect(root);
	root->set_theme(ui::make_theme());
	add_child(root);

	ColorRect *vg = memnew(ColorRect);
	full_rect(vg);
	vignette = mu::shader_material(SHADER_VIGNETTE);
	vg->set_material(vignette);
	root->add_child(vg);

	build_top();
	build_levelup();
	build_pause();
	build_passive_reward();

	breach_marker = memnew(Polygon2D);
	PackedVector2Array arrow;
	arrow.push_back(Vector2(0, -22));
	arrow.push_back(Vector2(11, 6));
	arrow.push_back(Vector2(4, 4));
	arrow.push_back(Vector2(4, 15));
	arrow.push_back(Vector2(-4, 15));
	arrow.push_back(Vector2(-4, 4));
	arrow.push_back(Vector2(-11, 6));
	breach_marker->set_polygon(arrow);
	breach_marker->set_color(Color(0.72f, 0.35f, 1.0f, 0.95f));
	breach_marker->set_visible(false);
	root->add_child(breach_marker);

	breach_marker_label = ui::label("BRECHA", 14, Color(0.82f, 0.6f, 1.0f), true);
	breach_marker_label->set_visible(false);
	breach_marker_label->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	root->add_child(breach_marker_label);

	build_tutorial();
}

// ---------------------------------------------------------------- HUD en partida
void Hud::build_top() {
	// Barra de experiencia a todo lo ancho con el nivel encima.
	xp_bar = ui::bar(ui::BLUE, Color(0.75f, 0.6f, 0.3f), Vector2(0, 26));
	xp_bar->set_anchors_and_offsets_preset(Control::PRESET_TOP_WIDE);
	xp_bar->set_offset(SIDE_LEFT, 6);
	xp_bar->set_offset(SIDE_RIGHT, -6);
	xp_bar->set_offset(SIDE_TOP, 6);
	xp_bar->set_offset(SIDE_BOTTOM, 32);
	root->add_child(xp_bar);
	lvl_label = ui::label("NIVEL 1", 17, Color(1, 1, 1), true);
	full_rect(lvl_label);
	lvl_label->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
	xp_bar->add_child(lvl_label);

	MarginContainer *margin = memnew(MarginContainer);
	full_rect(margin);
	margin->add_theme_constant_override("margin_left", 14);
	margin->add_theme_constant_override("margin_right", 14);
	margin->add_theme_constant_override("margin_top", 42);
	margin->add_theme_constant_override("margin_bottom", 14);
	root->add_child(margin);

	HBoxContainer *row = memnew(HBoxContainer);
	row->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	margin->add_child(row);

	// --- Izquierda: jugador, vida, escudo, impulso, habilidades ---
	VBoxContainer *left = memnew(VBoxContainer);
	left->set_custom_minimum_size(Vector2(300, 0));
	left->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	left->add_theme_constant_override("separation", 4);
	row->add_child(left);

	name_label = ui::label(GameData::get().player_name.to_upper(), 20, ui::AMBER);
	name_label->set_clip_text(true);
	left->add_child(name_label);

	hp_bar = ui::bar(Color(0.82f, 0.12f, 0.12f), Color(0.3f, 0.05f, 0.05f), Vector2(300, 24));
	hp_bar->set_h_size_flags(Control::SIZE_SHRINK_BEGIN);
	left->add_child(hp_bar);
	hp_label = ui::label("", 15, Color(1, 1, 1), true);
	full_rect(hp_label);
	hp_label->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
	hp_bar->add_child(hp_label);

	shield_bar = ui::bar(ui::CYAN, Color(0.1f, 0.25f, 0.35f), Vector2(300, 9));
	shield_bar->set_h_size_flags(Control::SIZE_SHRINK_BEGIN);
	shield_bar->set_visible(false);
	left->add_child(shield_bar);

	dash_bar = ui::bar(Color(0.95f, 0.9f, 0.5f), Color(0.3f, 0.28f, 0.1f), Vector2(150, 9));
	dash_bar->set_h_size_flags(Control::SIZE_SHRINK_BEGIN);
	dash_bar->set_max(1.0);
	dash_bar->set_step(0.01);
	left->add_child(dash_bar);
	dash_label = ui::label("IMPULSO  [ESPACIO]", 13, ui::MUTED);
	left->add_child(dash_label);
	plasma_grenade_label = ui::label("GRANADAS DE PLASMA  3  [X]", 13, Color(0.55f, 0.88f, 1.0f));
	left->add_child(plasma_grenade_label);

	abilities_label = ui::label("", 15, Color(0.8f, 0.9f, 1.0f));
	left->add_child(abilities_label);
	passives_label = ui::label("PASIVAS: ninguna", 13, ui::MUTED);
	left->add_child(passives_label);

	// --- Centro: cronometro y avisos ---
	VBoxContainer *center = memnew(VBoxContainer);
	center->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	center->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	row->add_child(center);
	timer_label = ui::label("00:00", 42, Color(1, 1, 1), true);
	center->add_child(timer_label);
	toast_label = ui::label("", 26, ui::RED, true);
	toast_label->set_modulate(Color(1, 1, 1, 0));
	center->add_child(toast_label);

	// --- Derecha: puntaje, bajas, nucleos ---
	VBoxContainer *right = memnew(VBoxContainer);
	right->set_custom_minimum_size(Vector2(350, 0));
	right->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	right->add_theme_constant_override("separation", 0);
	row->add_child(right);
	Label *pts = ui::label("PUNTOS", 14, ui::MUTED);
	pts->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_RIGHT);
	right->add_child(pts);
	score_label = ui::label("0", 38, ui::AMBER);
	score_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_RIGHT);
	right->add_child(score_label);
	kills_label = ui::label("BAJAS  0", 19);
	kills_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_RIGHT);
	right->add_child(kills_label);
	cores_label = ui::label("NUCLEOS 0", 15, Color(1.0f, 0.85f, 0.2f));
	cores_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_RIGHT);
	right->add_child(cores_label);

	// Barra de vida pequena que flota bajo el soldado.
	float_hp = ui::bar(Color(0.85f, 0.1f, 0.1f), Color(0, 0, 0), Vector2(56, 8));
	float_hp->set_size(Vector2(56, 8));
	root->add_child(float_hp);
}

void Hud::_process(double p_delta) {
	if (game == nullptr || game->player == nullptr) {
		return;
	}
	float delta = float(p_delta);
	Player *p = game->player;
	pulse_t += delta;

	xp_bar->set_max(game->xp_next);
	xp_bar->set_value(game->xp);
	if (game->level != last_level) {
		last_level = game->level;
		lvl_label->set_text(vformat("NIVEL %d", game->level));
	}

	int seconds = int(game->run_time);
	if (seconds != last_seconds) {
		last_seconds = seconds;
		timer_label->set_text(GameData::format_time(game->run_time));
	}
	int sc = game->score();
	if (sc != last_score) {
		last_score = sc;
		score_label->set_text(String::num_int64(sc));
	}
	if (game->kills != last_kills) {
		last_kills = game->kills;
		kills_label->set_text(vformat("BAJAS  %d", game->kills));
	}
	int cores = int(std::floor(game->run_cores));
	if (cores != last_cores) {
		last_cores = cores;
		cores_label->set_text(vformat("NUCLEOS %d", game->available_cores()));
	}
	if (game->passive_inventory_revision != last_passive_inventory_revision) {
		last_passive_inventory_revision = game->passive_inventory_revision;
		String category_text[PC_COUNT] = { "ATQ", "DEF", "UTL" };
		bool category_has_items[PC_COUNT] = {};
		String inventory_text = vformat("PASIVAS (%d/3)", int(game->get_passive_inventory().size()));
		bool has_items = false;
		for (const PassiveItemStack &stack : game->get_passive_inventory()) {
			const PassiveItemDef *def = game->get_passive_item(stack.item_id);
			if (def == nullptr || stack.stacks <= 0) {
				continue;
			}
			const int category = int(def->category);
			if (category < 0 || category >= PC_COUNT) {
				continue;
			}
			if (!category_has_items[category]) {
				category_text[category] += ": ";
				category_has_items[category] = true;
			} else {
				category_text[category] += ", ";
			}
			category_text[category] += vformat("%s x%d", String::utf8(def->name), stack.stacks);
			has_items = true;
		}
		if (!has_items) {
			inventory_text += ": ninguna";
		} else {
			for (int category = 0; category < PC_COUNT; category++) {
				if (category_has_items[category]) {
					inventory_text += "\n" + category_text[category];
				}
			}
		}
		passives_label->set_text(inventory_text);
	}

	// Vida
	hp_bar->set_max(p->max_hp);
	hp_bar->set_value(p->hp);
	int hp_i = int(std::ceil(p->hp)), max_i = int(p->max_hp);
	if (hp_i != last_hp || max_i != last_max_hp) {
		last_hp = hp_i;
		last_max_hp = max_i;
		hp_label->set_text(vformat("%d / %d", hp_i, max_i));
	}

	// Escudo
	const bool temporary_shield = p->temporary_shield_time > 0.0f;
	bool has_shield = p->shield_max > 0.0f || temporary_shield;
	if (shield_bar->is_visible() != has_shield) {
		shield_bar->set_visible(has_shield);
	}
	if (has_shield) {
		if (temporary_shield) {
			shield_bar->set_max(3.0);
			shield_bar->set_value(p->temporary_shield_time);
		} else {
			shield_bar->set_max(p->shield_max);
			shield_bar->set_value(p->shield);
		}
	}

	// Impulso
	float ready = 1.0f - clampf(p->dash_cd / Player::DASH_COOLDOWN, 0.0f, 1.0f);
	dash_bar->set_value(ready);
	dash_label->set_modulate(ready >= 1.0f ? Color(1, 1, 1, 1) : Color(1, 1, 1, 0.45f));
	if (game->plasma_grenades != last_plasma_grenades) {
		last_plasma_grenades = game->plasma_grenades;
		plasma_grenade_label->set_text(vformat("GRANADAS DE PLASMA  %d  [X]", last_plasma_grenades));
	}
	update_breach_marker();

	refresh_abilities();

	// Barra flotante bajo el jugador
	bool show_float = p->alive && game->camera != nullptr;
	float_hp->set_visible(show_float);
	if (show_float) {
		float_hp->set_max(p->max_hp);
		float_hp->set_value(p->hp);
		Vector2 screen = game->camera->unproject_position(p->get_global_position() + Vector3(0, -0.3f, 0.6f));
		float_hp->set_position(screen - Vector2(28, 0));
	}

	// Vineta de peligro
	float frac = p->max_hp > 0.0f ? p->hp / p->max_hp : 0.0f;
	float vg = 0.0f;
	if (!p->alive) {
		vg = 0.8f;
	} else if (frac < 0.35f) {
		vg = (0.35f - frac) / 0.35f * (0.45f + 0.2f * std::sin(pulse_t * 6.0f));
	}
	if (std::fabs(vg - last_vignette) > 0.005f) {
		last_vignette = vg;
		vignette->set_shader_parameter("intensity", vg);
	}

	// Aviso temporal
	if (toast_time > 0.0f) {
		toast_time -= delta;
		float a = toast_time > 2.5f ? (2.7f - toast_time) / 0.2f : std::min(1.0f, toast_time / 0.5f);
		toast_label->set_modulate(Color(1, 1, 1, clampf(a, 0.0f, 1.0f)));
	}
}

void Hud::update_breach_marker() {
	if (breach_marker == nullptr || breach_marker_label == nullptr) {
		return;
	}
	if (!game->is_breach_marker_active() || game->camera == nullptr) {
		breach_marker->set_visible(false);
		breach_marker_label->set_visible(false);
		return;
	}

	const Vector2 viewport_size = root->get_size();
	if (viewport_size.x <= 0.0f || viewport_size.y <= 0.0f) {
		breach_marker->set_visible(false);
		breach_marker_label->set_visible(false);
		return;
	}

	const Vector2 center = viewport_size * 0.5f;
	const Vector3 target = game->get_breach_position() + Vector3(0, 1.2f, 0);
	const bool behind = game->camera->is_position_behind(target);
	const Vector2 projected = game->camera->unproject_position(target);
	Vector2 direction = projected - center;
	if (behind) {
		direction = -direction;
	}
	if (direction.length_squared() < 0.001f) {
		direction = Vector2(0, -1);
	}

	const float margin_x = 42.0f;
	const float margin_y = 52.0f;
	const bool on_screen = !behind &&
			projected.x >= margin_x && projected.x <= viewport_size.x - margin_x &&
			projected.y >= margin_y && projected.y <= viewport_size.y - margin_y;
	Vector2 marker_position = projected;
	if (!on_screen) {
		float scale = 1000000.0f;
		if (direction.x > 0.001f) {
			scale = std::min(scale, (viewport_size.x - margin_x - center.x) / direction.x);
		} else if (direction.x < -0.001f) {
			scale = std::min(scale, (margin_x - center.x) / direction.x);
		}
		if (direction.y > 0.001f) {
			scale = std::min(scale, (viewport_size.y - margin_y - center.y) / direction.y);
		} else if (direction.y < -0.001f) {
			scale = std::min(scale, (margin_y - center.y) / direction.y);
		}
		marker_position = center + direction * scale;
	}

	breach_marker->set_position(marker_position);
	breach_marker->set_rotation(std::atan2(direction.y, direction.x) + PI * 0.5f);
	breach_marker->set_visible(true);

	Vector2 label_position = marker_position + Vector2(14, 8);
	label_position.x = clampf(label_position.x, 8.0f, std::max(8.0f, viewport_size.x - 80.0f));
	label_position.y = clampf(label_position.y, 8.0f, std::max(8.0f, viewport_size.y - 28.0f));
	breach_marker_label->set_position(label_position);
	breach_marker_label->set_visible(true);
}

void Hud::refresh_abilities() {
	const int *t = game->taken;
	int hash = game->rifle_level();
	static const int shown[] = { U_STRIKE, U_DRONES, U_NOVA, U_CHAIN, U_MISSILE, U_SHIELD };
	for (int id : shown) {
		hash = hash * 31 + t[id];
	}
	for (int level : game->skill_levels) {
		hash = hash * 31 + level;
	}
	if (hash == last_abilities_hash) {
		return;
	}
	last_abilities_hash = hash;
	String s = vformat("Rifle  Nv.%d", game->rifle_level());
	for (int id : shown) {
		if (t[id] > 0) {
			s += String("\n") + String::utf8(Game::UPGRADES[id].title) + vformat("  Nv.%d", t[id]);
		}
	}
	for (int i = 0; i < S_COUNT; i++) {
		if (game->skill_levels[i] > 0) {
			s += String("\n") + String::utf8(Game::SKILLS[i].title) + vformat("  Nv.%d", game->skill_levels[i]);
		}
	}
	abilities_label->set_text(s);
}

void Hud::toast(const String &text) {
	toast_label->set_text(text);
	toast_time = 2.7f;
}

// ---------------------------------------------------------------- subida de nivel
void Hud::build_levelup() {
	levelup_layer = memnew(Control);
	full_rect(levelup_layer, false);
	levelup_layer->set_visible(false);
	root->add_child(levelup_layer);

	skill_canvas = memnew(SkillTreeCanvas);
	skill_canvas->game = game;
	full_rect(skill_canvas, false);
	levelup_layer->add_child(skill_canvas);
}

void Hud::show_levelup() {
	if (skill_canvas != nullptr) {
		skill_canvas->game = game;
	}
	levelup_layer->set_visible(true);
	if (skill_canvas != nullptr) {
		skill_canvas->open_and_refresh();
	}
}

void Hud::hide_levelup() {
	levelup_layer->set_visible(false);
	AudioManager::stop_sfx(this, SFX_LEVEL_UP);
}

// ---------------------------------------------------------------- pausa
void Hud::build_pause() {
	pause_layer = memnew(Control);
	full_rect(pause_layer, false);
	pause_layer->set_visible(false);
	root->add_child(pause_layer);

	ColorRect *dim = memnew(ColorRect);
	dim->set_color(Color(0, 0, 0, 0.65f));
	full_rect(dim, false);
	pause_layer->add_child(dim);

	CenterContainer *center = memnew(CenterContainer);
	full_rect(center, false);
	pause_layer->add_child(center);
	PanelContainer *panel = memnew(PanelContainer);
	panel->set_custom_minimum_size(Vector2(420, 0));
	center->add_child(panel);
	VBoxContainer *v = memnew(VBoxContainer);
	v->add_theme_constant_override("separation", 12);
	panel->add_child(v);

	v->add_child(ui::label("PAUSA", 40, ui::AMBER, true));
	v->add_child(ui::label("WASD: moverse - ESPACIO: impulso - ESC: pausa", 16, ui::MUTED, true));
	Button *resume = ui::button("Continuar");
	resume->set_name("Resume");
	resume->connect("pressed", callable_mp(this, &Hud::on_resume_pressed));
	v->add_child(resume);
	Button *menu = ui::button("Menu Principal");
	menu->connect("pressed", callable_mp(this, &Hud::on_menu_pressed));
	v->add_child(menu);
}

void Hud::show_pause(bool visible) {
	pause_layer->set_visible(visible);
	if (visible) {
		Button *resume = Object::cast_to<Button>(pause_layer->find_child("Resume", true, false));
		if (resume != nullptr) {
			resume->grab_focus();
		}
	}
}

void Hud::build_tutorial() {
	tutorial_layer = memnew(Control);
	full_rect(tutorial_layer, false);
	tutorial_layer->set_visible(false);
	root->add_child(tutorial_layer);

	ColorRect *dim = memnew(ColorRect);
	dim->set_color(Color(0, 0, 0, 0.82f));
	full_rect(dim, false);
	tutorial_layer->add_child(dim);

	CenterContainer *center = memnew(CenterContainer);
	full_rect(center, false);
	tutorial_layer->add_child(center);

	PanelContainer *panel = memnew(PanelContainer);
	panel->set_custom_minimum_size(Vector2(760, 0));
	center->add_child(panel);

	VBoxContainer *content = memnew(VBoxContainer);
	content->add_theme_constant_override("separation", 9);
	panel->add_child(content);

	content->add_child(ui::label("GUIA RAPIDA", 36, ui::AMBER, true));
	content->add_child(ui::label("Sobrevive, consigue mejoras y derrota al jefe.", 17, ui::MUTED, true));

	content->add_child(ui::label("CONTROLES", 19, Color(0.35f, 0.85f, 1.0f), true));
	content->add_child(ui::label(
			"WASD o flechas: moverte. Espacio/Shift: impulso con invulnerabilidad breve (recarga 2,5 s). "
			"X: granada de plasma. El rifle dispara automaticamente al enemigo mas cercano.",
			16, ui::MUTED, false));

	content->add_child(ui::label("COMBATE Y MEJORAS", 19, Color(0.35f, 0.85f, 1.0f), true));
	content->add_child(ui::label(
			"Los enemigos dan XP y algunos sueltan nucleos. Al subir de nivel puedes elegir mejoras "
			"de Armamento, Chasis o Sistemas; cuestan nucleos. Las granadas matan enemigos normales "
			"(solo dejan 25% de XP y ningun nucleo), pero a elites y jefes les quitan la mitad de su "
			"vida actual y los empujan. Empiezas con 3 granadas y ganas otra por cada jefe.",
			16, ui::MUTED, false));

	content->add_child(ui::label("JARRONES", 19, Color(0.35f, 0.85f, 1.0f), true));
	content->add_child(ui::label(
			"Quedate quieto a su lado durante 2 s para abrirlos. Dan curacion y XP, y a veces nucleos. "
			"Hay un 20% de probabilidad de que aparezca un cristal-trampa: no lo toques; puede hacerte "
			"10 de dano, ralentizarte o quitarte hasta 3 nucleos.",
			16, ui::MUTED, false));

	content->add_child(ui::label("BRECHA Y JEFE", 19, Color(0.35f, 0.85f, 1.0f), true));
	content->add_child(ui::label(
			"Al llegar a 1000 puntos se abre una brecha durante 15 s; el indicador te orienta si queda "
			"fuera de pantalla. Vencer al jefe ofrece un objeto pasivo: puedes llevar hasta 3 equipados.",
			16, ui::MUTED, false));

	Button *start = ui::button("Empezar a jugar", 18, Vector2(260, 48));
	start->set_name("TutorialContinue");
	start->connect("pressed", callable_mp(this, &Hud::on_tutorial_continue));
	content->add_child(start);
}

void Hud::show_tutorial() {
	tutorial_layer->set_visible(true);
	Button *start = Object::cast_to<Button>(tutorial_layer->find_child("TutorialContinue", true, false));
	if (start != nullptr) {
		start->grab_focus();
	}
}

void Hud::hide_tutorial() {
	tutorial_layer->set_visible(false);
}

void Hud::build_passive_reward() {
	passive_reward_layer = memnew(Control);
	full_rect(passive_reward_layer, false);
	passive_reward_layer->set_visible(false);
	root->add_child(passive_reward_layer);

	ColorRect *dim = memnew(ColorRect);
	dim->set_color(Color(0, 0, 0, 0.78f));
	full_rect(dim, false);
	passive_reward_layer->add_child(dim);

	CenterContainer *center = memnew(CenterContainer);
	full_rect(center, false);
	passive_reward_layer->add_child(center);
	PanelContainer *panel = memnew(PanelContainer);
	panel->set_custom_minimum_size(Vector2(620, 0));
	center->add_child(panel);
	passive_reward_box = memnew(VBoxContainer);
	passive_reward_box->add_theme_constant_override("separation", 12);
	panel->add_child(passive_reward_box);
}

void Hud::show_passive_reward(int item_id) {
	const PassiveItemDef *def = game->get_passive_item(item_id);
	if (def == nullptr) {
		UtilityFunctions::push_error(vformat("No se encontro el objeto pasivo desbloqueado: %d.", item_id));
		return;
	}
	for (int i = passive_reward_box->get_child_count() - 1; i >= 0; i--) {
		Node *child = passive_reward_box->get_child(i);
		passive_reward_box->remove_child(child);
		child->queue_free();
	}

	static const char *category_names[] = { "ATAQUE", "DEFENSA", "UTILIDAD" };
	static const char *rarity_names[] = { "COMUN", "RARO", "EPICO" };
	passive_reward_box->add_child(ui::label("OBJETO DESBLOQUEADO", 32, ui::AMBER, true));
	passive_reward_box->add_child(ui::label(
			vformat("%s - %s", rarity_names[def->rarity], category_names[def->category]),
			16, ui::MUTED, true));
	passive_reward_box->add_child(ui::label(String::utf8(def->name), 28, def->color, true));
	passive_reward_box->add_child(ui::label(String::utf8(def->description), 19, Color(1, 1, 1), true));

	const std::vector<PassiveItemStack> &inventory = game->get_passive_inventory();
	passive_reward_box->add_child(ui::label(
			vformat("Objetos equipados: %d / 3", int(inventory.size())), 16, ui::MUTED, true));

	const PassiveItemStack *owned = nullptr;
	for (const PassiveItemStack &stack : inventory) {
		if (stack.item_id == item_id) {
			owned = &stack;
			break;
		}
	}
	if (owned != nullptr && owned->stacks >= def->max_stacks) {
		passive_reward_box->add_child(ui::label("Ya alcanzaste el maximo de acumulaciones de este objeto.", 16, ui::RED, true));
	} else if (inventory.size() >= 3 && owned == nullptr) {
		passive_reward_box->add_child(ui::label("Tienes 3 objetos equipados. Al aceptar, elige cual reemplazar.", 17, ui::MUTED, true));
	} else {
		passive_reward_box->add_child(ui::label("La partida esta pausada. Quieres equiparlo?", 18, ui::MUTED, true));
	}

	HBoxContainer *actions = memnew(HBoxContainer);
	actions->set_alignment(BoxContainer::ALIGNMENT_CENTER);
	actions->add_theme_constant_override("separation", 12);
	passive_reward_box->add_child(actions);
	Button *accept = ui::button(owned != nullptr ? "Anadir acumulacion" : "Equipar", 18, Vector2(220, 48));
	accept->connect("pressed", callable_mp(this, &Hud::on_passive_reward_accept));
	actions->add_child(accept);
	Button *decline = ui::button("No equipar", 18, Vector2(180, 48));
	decline->connect("pressed", callable_mp(this, &Hud::on_passive_reward_decline));
	actions->add_child(decline);

	passive_reward_layer->set_visible(true);
	accept->grab_focus();
}

void Hud::show_passive_replacements(int item_id) {
	const PassiveItemDef *reward = game->get_passive_item(item_id);
	if (reward == nullptr) {
		UtilityFunctions::push_error(vformat("No se encontro el objeto pasivo a equipar: %d.", item_id));
		return;
	}
	for (int i = passive_reward_box->get_child_count() - 1; i >= 0; i--) {
		Node *child = passive_reward_box->get_child(i);
		passive_reward_box->remove_child(child);
		child->queue_free();
	}
	passive_reward_box->add_child(ui::label("ELIGE UN OBJETO PARA REEMPLAZAR", 27, ui::AMBER, true));
	passive_reward_box->add_child(ui::label(
			vformat("Nuevo objeto: %s - %s", String::utf8(reward->name), String::utf8(reward->description)),
			17, Color(1, 1, 1), true));

	bool focused = false;
	for (const PassiveItemStack &stack : game->get_passive_inventory()) {
		const PassiveItemDef *def = game->get_passive_item(stack.item_id);
		if (def == nullptr) {
			continue;
		}
		Button *replace = ui::button(
				vformat("Reemplazar %s x%d", String::utf8(def->name), stack.stacks),
				17, Vector2(540, 46));
		replace->connect("pressed",
				callable_mp(this, &Hud::on_passive_replace_pressed).bind(stack.item_id));
		passive_reward_box->add_child(replace);
		if (!focused) {
			replace->grab_focus();
			focused = true;
		}
	}
	Button *decline = ui::button("No equipar y continuar", 17, Vector2(300, 46));
	decline->connect("pressed", callable_mp(this, &Hud::on_passive_reward_decline));
	passive_reward_box->add_child(decline);
}

void Hud::hide_passive_reward() {
	passive_reward_layer->set_visible(false);
}

void Hud::on_resume_pressed() {
	if (game->state == Game::PAUSED) {
		game->toggle_pause();
	}
}

void Hud::on_menu_pressed() {
	game->quit_to_menu();
}

void Hud::on_tutorial_continue() {
	game->dismiss_tutorial();
}

void Hud::on_passive_reward_accept() {
	game->accept_passive_reward();
}

void Hud::on_passive_reward_decline() {
	game->decline_passive_reward();
}

void Hud::on_passive_replace_pressed(int item_id) {
	game->replace_passive_reward(item_id);
}

// ---------------------------------------------------------------- teclado
void Hud::_unhandled_input(const Ref<InputEvent> &event) {
	if (game == nullptr) {
		return;
	}
	if (event->is_action_pressed("pause")) {
		if (game->state == Game::TUTORIAL) {
			game->dismiss_tutorial();
			get_viewport()->set_input_as_handled();
			return;
		}
		if (game->state == Game::PLAYING || game->state == Game::BOSS || game->state == Game::PAUSED) {
			game->toggle_pause();
			get_viewport()->set_input_as_handled();
			return;
		}
	}
	if (game->state == Game::TUTORIAL) {
		if (event->is_action_pressed("ui_accept")) {
			game->dismiss_tutorial();
			get_viewport()->set_input_as_handled();
		}
		return;
	}
	if (game->state == Game::LEVELUP) {
		Ref<InputEventKey> key = event;
		if (key.is_valid() && key->is_pressed() && !key->is_echo()) {
			int index = -1;
			const Key keycode = key->get_physical_keycode();
			if (keycode >= KEY_1 && keycode <= KEY_9) {
				index = keycode - KEY_1;
			} else if (keycode >= KEY_KP_1 && keycode <= KEY_KP_9) {
				index = keycode - KEY_KP_1;
			}
			if (index >= 0 && index < int(game->skill_options.size())) {
				get_viewport()->set_input_as_handled();
				game->choose_skill(index);
				return;
			}
		}
		if (skill_canvas != nullptr && skill_canvas->handle_key_shortcut(event)) {
			get_viewport()->set_input_as_handled();
		}
	}
}

} // namespace cc

#include "hud.h"

#include "audio_manager.h"
#include "game.h"
#include "game_data.h"
#include "menu_art.h"
#include "mesh_util.h"
#include "player.h"
#include "ui_util.h"
#include "util.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/center_container.hpp>
#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/font_variation.hpp>
#include <godot_cpp/classes/grid_container.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/margin_container.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/style_box_flat.hpp>
#include <godot_cpp/classes/system_font.hpp>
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

static int skill_leaf_count(int id) {
	int leaves = 0;
	for (int child = 0; child < S_COUNT; child++) {
		if (Game::SKILLS[child].parent == id) {
			leaves += skill_leaf_count(child);
		}
	}
	return leaves > 0 ? leaves : 1;
}

static void layout_skill_nodes(int id, int depth, float left, float right, const Vector2 &size,
		Vector2 *positions, int *depths) {
	static const float DEPTH_Y[4] = { 56.0f, 198.0f, 344.0f, 420.0f };
	const float y = depth < 4 ? DEPTH_Y[depth] : (56.0f + depth * 140.0f);
	positions[id] = Vector2((left + right) * 0.5f * size.x, y);
	depths[id] = depth;

	const int total_leaves = skill_leaf_count(id);
	float child_left = left;
	for (int child = 0; child < S_COUNT; child++) {
		if (Game::SKILLS[child].parent != id) {
			continue;
		}
		const float span = (right - left) * float(skill_leaf_count(child)) / float(total_leaves);
		layout_skill_nodes(child, depth + 1, child_left, child_left + span, size, positions, depths);
		child_left += span;
	}
}

static Color skill_state_color(const Game *game, int id) {
	if (game->skill_levels[id] > 0) {
		return Color(0.35f, 0.9f, 0.58f);
	}
	if (game->skill_branch_closed(id)) {
		return ui::RED;
	}
	if (game->skill_unlocked(id)) {
		return ui::AMBER;
	}
	return Color(0.56f, 0.62f, 0.7f);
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
namespace {

Ref<StyleBoxFlat> hud_chamfer_box(const Color &bg, const Color &border, int border_width, int cut,
		int pad_l, int pad_t, int pad_r, int pad_b) {
	Ref<StyleBoxFlat> s;
	s.instantiate();
	s->set_bg_color(bg);
	s->set_border_color(border);
	s->set_border_width_all(border_width);
	s->set_corner_radius_all(cut);
	s->set_corner_detail(1);
	s->set_content_margin(SIDE_LEFT, pad_l);
	s->set_content_margin(SIDE_TOP, pad_t);
	s->set_content_margin(SIDE_RIGHT, pad_r);
	s->set_content_margin(SIDE_BOTTOM, pad_b);
	s->set_anti_aliased(true);
	return s;
}

Ref<SystemFont> hud_sys_font(int weight) {
	Ref<SystemFont> f;
	f.instantiate();
	PackedStringArray names;
	names.push_back("Bahnschrift");
	names.push_back("Segoe UI");
	names.push_back("DejaVu Sans");
	names.push_back("sans-serif");
	f->set_font_names(names);
	f->set_font_weight(weight);
	return f;
}

Ref<Font> hud_display_font(float stretch_x, int spacing) {
	Ref<SystemFont> base;
	base.instantiate();
	PackedStringArray names;
	names.push_back("Segoe UI Black");
	names.push_back("Arial Black");
	names.push_back("Bahnschrift");
	names.push_back("DejaVu Sans");
	names.push_back("sans-serif");
	base->set_font_names(names);
	base->set_font_weight(900);

	Ref<FontVariation> var;
	var.instantiate();
	var->set_base_font(base);
	var->set_variation_transform(Transform2D(Vector2(stretch_x, 0.0f), Vector2(0.0f, 1.0f), Vector2()));
	var->set_spacing(TextServer::SPACING_GLYPH, spacing);
	return var;
}

HBoxContainer *legend_dot_item(const Color &dot_col, const String &txt, const Ref<Font> &font) {
	HBoxContainer *h = memnew(HBoxContainer);
	h->add_theme_constant_override("separation", 5);
	PanelContainer *dot = memnew(PanelContainer);
	dot->set_custom_minimum_size(Vector2(10, 10));
	dot->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
	Ref<StyleBoxFlat> ds;
	ds.instantiate();
	ds->set_bg_color(dot_col);
	ds->set_corner_radius_all(5);
	dot->add_theme_stylebox_override("panel", ds);
	h->add_child(dot);

	Label *l = memnew(Label);
	l->set_text(txt);
	l->add_theme_font_override("font", font);
	l->add_theme_font_size_override("font_size", 12);
	l->add_theme_color_override("font_color", dot_col.lightened(0.25f));
	l->add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.85f));
	l->add_theme_constant_override("outline_size", 2);
	h->add_child(l);
	return h;
}

Button *styled_plate_button(const String &text, const Vector2 &min_sz, int font_sz,
		const Color &bg, const Color &border, const Color &hot_bg, const Color &hot_border,
		const Ref<Font> &font) {
	Button *b = memnew(Button);
	b->set_text(text);
	b->set_custom_minimum_size(min_sz);
	b->add_theme_font_override("font", font);
	b->add_theme_font_size_override("font_size", font_sz);

	Ref<StyleBoxFlat> norm = hud_chamfer_box(bg, border, 2, 7, 12, 4, 12, 4);
	norm->set_shadow_color(Color(border.r, border.g, border.b, 0.22f));
	norm->set_shadow_size(6);
	Ref<StyleBoxFlat> hot = hud_chamfer_box(hot_bg, hot_border, 2, 7, 12, 4, 12, 4);
	hot->set_shadow_color(Color(hot_border.r, hot_border.g, hot_border.b, 0.38f));
	hot->set_shadow_size(10);
	Ref<StyleBoxFlat> dis = hud_chamfer_box(Color(0.11f, 0.14f, 0.17f, 0.88f), Color(0.36f, 0.42f, 0.48f, 0.7f), 2, 7, 12, 4, 12, 4);

	b->add_theme_stylebox_override("normal", norm);
	b->add_theme_stylebox_override("hover", hot);
	b->add_theme_stylebox_override("focus", hot);
	b->add_theme_stylebox_override("pressed", hot);
	b->add_theme_stylebox_override("hover_pressed", hot);
	b->add_theme_stylebox_override("disabled", dis);
	b->add_theme_color_override("font_color", Color(0.98f, 0.98f, 0.96f));
	b->add_theme_color_override("font_hover_color", Color(1.0f, 1.0f, 1.0f));
	b->add_theme_color_override("font_focus_color", Color(1.0f, 1.0f, 1.0f));
	b->add_theme_color_override("font_pressed_color", Color(1.0f, 1.0f, 1.0f));
	b->add_theme_color_override("font_disabled_color", Color(0.68f, 0.73f, 0.78f));
	b->add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.75f));
	b->add_theme_constant_override("outline_size", 2);
	return b;
}

} // namespace

void Hud::build_levelup() {
	levelup_layer = memnew(Control);
	full_rect(levelup_layer, false);
	levelup_layer->set_visible(false);
	root->add_child(levelup_layer);

	ColorRect *dim = memnew(ColorRect);
	dim->set_color(Color(0.01f, 0.015f, 0.03f, 0.76f));
	full_rect(dim, false);
	levelup_layer->add_child(dim);

	CenterContainer *center = memnew(CenterContainer);
	full_rect(center, false);
	levelup_layer->add_child(center);

	PanelContainer *panel = memnew(PanelContainer);
	panel->set_custom_minimum_size(Vector2(1256, 702));
	panel->add_theme_stylebox_override("panel",
			hud_chamfer_box(Color(0.03f, 0.045f, 0.095f, 0.96f), Color(0.92f, 0.66f, 0.20f, 0.92f), 2, 16, 14, 8, 14, 8));
	center->add_child(panel);

	levelup_box = memnew(VBoxContainer);
	levelup_box->add_theme_constant_override("separation", 3);
	panel->add_child(levelup_box);

	// Panel flotante de estadisticas del soldado (boton STATS / tecla TAB)
	PanelContainer *stats_card = memnew(PanelContainer);
	stats_card->set_custom_minimum_size(Vector2(330, 0));
	stats_card->set_anchor(SIDE_LEFT, 1.0f);
	stats_card->set_anchor(SIDE_RIGHT, 1.0f);
	stats_card->set_anchor(SIDE_TOP, 0.0f);
	stats_card->set_anchor(SIDE_BOTTOM, 0.0f);
	stats_card->set_offset(SIDE_LEFT, -360.0f);
	stats_card->set_offset(SIDE_RIGHT, -26.0f);
	stats_card->set_offset(SIDE_TOP, 58.0f);
	stats_card->set_offset(SIDE_BOTTOM, 370.0f);
	Ref<StyleBoxFlat> sc_st = hud_chamfer_box(
			Color(0.035f, 0.06f, 0.11f, 0.98f), Color(0.32f, 0.78f, 1.0f, 0.92f), 2, 10, 16, 12, 16, 12);
	sc_st->set_shadow_color(Color(0.0f, 0.0f, 0.0f, 0.55f));
	sc_st->set_shadow_size(14);
	stats_card->add_theme_stylebox_override("panel", sc_st);
	stats_card->set_visible(false);
	levelup_layer->add_child(stats_card);
	levelup_stats_panel = stats_card;

	VBoxContainer *sv = memnew(VBoxContainer);
	sv->add_theme_constant_override("separation", 6);
	stats_card->add_child(sv);

	HBoxContainer *sh = memnew(HBoxContainer);
	sv->add_child(sh);
	Label *st_title = ui::label(U8("ESTAD\xC3\x8D" "STICAS ACTUALES"), 16, Color(0.48f, 0.90f, 1.0f));
	st_title->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	sh->add_child(st_title);
	Button *st_close = styled_plate_button("X", Vector2(28, 26), 13,
			Color(0.18f, 0.08f, 0.10f), Color(0.75f, 0.35f, 0.35f),
			Color(0.36f, 0.12f, 0.14f), Color(1.0f, 0.52f, 0.50f), hud_sys_font(700));
	st_close->connect("pressed", callable_mp(this, &Hud::on_toggle_levelup_stats));
	sh->add_child(st_close);

	levelup_stats_label = ui::label("", 14, Color(0.90f, 0.94f, 0.98f));
	sv->add_child(levelup_stats_label);
}

void Hud::show_levelup() {
	const bool keep_stats_open = levelup_stats_panel != nullptr && levelup_stats_panel->is_visible();
	for (int i = levelup_box->get_child_count() - 1; i >= 0; i--) {
		Node *c = levelup_box->get_child(i);
		levelup_box->remove_child(c);
		c->queue_free();
	}
	if (levelup_hdr_canvas != nullptr) {
		levelup_layer->remove_child(levelup_hdr_canvas);
		levelup_hdr_canvas->queue_free();
		levelup_hdr_canvas = nullptr;
	}
	skill_buttons.assign(S_COUNT, nullptr);
	selected_skill_id = -1;
	levelup_hint_label = nullptr;

	const Ref<Font> font_banner = hud_display_font(1.06f, 2);
	const Ref<SystemFont> font_bold = hud_sys_font(700);
	const Ref<SystemFont> font_med = hud_sys_font(600);
	const Ref<SystemFont> font_reg = hud_sys_font(400);

	// --- 1. Barra superior: [espaciador]  \ SUBISTE DE NIVEL! /  [STATS] [● X NUCLEOS] [CERRAR (Q)] ---
	HBoxContainer *top_bar = memnew(HBoxContainer);
	top_bar->add_theme_constant_override("separation", 8);
	levelup_box->add_child(top_bar);

	Control *left_balance = memnew(Control);
	left_balance->set_custom_minimum_size(Vector2(304, 0));
	left_balance->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	top_bar->add_child(left_balance);

	PanelContainer *banner = memnew(PanelContainer);
	banner->set_custom_minimum_size(Vector2(380, 36));
	banner->add_theme_stylebox_override("panel",
			hud_chamfer_box(Color(0.17f, 0.23f, 0.38f, 0.95f), Color(0.95f, 0.74f, 0.22f, 0.90f), 2, 8, 22, 3, 22, 3));
	Label *banner_lbl = memnew(Label);
	banner_lbl->set_text("SUBISTE DE NIVEL!");
	banner_lbl->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	banner_lbl->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
	banner_lbl->add_theme_font_override("font", font_banner);
	banner_lbl->add_theme_font_size_override("font_size", 22);
	banner_lbl->add_theme_color_override("font_color", Color(1.0f, 0.82f, 0.34f));
	banner_lbl->add_theme_color_override("font_outline_color", Color(0.32f, 0.16f, 0.02f, 0.95f));
	banner_lbl->add_theme_constant_override("outline_size", 4);
	banner->add_child(banner_lbl);
	top_bar->add_child(banner);

	HBoxContainer *right_pills = memnew(HBoxContainer);
	right_pills->set_custom_minimum_size(Vector2(304, 0));
	right_pills->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	right_pills->set_alignment(BoxContainer::ALIGNMENT_END);
	right_pills->add_theme_constant_override("separation", 6);
	top_bar->add_child(right_pills);

	Button *stats_btn = styled_plate_button("STATS", Vector2(74, 32), 13,
			Color(0.14f, 0.19f, 0.28f, 0.94f), Color(0.58f, 0.68f, 0.82f, 0.85f),
			Color(0.24f, 0.32f, 0.46f, 0.98f), Color(0.82f, 0.92f, 1.0f, 1.0f), font_bold);
	stats_btn->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
	stats_btn->connect("pressed", callable_mp(this, &Hud::on_toggle_levelup_stats));
	right_pills->add_child(stats_btn);

	PanelContainer *cores_pill = memnew(PanelContainer);
	cores_pill->set_custom_minimum_size(Vector2(114, 32));
	cores_pill->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
	cores_pill->add_theme_stylebox_override("panel",
			hud_chamfer_box(Color(0.28f, 0.20f, 0.05f, 0.95f), Color(1.0f, 0.76f, 0.22f, 0.95f), 2, 6, 10, 3, 10, 3));
	HBoxContainer *cp_row = memnew(HBoxContainer);
	cp_row->set_alignment(BoxContainer::ALIGNMENT_CENTER);
	cp_row->add_theme_constant_override("separation", 6);
	cores_pill->add_child(cp_row);
	PanelContainer *coin_dot = memnew(PanelContainer);
	coin_dot->set_custom_minimum_size(Vector2(11, 11));
	coin_dot->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
	Ref<StyleBoxFlat> cd_st;
	cd_st.instantiate();
	cd_st->set_bg_color(Color(1.0f, 0.80f, 0.22f));
	cd_st->set_corner_radius_all(6);
	coin_dot->add_theme_stylebox_override("panel", cd_st);
	cp_row->add_child(coin_dot);
	Label *cp_lbl = memnew(Label);
	cp_lbl->set_text(vformat("%d NUCLEOS", game->available_cores()));
	cp_lbl->add_theme_font_override("font", font_bold);
	cp_lbl->add_theme_font_size_override("font_size", 13);
	cp_lbl->add_theme_color_override("font_color", Color(1.0f, 0.92f, 0.68f));
	cp_row->add_child(cp_lbl);
	right_pills->add_child(cores_pill);

	Button *close_q = styled_plate_button("CERRAR (Q)", Vector2(96, 32), 13,
			Color(0.18f, 0.16f, 0.22f, 0.94f), Color(0.62f, 0.58f, 0.68f, 0.85f),
			Color(0.36f, 0.14f, 0.16f, 0.98f), Color(1.0f, 0.55f, 0.52f, 1.0f), font_bold);
	close_q->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
	close_q->connect("pressed", callable_mp(this, &Hud::on_finish_levelup_pressed));
	right_pills->add_child(close_q);

	// --- 2. Subtitulo y leyenda con puntos de color ---
	const String mid_dot = U8("  \xC2\xB7  ");
	Label *sub_lbl = memnew(Label);
	sub_lbl->set_text(vformat("Nivel %d", game->level) + mid_dot +
			U8("Sigue el \xC3\xA1rbol de cada \xC3\xA1rea") + mid_dot +
			vformat("Disponibles: %d nucleos", game->available_cores()));
	sub_lbl->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	sub_lbl->add_theme_font_override("font", font_bold);
	sub_lbl->add_theme_font_size_override("font_size", 13);
	sub_lbl->add_theme_color_override("font_color", Color(0.94f, 0.96f, 1.0f));
	sub_lbl->add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.85f));
	sub_lbl->add_theme_constant_override("outline_size", 2);
	levelup_box->add_child(sub_lbl);

	HBoxContainer *legend_row = memnew(HBoxContainer);
	legend_row->set_alignment(BoxContainer::ALIGNMENT_CENTER);
	legend_row->add_theme_constant_override("separation", 18);
	legend_row->add_child(legend_dot_item(Color(0.32f, 0.95f, 0.56f), "Verde: adquirida", font_med));
	legend_row->add_child(legend_dot_item(Color(1.0f, 0.78f, 0.24f), "Dorado: disponible (muestra costo)", font_med));
	legend_row->add_child(legend_dot_item(Color(0.76f, 0.84f, 0.94f), "Gris: bloqueada", font_med));
	legend_row->add_child(legend_dot_item(Color(0.95f, 0.36f, 0.34f), "Rojo: rama cerrada", font_med));
	levelup_box->add_child(legend_row);

	// Espacio para el tronco dorado horizontal con 3 flechas ▼ hacia cada rama
	Control *trunk_gap = memnew(Control);
	trunk_gap->set_custom_minimum_size(Vector2(0, 12));
	trunk_gap->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	levelup_box->add_child(trunk_gap);

	// --- 3. Tres columnas coloreadas: ARMAMENTO (rojo), CHASIS (ambar), SISTEMAS (azul) ---
	HBoxContainer *trees_row = memnew(HBoxContainer);
	trees_row->set_alignment(BoxContainer::ALIGNMENT_CENTER);
	trees_row->add_theme_constant_override("separation", 12);
	levelup_box->add_child(trees_row);

	struct BranchTheme {
		const char *name;
		int icon;
		Color panel_bg;
		Color panel_border;
		Color badge_bg;
		Color badge_border;
		Color circuit_col;
	};
	static const BranchTheme BRANCHES[3] = {
		{ "ARMAMENTO", MI_CROSSHAIR,
				Color(0.26f, 0.055f, 0.075f, 0.92f), Color(0.92f, 0.26f, 0.25f, 0.95f),
				Color(0.58f, 0.14f, 0.15f, 0.98f), Color(1.0f, 0.74f, 0.70f, 0.95f),
				Color(0.95f, 0.32f, 0.24f, 0.45f) },
		{ "CHASIS", MI_SHIELD,
				Color(0.26f, 0.155f, 0.03f, 0.92f), Color(0.95f, 0.65f, 0.16f, 0.95f),
				Color(0.60f, 0.38f, 0.06f, 0.98f), Color(1.0f, 0.88f, 0.56f, 0.95f),
				Color(0.98f, 0.72f, 0.20f, 0.45f) },
		{ "SISTEMAS", MI_CHIP,
				Color(0.045f, 0.18f, 0.36f, 0.92f), Color(0.25f, 0.72f, 0.98f, 0.95f),
				Color(0.12f, 0.46f, 0.72f, 0.98f), Color(0.70f, 0.93f, 1.0f, 0.95f),
				Color(0.28f, 0.76f, 1.0f, 0.45f) },
	};

	const Vector2 col_wrap_size(400, 484);
	const Vector2 graph_size(400, 470);
	const float panel_top_y = 14.0f;
	std::vector<Control *> cat_badges;

	for (int cat = 0; cat < 3; cat++) {
		const BranchTheme &bt = BRANCHES[cat];

		Control *col_wrap = memnew(Control);
		col_wrap->set_custom_minimum_size(col_wrap_size);
		col_wrap->set_size(col_wrap_size);
		trees_row->add_child(col_wrap);

		PanelContainer *col_panel = memnew(PanelContainer);
		col_panel->set_position(Vector2(0, panel_top_y));
		col_panel->set_custom_minimum_size(graph_size);
		col_panel->set_size(graph_size);
		Ref<StyleBoxFlat> cp_st = hud_chamfer_box(bt.panel_bg, bt.panel_border, 2, 14, 0, 0, 0, 0);
		cp_st->set_shadow_color(Color(bt.panel_border.r, bt.panel_border.g, bt.panel_border.b, 0.18f));
		cp_st->set_shadow_size(8);
		col_panel->add_theme_stylebox_override("panel", cp_st);
		col_wrap->add_child(col_panel);

		// Lienzo de pistas de circuito + flechas ortogonales
		SkillTreeCanvas *tree_canvas = memnew(SkillTreeCanvas);
		tree_canvas->set_position(Vector2(0, panel_top_y));
		tree_canvas->set_size(graph_size);
		tree_canvas->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
		tree_canvas->circuit_color = bt.circuit_col;
		col_wrap->add_child(tree_canvas);

		// Capa interactiva para los medallones y sus etiquetas
		Control *graph = memnew(Control);
		graph->set_position(Vector2(0, panel_top_y));
		graph->set_size(graph_size);
		graph->set_mouse_filter(Control::MOUSE_FILTER_PASS);
		col_wrap->add_child(graph);

		// Placa flotante superior de la categoria (ARMAMENTO / CHASIS / SISTEMAS)
		const Vector2 badge_sz(190, 28);
		PanelContainer *badge = memnew(PanelContainer);
		badge->set_position(Vector2((col_wrap_size.x - badge_sz.x) * 0.5f, 0));
		badge->set_custom_minimum_size(badge_sz);
		badge->set_size(badge_sz);
		Ref<StyleBoxFlat> b_st = hud_chamfer_box(bt.badge_bg, bt.badge_border, 2, 7, 10, 2, 10, 2);
		b_st->set_shadow_color(Color(0, 0, 0, 0.4f));
		b_st->set_shadow_size(5);
		badge->add_theme_stylebox_override("panel", b_st);

		HBoxContainer *bh = memnew(HBoxContainer);
		bh->set_alignment(BoxContainer::ALIGNMENT_CENTER);
		bh->add_theme_constant_override("separation", 8);
		badge->add_child(bh);
		MenuIcon *b_ic = memnew(MenuIcon);
		b_ic->setup(bt.icon, Color(1.0f, 0.96f, 0.88f), 16.0f);
		b_ic->setup_texture(skill_category_icon_texture(cat), Color(1.0f, 0.96f, 0.88f), 16.0f);
		b_ic->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
		bh->add_child(b_ic);
		Label *b_lbl = memnew(Label);
		b_lbl->set_text(bt.name);
		b_lbl->add_theme_font_override("font", font_banner);
		b_lbl->add_theme_font_size_override("font_size", 14);
		b_lbl->add_theme_color_override("font_color", Color(1.0f, 0.98f, 0.95f));
		b_lbl->add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.7f));
		b_lbl->add_theme_constant_override("outline_size", 2);
		bh->add_child(b_lbl);
		col_wrap->add_child(badge);
		cat_badges.push_back(badge);

		int root_id = -1;
		for (int id = 0; id < S_COUNT; id++) {
			if (Game::SKILLS[id].category == SkillCategory(cat) && Game::SKILLS[id].parent < 0) {
				root_id = id;
				break;
			}
		}
		if (root_id < 0) {
			continue;
		}

		Vector2 positions[S_COUNT] = {};
		int depths[S_COUNT] = {};
		layout_skill_nodes(root_id, 0, 0.0f, 1.0f, graph_size, positions, depths);

		tree_canvas->root_center = positions[root_id];
		tree_canvas->root_radius = 29.0f;

		// Prepara los conectores con flechas ▼ desde debajo de la etiqueta del padre hasta el borde superior del hijo
		for (int parent_id = 0; parent_id < S_COUNT; parent_id++) {
			if (Game::SKILLS[parent_id].category != SkillCategory(cat)) {
				continue;
			}
			std::vector<int> children;
			for (int child = 0; child < S_COUNT; child++) {
				if (Game::SKILLS[child].category == SkillCategory(cat) &&
						Game::SKILLS[child].parent == parent_id) {
					children.push_back(child);
				}
			}
			if (children.empty()) {
				continue;
			}

			const float p_rad = depths[parent_id] == 0 ? 29.0f : 23.0f;
			const float c_rad = 23.0f;
			SkillBranchGroup grp;
			grp.parent_bottom = Vector2(positions[parent_id].x,
					positions[parent_id].y + p_rad + (depths[parent_id] == 0 ? 34.0f : 48.0f));
			const bool parent_complete = game->skill_levels[parent_id] >= Game::SKILLS[parent_id].max;
			grp.trunk_color = parent_complete
					? Color(1.0f, 0.86f, 0.42f, 0.95f)
					: Color(0.92f, 0.96f, 1.0f, 0.88f);

			for (int child : children) {
				grp.child_tops.push_back(Vector2(positions[child].x, positions[child].y - c_rad - 3.0f));
				Color cc(0.92f, 0.96f, 1.0f, 0.88f);
				if (game->skill_levels[child] > 0) {
					cc = Color(0.35f, 0.96f, 0.58f, 0.95f);
				} else if (game->skill_branch_closed(child)) {
					cc = Color(0.95f, 0.34f, 0.34f, 0.82f);
				} else if (game->skill_unlocked(child)) {
					cc = Color(1.0f, 0.82f, 0.28f, 0.95f);
				}
				grp.child_colors.push_back(cc);
			}
			tree_canvas->branches.push_back(grp);
		}
		tree_canvas->queue_redraw();

		// Crea cada medallon circular y su etiqueta centrada debajo
		for (int id = 0; id < S_COUNT; id++) {
			const SkillDef &def = Game::SKILLS[id];
			if (def.category != SkillCategory(cat)) {
				continue;
			}
			const int level = game->skill_levels[id];
			const bool complete = level >= def.max;
			const bool unlocked = game->skill_unlocked(id);
			const bool closed = game->skill_branch_closed(id);

			int vstate = SVS_LOCKED;
			Color status_col(0.76f, 0.84f, 0.94f);
			if (level > 0) {
				vstate = (complete || !unlocked) ? SVS_ACQUIRED : SVS_AVAILABLE;
				status_col = complete ? Color(0.36f, 0.98f, 0.60f) : Color(1.0f, 0.84f, 0.28f);
			} else if (closed) {
				vstate = SVS_CLOSED;
				status_col = Color(0.98f, 0.42f, 0.40f);
			} else if (unlocked) {
				vstate = SVS_AVAILABLE;
				status_col = Color(1.0f, 0.84f, 0.28f);
			}

			int option_index = -1;
			for (int option = 0; option < int(game->skill_options.size()); option++) {
				if (game->skill_options[option] == id) {
					option_index = option;
					break;
				}
			}

			const bool is_root = depths[id] == 0;
			const float diameter = is_root ? 58.0f : 46.0f;
			SkillNodeButton *node = memnew(SkillNodeButton);
			node->setup_node(id, vstate, is_root, diameter);
			node->set_position(positions[id] - Vector2(diameter * 0.5f, diameter * 0.5f));
			node->set_tooltip_text(vformat("%s\n%s\nPrecio: %d nucleos\nNivel: %d/%d",
					String::utf8(def.title), String::utf8(def.desc), def.cost, level, def.max));
			node->connect("pressed", callable_mp(this, &Hud::on_skill_node_pressed).bind(id));
			node->connect("focus_entered", callable_mp(this, &Hud::on_skill_node_focused).bind(id));
			graph->add_child(node);
			skill_buttons[id] = node;

			// Titulo + estado debajo del medallon
			String title_txt = String::utf8(def.title);
			if (option_index >= 0 && option_index < 9 && !complete && !closed) {
				title_txt = vformat("%d) %s", option_index + 1, title_txt);
			}
			String status_txt;
			if (complete) {
				status_txt = vformat("[ADQUIRIDA %d/%d]", level, def.max);
			} else if (closed) {
				status_txt = "[CERRADA]";
			} else if (unlocked) {
				status_txt = level > 0
						? vformat("[NV %d/%d | %d N]", level, def.max, def.cost)
						: vformat("[DISP | %d N]", def.cost);
			} else {
				status_txt = "[BLOQUEADA]";
			}

			const float lbl_w = is_root ? 150.0f : 94.0f;
			const float lbl_x = clampf(positions[id].x - lbl_w * 0.5f, 5.0f, graph_size.x - lbl_w - 5.0f);
			VBoxContainer *lbl_box = memnew(VBoxContainer);
			lbl_box->set_position(Vector2(lbl_x, positions[id].y + diameter * 0.5f + 2.0f));
			lbl_box->set_custom_minimum_size(Vector2(lbl_w, 0));
			lbl_box->set_size(Vector2(lbl_w, 44.0f));
			lbl_box->add_theme_constant_override("separation", 0);
			lbl_box->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);

			Label *t_lbl = memnew(Label);
			t_lbl->set_text(title_txt);
			t_lbl->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
			t_lbl->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
			t_lbl->add_theme_font_override("font", font_bold);
			t_lbl->add_theme_font_size_override("font_size", 11);
			t_lbl->add_theme_color_override("font_color", Color(0.97f, 0.98f, 1.0f));
			t_lbl->add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.90f));
			t_lbl->add_theme_constant_override("outline_size", 3);
			t_lbl->add_theme_constant_override("line_spacing", -2);
			t_lbl->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
			lbl_box->add_child(t_lbl);

			Label *s_lbl = memnew(Label);
			s_lbl->set_text(status_txt);
			s_lbl->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
			s_lbl->add_theme_font_override("font", font_bold);
			s_lbl->add_theme_font_size_override("font_size", 10);
			s_lbl->add_theme_color_override("font_color", status_col);
			s_lbl->add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.90f));
			s_lbl->add_theme_constant_override("outline_size", 3);
			s_lbl->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
			lbl_box->add_child(s_lbl);

			graph->add_child(lbl_box);
		}
	}

	// Lienzo superior superpuesto para las barras oblicuas \ SUBISTE DE NIVEL! / y las 3 flechas doradas ▼
	LevelUpHeaderCanvas *hdr_canvas = memnew(LevelUpHeaderCanvas);
	full_rect(hdr_canvas, true);
	hdr_canvas->banner_box = banner;
	hdr_canvas->category_badges = cat_badges;
	levelup_layer->add_child(hdr_canvas);
	// Asegura que el panel flotante STATS quede por encima del lienzo decorativo
	if (levelup_stats_panel != nullptr) {
		levelup_layer->move_child(levelup_stats_panel, levelup_layer->get_child_count() - 1);
	}
	levelup_hdr_canvas = hdr_canvas;

	// --- 4. Botones principales inferiores: COMPRAR (verde) y TERMINAR COMPRAS (naranja) ---
	HBoxContainer *actions = memnew(HBoxContainer);
	actions->set_alignment(BoxContainer::ALIGNMENT_CENTER);
	actions->add_theme_constant_override("separation", 16);
	levelup_box->add_child(actions);

	purchase_skill_button = styled_plate_button("COMPRAR", Vector2(246, 38), 15,
			Color(0.14f, 0.56f, 0.30f, 0.96f), Color(0.76f, 1.0f, 0.84f, 0.95f),
			Color(0.20f, 0.68f, 0.38f, 1.0f), Color(0.90f, 1.0f, 0.94f, 1.0f), font_bold);
	purchase_skill_button->set_disabled(true);
	purchase_skill_button->connect("pressed", callable_mp(this, &Hud::on_purchase_skill_pressed));
	actions->add_child(purchase_skill_button);

	Button *finish = styled_plate_button("TERMINAR COMPRAS", Vector2(246, 38), 15,
			Color(0.76f, 0.38f, 0.08f, 0.96f), Color(1.0f, 0.86f, 0.54f, 0.95f),
			Color(0.88f, 0.47f, 0.12f, 1.0f), Color(1.0f, 0.94f, 0.72f, 1.0f), font_bold);
	finish->connect("pressed", callable_mp(this, &Hud::on_finish_levelup_pressed));
	actions->add_child(finish);

	// --- 5. Barra inferior de atajos ---
	levelup_hint_label = memnew(Label);
	levelup_hint_label->set_text(U8(
			"[ENTER] Aprender   |   [Rat\xC3\xB3n / Flechas] Navegar   |   [1-9] Compra r\xC3\xA1pida   |   [TAB] Stats   |   [P] Requisito   |   [Q] Cerrar"));
	levelup_hint_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	levelup_hint_label->add_theme_font_override("font", font_reg);
	levelup_hint_label->add_theme_font_size_override("font_size", 12);
	levelup_hint_label->add_theme_color_override("font_color", Color(0.86f, 0.90f, 0.95f));
	levelup_hint_label->add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.85f));
	levelup_hint_label->add_theme_constant_override("outline_size", 2);
	levelup_box->add_child(levelup_hint_label);

	refresh_levelup_stats();
	if (levelup_stats_panel != nullptr) {
		levelup_stats_panel->set_visible(keep_stats_open);
	}

	if (!game->skill_options.empty()) {
		selected_skill_id = game->skill_options.front();
	} else {
		selected_skill_id = SK_RIFLE_BASE;
	}
	refresh_skill_selection();

	if (selected_skill_id >= 0 && selected_skill_id < int(skill_buttons.size()) && skill_buttons[selected_skill_id] != nullptr) {
		skill_buttons[selected_skill_id]->grab_focus();
	} else if (!purchase_skill_button->is_disabled()) {
		purchase_skill_button->grab_focus();
	} else {
		finish->grab_focus();
	}
	levelup_layer->set_visible(true);
}

void Hud::refresh_skill_selection() {
	for (int i = 0; i < int(skill_buttons.size()); i++) {
		if (SkillNodeButton *snb = Object::cast_to<SkillNodeButton>(skill_buttons[i])) {
			const bool sel = (i == selected_skill_id);
			if (snb->selected != sel) {
				snb->selected = sel;
				snb->queue_redraw();
			}
		}
	}
	if (purchase_skill_button == nullptr ||
			selected_skill_id < 0 || selected_skill_id >= S_COUNT) {
		return;
	}
	const SkillDef &def = Game::SKILLS[selected_skill_id];
	const int level = game->skill_levels[selected_skill_id];
	const bool closed = game->skill_branch_closed(selected_skill_id);
	const bool unlocked = game->skill_unlocked(selected_skill_id);
	const bool complete = level >= def.max;
	const bool can_buy = unlocked && !closed && !complete && game->available_cores() >= def.cost;
	purchase_skill_button->set_disabled(!can_buy);

	if (complete) {
		purchase_skill_button->set_text("MEJORA COMPLETADA");
	} else if (closed) {
		purchase_skill_button->set_text("RAMA CERRADA");
	} else if (!unlocked) {
		purchase_skill_button->set_text("BLOQUEADA");
	} else if (game->available_cores() < def.cost) {
		purchase_skill_button->set_text(vformat("FALTAN %d NUCLEOS", def.cost - game->available_cores()));
	} else {
		purchase_skill_button->set_text(vformat("COMPRAR (%d NUCLEOS)", def.cost));
	}
}

void Hud::refresh_levelup_stats() {
	if (levelup_stats_label == nullptr || game == nullptr || game->player == nullptr) {
		return;
	}
	const Player *p = game->player;
	const float fire_rate = p->fire_interval > 0.01f ? (1.0f / p->fire_interval) : 0.0f;
	String txt;
	txt += vformat("Vida: %d / %d   (Regen: +%.1f/s)\n", int(std::ceil(p->hp)), int(p->max_hp), p->regen);
	txt += vformat("Escudo max.: %d   (Reduccion: %d%%)\n", int(p->shield_max), int(std::round(p->damage_reduction * 100.0f)));
	txt += vformat("Dano rifle: %.1f   (Cadencia: %.2f/s)\n", p->damage, fire_rate);
	txt += vformat("Proyectiles: %d   (Perforacion: %d)\n", p->projectiles, p->pierce);
	txt += vformat("Prob. critico: %d%%\n", int(std::round(p->crit_chance * 100.0f)));
	txt += vformat("Velocidad: %.2f\n", p->speed);
	txt += vformat("Radio magnetico: %.2f\n", p->magnet_radius);
	txt += vformat("Mult. nucleos: x%.2f\n", p->core_mult);
	txt += vformat("Granadas de plasma: %d", game->plasma_grenades);
	levelup_stats_label->set_text(txt);
}

void Hud::hide_levelup() {
	if (levelup_stats_panel != nullptr) {
		levelup_stats_panel->set_visible(false);
	}
	levelup_layer->set_visible(false);
	AudioManager::stop_sfx(this, SFX_LEVEL_UP);
}

void Hud::on_skill_node_focused(int skill_id) {
	if (skill_id < 0 || skill_id >= S_COUNT) {
		return;
	}
	selected_skill_id = skill_id;
	refresh_skill_selection();
}

void Hud::on_skill_node_pressed(int skill_id) {
	if (skill_id < 0 || skill_id >= S_COUNT || skill_id >= int(skill_buttons.size())) {
		return;
	}
	const bool was_already_selected = (selected_skill_id == skill_id);
	selected_skill_id = skill_id;
	refresh_skill_selection();
	// Si ya estaba seleccionada y se puede comprar, un segundo clic la compra directamente.
	if (was_already_selected && purchase_skill_button != nullptr && !purchase_skill_button->is_disabled()) {
		on_purchase_skill_pressed();
	}
}

void Hud::on_purchase_skill_pressed() {
	for (int i = 0; i < int(game->skill_options.size()); i++) {
		if (game->skill_options[i] == selected_skill_id) {
			game->choose_skill(i);
			return;
		}
	}
}

void Hud::on_finish_levelup_pressed() {
	game->skip_levelup();
}

void Hud::on_toggle_levelup_stats() {
	if (levelup_stats_panel == nullptr) {
		return;
	}
	refresh_levelup_stats();
	levelup_stats_panel->set_visible(!levelup_stats_panel->is_visible());
}

void Hud::on_show_skill_prerequisite() {
	if (selected_skill_id < 0 || selected_skill_id >= S_COUNT) {
		return;
	}
	const SkillDef &def = Game::SKILLS[selected_skill_id];
	if (def.parent < 0) {
		if (levelup_hint_label != nullptr) {
			levelup_hint_label->set_text(vformat("%s es la mejora base de su rama (no tiene requisito previo).", String::utf8(def.title)));
		}
		return;
	}
	const int p_id = def.parent;
	const SkillDef &p_def = Game::SKILLS[p_id];
	if (p_id >= 0 && p_id < int(skill_buttons.size()) && skill_buttons[p_id] != nullptr) {
		if (SkillNodeButton *snb = Object::cast_to<SkillNodeButton>(skill_buttons[p_id])) {
			snb->highlight_flash = 1.0f;
			snb->queue_redraw();
		}
		skill_buttons[p_id]->grab_focus();
	}
	if (levelup_hint_label != nullptr) {
		if (game->skill_branch_closed(selected_skill_id)) {
			levelup_hint_label->set_text(vformat("Rama cerrada: elegiste una afinidad excluyente incompatible con %s.", String::utf8(def.title)));
		} else {
			levelup_hint_label->set_text(vformat("Requisito previo: completar %s (%d/%d).",
					String::utf8(p_def.title), game->skill_levels[p_id], p_def.max));
		}
	}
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

namespace {

PanelContainer *build_tutorial_card(int icon_kind, const String &heading, const String &body,
		const Ref<Font> &font_head, const Ref<Font> &font_body) {
	PanelContainer *card = memnew(PanelContainer);
	card->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	card->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	Ref<StyleBoxFlat> st = hud_chamfer_box(
			Color(0.045f, 0.075f, 0.105f, 0.94f), Color(0.66f, 0.52f, 0.24f, 0.85f), 2, 10, 16, 13, 16, 17);
	st->set_shadow_color(Color(0.0f, 0.0f, 0.0f, 0.35f));
	st->set_shadow_size(6);
	card->add_theme_stylebox_override("panel", st);

	VBoxContainer *cv = memnew(VBoxContainer);
	cv->add_theme_constant_override("separation", 8);
	card->add_child(cv);

	// Cabecera de tarjeta: insignia dorada con icono + titulo cian luminoso + linea divisoria
	HBoxContainer *hdr = memnew(HBoxContainer);
	hdr->add_theme_constant_override("separation", 12);
	cv->add_child(hdr);

	PanelContainer *badge = memnew(PanelContainer);
	badge->set_custom_minimum_size(Vector2(40, 40));
	badge->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
	Ref<StyleBoxFlat> bst = hud_chamfer_box(
			Color(0.16f, 0.12f, 0.05f, 0.96f), Color(0.98f, 0.75f, 0.26f, 0.94f), 2, 6, 7, 7, 7, 7);
	bst->set_shadow_color(Color(1.0f, 0.70f, 0.18f, 0.28f));
	bst->set_shadow_size(6);
	badge->add_theme_stylebox_override("panel", bst);
	MenuIcon *ic = memnew(MenuIcon);
	ic->setup(icon_kind, Color(1.0f, 0.80f, 0.30f), 24.0f);
	badge->add_child(ic);
	hdr->add_child(badge);

	VBoxContainer *title_box = memnew(VBoxContainer);
	title_box->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	title_box->set_alignment(BoxContainer::ALIGNMENT_CENTER);
	title_box->add_theme_constant_override("separation", 4);
	hdr->add_child(title_box);

	Label *hl = memnew(Label);
	hl->set_text(heading);
	hl->add_theme_font_override("font", font_head);
	hl->add_theme_font_size_override("font_size", 17);
	hl->add_theme_color_override("font_color", Color(0.52f, 0.92f, 1.0f));
	hl->add_theme_color_override("font_outline_color", Color(0.02f, 0.12f, 0.20f, 0.95f));
	hl->add_theme_constant_override("outline_size", 3);
	hl->add_theme_color_override("font_shadow_color", Color(0.20f, 0.78f, 1.0f, 0.38f));
	hl->add_theme_constant_override("shadow_offset_x", 0);
	hl->add_theme_constant_override("shadow_offset_y", 0);
	hl->add_theme_constant_override("shadow_outline_size", 10);
	title_box->add_child(hl);

	ColorRect *rule = memnew(ColorRect);
	rule->set_color(Color(0.32f, 0.56f, 0.70f, 0.42f));
	rule->set_custom_minimum_size(Vector2(0, 1));
	title_box->add_child(rule);

	// Texto descriptivo
	Label *bl = memnew(Label);
	bl->set_text(body);
	bl->add_theme_font_override("font", font_body);
	bl->add_theme_font_size_override("font_size", 14);
	bl->add_theme_color_override("font_color", Color(0.89f, 0.92f, 0.96f));
	bl->add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.8f));
	bl->add_theme_constant_override("outline_size", 2);
	bl->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	bl->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	cv->add_child(bl);

	return card;
}

} // namespace

void Hud::build_tutorial() {
	tutorial_layer = memnew(Control);
	full_rect(tutorial_layer, false);
	tutorial_layer->set_visible(false);
	root->add_child(tutorial_layer);

	ColorRect *dim = memnew(ColorRect);
	dim->set_color(Color(0.01f, 0.015f, 0.025f, 0.78f));
	full_rect(dim, false);
	tutorial_layer->add_child(dim);

	const Ref<Font> font_title = hud_display_font(1.12f, 3);
	const Ref<Font> font_card_head = hud_display_font(1.06f, 2);
	const Ref<SystemFont> font_bold = hud_sys_font(600);
	const Ref<SystemFont> font_body = hud_sys_font(400);

	CenterContainer *center = memnew(CenterContainer);
	full_rect(center, false);
	tutorial_layer->add_child(center);

	PanelContainer *panel = memnew(PanelContainer);
	panel->set_custom_minimum_size(Vector2(964, 0));
	panel->add_theme_stylebox_override("panel",
			hud_chamfer_box(Color(0.04f, 0.06f, 0.085f, 0.94f), Color(0.30f, 0.38f, 0.46f, 0.65f), 2, 24, 34, 20, 34, 20));
	center->add_child(panel);

	// Etiqueta de telemetria superior izquierda "[ TUTORIAL_SYS // V.1.0 ]" (sin desplazar el titulo)
	Control *telemetry_holder = memnew(Control);
	telemetry_holder->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	panel->add_child(telemetry_holder);
	Label *sys_tag = memnew(Label);
	sys_tag->set_text("[ TUTORIAL_SYS // V.1.0 ]");
	sys_tag->add_theme_font_override("font", font_bold);
	sys_tag->add_theme_font_size_override("font_size", 12);
	sys_tag->add_theme_color_override("font_color", Color(0.84f, 0.66f, 0.30f, 0.85f));
	sys_tag->set_position(Vector2(-4, -3));
	sys_tag->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	telemetry_holder->add_child(sys_tag);

	VBoxContainer *content = memnew(VBoxContainer);
	content->add_theme_constant_override("separation", 0);
	panel->add_child(content);

	// Titulo "GUIA RAPIDA" centrado entre los chevrones < > y circuitos dibujados por MenuFrame
	Label *title = memnew(Label);
	title->set_text(U8("GU\xC3\x8D" "A R\xC3\x81" "PIDA"));
	title->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	title->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
	title->set_custom_minimum_size(Vector2(0, 46));
	title->add_theme_font_override("font", font_title);
	title->add_theme_font_size_override("font_size", 32);
	title->add_theme_color_override("font_color", Color(1.0f, 0.82f, 0.38f));
	title->add_theme_color_override("font_outline_color", Color(0.42f, 0.22f, 0.04f, 0.95f));
	title->add_theme_constant_override("outline_size", 5);
	title->add_theme_color_override("font_shadow_color", Color(1.0f, 0.58f, 0.10f, 0.50f));
	title->add_theme_constant_override("shadow_offset_x", 0);
	title->add_theme_constant_override("shadow_offset_y", 0);
	title->add_theme_constant_override("shadow_outline_size", 18);
	content->add_child(title);

	Control *gap_line = memnew(Control);
	gap_line->set_custom_minimum_size(Vector2(0, 14));
	content->add_child(gap_line);

	Label *sub = memnew(Label);
	sub->set_text("Sobrevive, consigue mejoras y derrota al jefe.");
	sub->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	sub->add_theme_font_override("font", font_body);
	sub->add_theme_font_size_override("font_size", 16);
	sub->add_theme_color_override("font_color", Color(0.90f, 0.93f, 0.97f));
	sub->add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.85f));
	sub->add_theme_constant_override("outline_size", 2);
	content->add_child(sub);

	Control *gap_grid = memnew(Control);
	gap_grid->set_custom_minimum_size(Vector2(0, 14));
	content->add_child(gap_grid);

	// --- Cuadricula tactica 2x2 ---
	GridContainer *grid = memnew(GridContainer);
	grid->set_columns(2);
	grid->add_theme_constant_override("h_separation", 18);
	grid->add_theme_constant_override("v_separation", 14);
	content->add_child(grid);

	PanelContainer *c_controls = build_tutorial_card(
			MI_WASD,
			"CONTROLES",
			U8("WASD o flechas: moverte. Espacio/Shift: impulso con invulnerabilidad breve (recarga 2,5 s). "
			   "X: granada de plasma. El rifle dispara autom\xC3\xA1ticamente al enemigo m\xC3\xA1s cercano."),
			font_card_head, font_body);
	grid->add_child(c_controls);

	PanelContainer *c_combat = build_tutorial_card(
			MI_RIFLE_SCOPE,
			"COMBATE Y MEJORAS",
			U8("Los enemigos dan XP y algunos sueltan n\xC3\xBA" "cleos. Al subir de nivel puedes elegir mejoras "
			   "de Armamento, Chasis o Sistemas; cuestan n\xC3\xBA" "cleos. Las granadas matan enemigos normales "
			   "(solo dejan 25% de XP y ning\xC3\xBAn n\xC3\xBA" "cleo), pero a \xC3\xA9lites y jefes les quitan la mitad de su "
			   "vida actual y los empujan. Empiezas con 3 granadas y ganas otra por cada jefe."),
			font_card_head, font_body);
	grid->add_child(c_combat);

	PanelContainer *c_jars = build_tutorial_card(
			MI_URN,
			"JARRONES",
			U8("Qu\xC3\xA9" "date quieto a su lado durante 2 s para abrirlos. Dan curaci\xC3\xB3n y XP, y a veces n\xC3\xBA" "cleos. "
			   "Hay un 20% de probabilidad de que aparezca un cristal-trampa: no lo toques; puede hacerte "
			   "10 de da\xC3\xB1o, ralentizarte o quitarte hasta 3 n\xC3\xBA" "cleos."),
			font_card_head, font_body);
	grid->add_child(c_jars);

	PanelContainer *c_breach = build_tutorial_card(
			MI_BREACH,
			"BRECHA Y JEFE",
			"Al llegar a 1000 puntos se abre una brecha durante 15 s; el indicador te orienta si queda "
			"fuera de pantalla. Vencer al jefe ofrece un objeto pasivo: puedes llevar hasta 3 equipados.",
			font_card_head, font_body);
	grid->add_child(c_breach);

	Control *gap_btn = memnew(Control);
	gap_btn->set_custom_minimum_size(Vector2(0, 16));
	content->add_child(gap_btn);

	// --- Boton centrado "Empezar a jugar" con icono de mira/play y doble marco ---
	HBoxContainer *btn_row = memnew(HBoxContainer);
	btn_row->set_alignment(BoxContainer::ALIGNMENT_CENTER);
	content->add_child(btn_row);

	Button *start = memnew(Button);
	start->set_text("Empezar a jugar");
	start->set_text_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	start->set_custom_minimum_size(Vector2(276, 46));
	start->set_name("TutorialContinue");
	start->add_theme_font_override("font", font_bold);
	start->add_theme_font_size_override("font_size", 19);

	const Color bg(0.28f, 0.21f, 0.085f, 0.94f);
	const Color border(0.98f, 0.75f, 0.26f, 0.95f);
	const Color hot_bg(0.42f, 0.31f, 0.11f, 0.98f);
	const Color hot_border(1.0f, 0.85f, 0.42f, 1.0f);
	Ref<StyleBoxFlat> b_norm = hud_chamfer_box(bg, border, 2, 8, 46, 5, 32, 5);
	b_norm->set_shadow_color(Color(1.0f, 0.68f, 0.16f, 0.28f));
	b_norm->set_shadow_size(9);
	Ref<StyleBoxFlat> b_hot = hud_chamfer_box(hot_bg, hot_border, 2, 8, 46, 5, 32, 5);
	b_hot->set_shadow_color(Color(1.0f, 0.75f, 0.22f, 0.44f));
	b_hot->set_shadow_size(13);
	Ref<StyleBoxFlat> b_press = hud_chamfer_box(hot_bg.lightened(0.14f), hot_border, 3, 8, 46, 5, 32, 5);

	start->add_theme_stylebox_override("normal", b_norm);
	start->add_theme_stylebox_override("hover", b_hot);
	start->add_theme_stylebox_override("focus", b_hot);
	start->add_theme_stylebox_override("pressed", b_press);
	start->add_theme_stylebox_override("hover_pressed", b_press);
	start->add_theme_color_override("font_color", Color(1.0f, 0.88f, 0.58f));
	start->add_theme_color_override("font_hover_color", Color(1.0f, 0.96f, 0.84f));
	start->add_theme_color_override("font_focus_color", Color(1.0f, 0.96f, 0.84f));
	start->add_theme_color_override("font_pressed_color", Color(1.0f, 1.0f, 0.95f));
	start->add_theme_color_override("font_outline_color", Color(0.15f, 0.08f, 0.02f, 0.85f));
	start->add_theme_constant_override("outline_size", 2);

	MenuIcon *play_ic = memnew(MenuIcon);
	play_ic->setup(MI_TARGET_PLAY, Color(1.0f, 0.80f, 0.30f), 22.0f);
	play_ic->set_hot_color(Color(1.0f, 0.93f, 0.64f));
	play_ic->set_position(Vector2(18, 12));
	start->add_child(play_ic);

	start->connect("pressed", callable_mp(this, &Hud::on_tutorial_continue));
	btn_row->add_child(start);

	// --- Marco blindado HUD, circuitos y acentos sobre las 4 tarjetas ---
	MenuFrame *frame = memnew(MenuFrame);
	full_rect(frame, true);
	frame->panel = panel;
	frame->cta_box = start;
	frame->sub_cards = { c_controls, c_combat, c_jars, c_breach };
	frame->mode = MF_TUTORIAL;
	tutorial_layer->add_child(frame);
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
	if (game->state == Game::LEVELUP) {
		Ref<InputEventKey> key = event;
		if (key.is_valid() && key->is_pressed() && !key->is_echo()) {
			const Key keycode = key->get_physical_keycode() != KEY_NONE
					? key->get_physical_keycode()
					: key->get_keycode();
			int index = -1;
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
			if (keycode == KEY_TAB) {
				get_viewport()->set_input_as_handled();
				on_toggle_levelup_stats();
				return;
			}
			if (keycode == KEY_P) {
				get_viewport()->set_input_as_handled();
				on_show_skill_prerequisite();
				return;
			}
			if (keycode == KEY_Q || keycode == KEY_ESCAPE) {
				get_viewport()->set_input_as_handled();
				on_finish_levelup_pressed();
				return;
			}
			if (keycode == KEY_ENTER || keycode == KEY_KP_ENTER) {
				Control *focus_owner = root != nullptr && root->get_viewport() != nullptr
						? root->get_viewport()->gui_get_focus_owner()
						: nullptr;
				if (Object::cast_to<SkillNodeButton>(focus_owner) != nullptr) {
					get_viewport()->set_input_as_handled();
					if (purchase_skill_button != nullptr && !purchase_skill_button->is_disabled()) {
						on_purchase_skill_pressed();
					}
					return;
				}
			}
		}
		return;
	}
	if (event->is_action_pressed("pause")) {
		if (game->state == Game::TUTORIAL) {
			game->dismiss_tutorial();
			get_viewport()->set_input_as_handled();
		} else if (game->state == Game::PLAYING || game->state == Game::BOSS || game->state == Game::PAUSED) {
			game->toggle_pause();
			get_viewport()->set_input_as_handled();
		}
		return;
	}
	if (game->state == Game::TUTORIAL) {
		if (event->is_action_pressed("ui_accept")) {
			game->dismiss_tutorial();
			get_viewport()->set_input_as_handled();
		}
		return;
	}
}

} // namespace cc

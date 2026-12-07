#include "hud.h"

#include "game.h"
#include "game_data.h"
#include "mesh_util.h"
#include "player.h"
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
		String inventory_text = "PASIVAS";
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
	bool has_shield = p->shield_max > 0.0f;
	if (shield_bar->is_visible() != has_shield) {
		shield_bar->set_visible(has_shield);
	}
	if (has_shield) {
		shield_bar->set_max(p->shield_max);
		shield_bar->set_value(p->shield);
	}

	// Impulso
	float ready = 1.0f - clampf(p->dash_cd / Player::DASH_COOLDOWN, 0.0f, 1.0f);
	dash_bar->set_value(ready);
	dash_label->set_modulate(ready >= 1.0f ? Color(1, 1, 1, 1) : Color(1, 1, 1, 0.45f));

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

	ColorRect *dim = memnew(ColorRect);
	dim->set_color(Color(0, 0, 0, 0.6f));
	full_rect(dim, false);
	levelup_layer->add_child(dim);

	CenterContainer *center = memnew(CenterContainer);
	full_rect(center, false);
	levelup_layer->add_child(center);
	PanelContainer *panel = memnew(PanelContainer);
	panel->set_custom_minimum_size(Vector2(1200, 0));
	center->add_child(panel);
	levelup_box = memnew(VBoxContainer);
	levelup_box->add_theme_constant_override("separation", 8);
	panel->add_child(levelup_box);
}

void Hud::show_levelup() {
	for (int i = levelup_box->get_child_count() - 1; i >= 0; i--) {
		Node *c = levelup_box->get_child(i);
		levelup_box->remove_child(c);
		c->queue_free();
	}
	std::fill(std::begin(skill_trees), std::end(skill_trees), nullptr);
	skill_tree_items.assign(S_COUNT, nullptr);
	selected_skill_id = -1;
	levelup_box->add_child(ui::label("SUBISTE DE NIVEL!", 34, ui::AMBER, true));
	levelup_box->add_child(ui::label(
			vformat("Nivel %d - sigue el arbol de cada area; disponibles: %d nucleos", game->level, game->available_cores()),
			15, ui::MUTED, true));
	static const char *category_names[] = { "ARMAMENTO", "CHASIS", "SISTEMAS" };
	levelup_box->add_child(ui::label(
			"Verde: adquirida | Dorado: disponible (muestra costo) | Gris: bloqueada | Rojo: rama cerrada",
			16, ui::MUTED, true));

	HBoxContainer *trees_row = memnew(HBoxContainer);
	trees_row->add_theme_constant_override("separation", 10);
	levelup_box->add_child(trees_row);

	const Designar::MTreeNode<int> *category_node = game->get_skill_tree()->get_first_child();
	for (int category_index = 0; category_index < 3 && category_node != nullptr;
			category_index++, category_node = category_node->get_right_sibling()) {
		VBoxContainer *column = memnew(VBoxContainer);
		column->set_custom_minimum_size(Vector2(365, 0));
		column->add_theme_constant_override("separation", 4);
		column->add_child(ui::label(category_names[category_index], 20, ui::CYAN, true));

		Tree *tree = memnew(Tree);
		skill_trees[category_index] = tree;
		tree->set_hide_root(true);
		tree->set_columns(1);
		tree->set_column_expand(0, true);
		tree->set_custom_minimum_size(Vector2(365, 420));
		tree->set_h_size_flags(Control::SIZE_EXPAND_FILL);
		tree->set_v_size_flags(Control::SIZE_EXPAND_FILL);
		tree->add_theme_font_size_override("font_size", 15);
		tree->set_allow_reselect(true);
		tree->connect("item_selected", callable_mp(this, &Hud::on_skill_tree_selected).bind(category_index));
		TreeItem *hidden_root = tree->create_item();
		populate_skill_tree(tree, hidden_root, category_node);
		column->add_child(tree);
		trees_row->add_child(column);
	}

	HBoxContainer *actions = memnew(HBoxContainer);
	actions->set_alignment(BoxContainer::ALIGNMENT_CENTER);
	actions->add_theme_constant_override("separation", 12);
	levelup_box->add_child(actions);
	purchase_skill_button = ui::button("Comprar mejora", 18, Vector2(280, 46));
	purchase_skill_button->set_disabled(true);
	purchase_skill_button->connect("pressed", callable_mp(this, &Hud::on_purchase_skill_pressed));
	actions->add_child(purchase_skill_button);

	Button *finish = ui::button("Terminar compras", 16, Vector2(230, 46));
	finish->connect("pressed", callable_mp(this, &Hud::on_finish_levelup_pressed));
	actions->add_child(finish);

	if (!game->skill_options.empty()) {
		selected_skill_id = game->skill_options.front();
		const SkillCategory category = Game::SKILLS[selected_skill_id].category;
		TreeItem *item = skill_tree_items[selected_skill_id];
		if (item != nullptr && skill_trees[category] != nullptr) {
			skill_trees[category]->set_selected(item, 0);
		}
		refresh_skill_selection();
	}
	if (!purchase_skill_button->is_disabled()) {
		purchase_skill_button->grab_focus();
	} else {
		finish->grab_focus();
	}
	levelup_layer->set_visible(true);
}

void Hud::populate_skill_tree(Tree *tree, TreeItem *parent_item, const Designar::MTreeNode<int> *source) {
	for (const Designar::MTreeNode<int> *child = source->get_first_child(); child != nullptr;
			child = child->get_right_sibling()) {
		const int id = child->get_key();
		if (id < 0 || id >= S_COUNT) {
			continue;
		}
		const SkillDef &def = Game::SKILLS[id];
		const int level = game->skill_levels[id];
		const bool unlocked = game->skill_unlocked(id);
		const bool complete = level >= def.max;
		const bool selectable = unlocked && !complete;
		int option_index = -1;
		for (int i = 0; i < int(game->skill_options.size()); i++) {
			if (game->skill_options[i] == id) {
				option_index = i;
				break;
			}
		}

		String status;
		Color color(0.55f, 0.58f, 0.64f);
		if (complete) {
			status = vformat("[Nv %d/%d]", level, def.max);
			color = Color(0.42f, 0.9f, 0.58f);
		} else if (selectable) {
			status = level > 0
					? vformat("[Nv %d/%d - %d N]", level, def.max, def.cost)
					: vformat("[DISP. - %d N]", def.cost);
			color = level > 0 ? Color(0.42f, 0.9f, 0.58f) : ui::AMBER;
		} else if (game->skill_branch_closed(id)) {
			status = "[RAMA CERRADA]";
			color = ui::RED;
		} else {
			status = "[BLOQUEADA]";
		}

		String key_hint = option_index >= 0 && option_index < 9
				? String::num_int64(option_index + 1) + ") "
				: String();
		TreeItem *item = tree->create_item(parent_item);
		item->set_metadata(0, id);
		item->set_text(0, key_hint + String::utf8(def.title) + " " + status);
		item->set_tooltip_text(0, vformat("Nombre: %s\nEfecto: %s\nPrecio: %d nucleos\nNivel: %d/%d",
				String::utf8(def.title), String::utf8(def.desc), def.cost, level, def.max));
		item->set_custom_color(0, color);
		item->set_selectable(0, selectable);
		item->set_collapsed(false);
		skill_tree_items[id] = item;
		populate_skill_tree(tree, item, child);
	}
}

void Hud::refresh_skill_selection() {
	if (purchase_skill_button == nullptr ||
			selected_skill_id < 0 || selected_skill_id >= S_COUNT) {
		return;
	}
	const SkillDef &def = Game::SKILLS[selected_skill_id];
	const int level = game->skill_levels[selected_skill_id];
	const bool unlocked = game->skill_unlocked(selected_skill_id);
	const bool complete = level >= def.max;
	purchase_skill_button->set_disabled(!unlocked || complete || game->available_cores() < def.cost);
	if (complete) {
		purchase_skill_button->set_text("Mejora completada");
	} else if (game->available_cores() < def.cost) {
		purchase_skill_button->set_text(vformat("Faltan %d nucleos", def.cost - game->available_cores()));
	} else {
		purchase_skill_button->set_text(vformat("Comprar - %d nucleos", def.cost));
	}
}

void Hud::hide_levelup() {
	levelup_layer->set_visible(false);
}

void Hud::on_skill_tree_selected(int category_index) {
	if (category_index < 0 || category_index >= 3 || skill_trees[category_index] == nullptr) {
		return;
	}
	TreeItem *item = skill_trees[category_index]->get_selected();
	if (item != nullptr) {
		selected_skill_id = int(item->get_metadata(0));
		refresh_skill_selection();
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

void Hud::on_resume_pressed() {
	if (game->state == Game::PAUSED) {
		game->toggle_pause();
	}
}

void Hud::on_menu_pressed() {
	game->quit_to_menu();
}

// ---------------------------------------------------------------- teclado
void Hud::_unhandled_input(const Ref<InputEvent> &event) {
	if (game == nullptr) {
		return;
	}
	if (event->is_action_pressed("pause")) {
		if (game->state == Game::PLAYING || game->state == Game::BOSS || game->state == Game::PAUSED) {
			game->toggle_pause();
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
			}
		}
	}
}

} // namespace cc

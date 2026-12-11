#include "skill_tree_ui.h"

#include "game.h"
#include "player.h"
#include "ui_util.h"
#include "util.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <cmath>

using namespace godot;

namespace cc {

namespace {

struct CategoryPalette {
	const char *title;
	const char *icon_path;
	Color card_bg;
	Color card_border;
	Color plaque_bg;
	Color plaque_border;
	Color title_col;
	Color circuit_col;
};

const CategoryPalette PALETTES[3] = {
	{
		"ARMAMENTO",
		"res://icons/cat_armament.png",
		Color(0.145f, 0.045f, 0.055f, 0.94f),
		Color(0.62f, 0.18f, 0.21f, 0.90f),
		Color(0.24f, 0.08f, 0.10f, 0.98f),
		Color(0.84f, 0.28f, 0.30f, 0.95f),
		Color(1.0f, 0.62f, 0.62f),
		Color(0.75f, 0.20f, 0.24f, 0.18f),
	},
	{
		"CHASIS",
		"res://icons/cat_chassis.png",
		Color(0.145f, 0.108f, 0.048f, 0.94f),
		Color(0.64f, 0.48f, 0.19f, 0.90f),
		Color(0.24f, 0.18f, 0.08f, 0.98f),
		Color(0.88f, 0.68f, 0.26f, 0.95f),
		Color(1.0f, 0.84f, 0.48f),
		Color(0.80f, 0.60f, 0.20f, 0.18f),
	},
	{
		"SISTEMAS",
		"res://icons/cat_systems.png",
		Color(0.038f, 0.118f, 0.152f, 0.94f),
		Color(0.18f, 0.54f, 0.66f, 0.90f),
		Color(0.07f, 0.19f, 0.24f, 0.98f),
		Color(0.28f, 0.76f, 0.90f, 0.95f),
		Color(0.56f, 0.92f, 1.0f),
		Color(0.22f, 0.68f, 0.82f, 0.18f),
	},
};

const char *SKILL_ICON_PATHS[S_COUNT] = {
	"res://icons/rifle_calibration.png", // SK_RIFLE_BASE
	"res://icons/heavy_caliber.png", // SK_HEAVY_CALIBER
	"res://icons/burst_fire.png", // SK_BURST_FIRE
	"res://icons/piercing_ammo.png", // SK_PIERCING
	"res://icons/orbital_strike.png", // SK_ORBITAL
	"res://icons/reinforced_frame.png", // SK_FRAME_BASE
	"res://icons/bastion_affinity.png", // SK_TANK_FRAME
	"res://icons/mobility_affinity.png", // SK_MOBILITY_FRAME
	"res://icons/energy_shield.png", // SK_ENERGY_SHIELD
	"res://icons/magnetic_pickup.png", // SK_CORE_BASE
	"res://icons/regeneration_affinity.png", // SK_REGENERATOR
	"res://icons/extractor_affinity.png", // SK_EXTRACTOR
	"res://icons/shockwave_pulse.png", // SK_SHOCKWAVE
	"res://icons/escort_drones.png", // SK_DRONES
	"res://icons/chain_lightning.png", // SK_CHAIN_LIGHTNING
	"res://icons/precision_affinity.png", // SK_PRECISION_AFFINITY
	"res://icons/precision_ammo.png", // SK_PRECISION_AMMO
	"res://icons/reactive_armor.png", // SK_REACTIVE_ARMOR
	"res://icons/absorption_plates.png", // SK_ABSORPTION_PLATES
	"res://icons/missile_network.png", // SK_MISSILE_NETWORK
	"res://icons/missile_payload.png", // SK_MISSILE_PAYLOAD
};

const Color COL_OWNED(0.32f, 0.92f, 0.56f);
const Color COL_AVAIL(0.98f, 0.78f, 0.24f);
const Color COL_LOCKED(0.50f, 0.55f, 0.62f);
const Color COL_CLOSED(0.92f, 0.28f, 0.30f);

void split_two_lines(const Ref<Font> &font, const String &text, int font_size, float max_w,
		String &line1, String &line2) {
	line1 = text;
	line2 = String();
	if (font.is_null() || font->get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x <= max_w) {
		return;
	}
	PackedStringArray words = text.split(" ", false);
	if (words.size() <= 1) {
		return;
	}
	// Busca el corte entre palabras que equilibre mejor las dos lineas.
	int best_split = 1;
	float best_score = 1e9f;
	for (int split = 1; split < words.size(); split++) {
		String a, b;
		for (int i = 0; i < split; i++) {
			if (i > 0) a += " ";
			a += words[i];
		}
		for (int i = split; i < words.size(); i++) {
			if (i > split) b += " ";
			b += words[i];
		}
		const float wa = font->get_string_size(a, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x;
		const float wb = font->get_string_size(b, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x;
		const float worst = std::max(wa, wb);
		if (worst < best_score) {
			best_score = worst;
			best_split = split;
		}
	}
	line1 = String();
	line2 = String();
	for (int i = 0; i < best_split; i++) {
		if (i > 0) line1 += " ";
		line1 += words[i];
	}
	for (int i = best_split; i < words.size(); i++) {
		if (i > best_split) line2 += " ";
		line2 += words[i];
	}
}

} // namespace

void SkillTreeCanvas::_ready() {
	if (Engine::get_singleton()->is_editor_hint()) {
		set_process(false);
		return;
	}
	set_process_mode(Node::PROCESS_MODE_ALWAYS);
	set_focus_mode(Control::FOCUS_ALL);
	set_mouse_filter(Control::MOUSE_FILTER_STOP);
	ensure_icons();
}

void SkillTreeCanvas::_exit_tree() {
	skill_icons.clear();
	for (int i = 0; i < 3; i++) {
		category_icons[i].unref();
	}
	lock_icon.unref();
	icons_loaded = false;
}

void SkillTreeCanvas::_process(double delta) {
	if (!is_visible_in_tree()) {
		return;
	}
	anim_time += float(delta);
	queue_redraw();
}

Ref<Texture2D> SkillTreeCanvas::load_png_icon(const char *res_path) {
	if (res_path == nullptr || res_path[0] == '\0') {
		return Ref<Texture2D>();
	}
	const String path(res_path);
	PackedByteArray bytes = FileAccess::get_file_as_bytes(path);
	if (!bytes.is_empty()) {
		Ref<Image> img;
		img.instantiate();
		if (img->load_png_from_buffer(bytes) == OK && !img->is_empty()) {
			return ImageTexture::create_from_image(img);
		}
	}
	if (ResourceLoader::get_singleton()->exists(path)) {
		return ResourceLoader::get_singleton()->load(path);
	}
	UtilityFunctions::push_warning(String("SkillTreeCanvas: no se pudo cargar icono PNG ") + path);
	return Ref<Texture2D>();
}

void SkillTreeCanvas::ensure_icons() {
	if (icons_loaded) {
		return;
	}
	icons_loaded = true;
	skill_icons.clear();
	for (int id = 0; id < S_COUNT; id++) {
		skill_icons.insert(id, load_png_icon(SKILL_ICON_PATHS[id]));
	}
	for (int c = 0; c < 3; c++) {
		category_icons[c] = load_png_icon(PALETTES[c].icon_path);
	}
	lock_icon = load_png_icon("res://icons/lock.png");
}

int SkillTreeCanvas::count_subtree_leaves(const Designar::MTreeNode<int> *node) {
	if (node == nullptr) {
		return 0;
	}
	const Designar::MTreeNode<int> *child = node->get_first_child();
	if (child == nullptr) {
		return 1;
	}
	int sum = 0;
	for (; child != nullptr; child = child->get_right_sibling()) {
		sum += count_subtree_leaves(child);
	}
	return std::max(1, sum);
}

int SkillTreeCanvas::option_index_for_skill(int skill_id) const {
	if (game == nullptr) {
		return -1;
	}
	for (int i = 0; i < int(game->skill_options.size()); i++) {
		if (game->skill_options[i] == skill_id) {
			return i;
		}
	}
	return -1;
}

void SkillTreeCanvas::layout_subtree(const Designar::MTreeNode<int> *node, int category,
		int parent_skill, int depth, float x_left, float x_right, float card_top) {
	if (node == nullptr) {
		return;
	}
	const int id = node->get_key();
	int next_parent = parent_skill;
	int next_depth = depth;

	if (id >= 0 && id < S_COUNT) {
		static const float TIER_OFFSET_Y[4] = { 62.0f, 198.0f, 336.0f, 412.0f };
		const int clamped_depth = std::clamp(depth, 0, 3);
		VisualNode vn;
		vn.skill_id = id;
		vn.parent_id = parent_skill;
		vn.category = category;
		vn.depth = depth;
		vn.option_index = option_index_for_skill(id);
		vn.center = Vector2(0.5f * (x_left + x_right), card_top + TIER_OFFSET_Y[clamped_depth]);
		vn.radius = (depth == 0) ? 28.0f : 24.0f;
		node_index_by_skill[id] = int(nodes.size());
		nodes.push_back(vn);

		if (parent_skill >= 0) {
			edges.push_back(VisualEdge{ parent_skill, id, category });
		}
		next_parent = id;
		next_depth = depth + 1;
	}

	const Designar::MTreeNode<int> *first = node->get_first_child();
	if (first == nullptr) {
		return;
	}
	int total_leaves = 0;
	for (const auto *ch = first; ch != nullptr; ch = ch->get_right_sibling()) {
		total_leaves += count_subtree_leaves(ch);
	}
	if (total_leaves <= 0) {
		return;
	}

	float cursor = x_left;
	const float span = x_right - x_left;
	for (const auto *ch = first; ch != nullptr; ch = ch->get_right_sibling()) {
		const int w = count_subtree_leaves(ch);
		const float ch_span = span * (float(w) / float(total_leaves));
		layout_subtree(ch, category, next_parent, next_depth, cursor, cursor + ch_span, card_top);
		cursor += ch_span;
	}
}

void SkillTreeCanvas::rebuild_layout() {
	nodes.clear();
	edges.clear();
	std::fill(std::begin(node_index_by_skill), std::end(node_index_by_skill), -1);

	Vector2 sz = get_size();
	if (sz.x < 100.0f || sz.y < 100.0f) {
		sz = Vector2(1280.0f, 720.0f);
	}

	const float fw = std::min(1248.0f, sz.x - 16.0f);
	const float fh = std::min(698.0f, sz.y - 12.0f);
	const float ox = std::floor((sz.x - fw) * 0.5f);
	const float oy = std::floor((sz.y - fh) * 0.5f);
	frame_rect = Rect2(ox, oy, fw, fh);

	// Botones superiores derechos (STATS | X NUCLEOS | CERRAR (Q))
	const float top_y = oy + 12.0f;
	close_btn_rect = Rect2(ox + fw - 122.0f, top_y, 106.0f, 30.0f);
	cores_pill_rect = Rect2(close_btn_rect.position.x - 126.0f, top_y, 118.0f, 30.0f);
	stats_btn_rect = Rect2(cores_pill_rect.position.x - 86.0f, top_y, 78.0f, 30.0f);

	// Tres tarjetas de ramas: Sistemas tiene 4 hojas, por lo que recibe ligeramente mas ancho.
	const float pad_x = 18.0f;
	const float gap = 14.0f;
	const float total_cards_w = fw - pad_x * 2.0f - gap * 2.0f;
	const float w0 = std::floor(total_cards_w * 0.312f);
	const float w1 = std::floor(total_cards_w * 0.312f);
	const float w2 = total_cards_w - w0 - w1;
	const float card_top = oy + 136.0f;
	const float card_h = fh - 232.0f;

	card_rects[0] = Rect2(ox + pad_x, card_top, w0, card_h);
	card_rects[1] = Rect2(card_rects[0].position.x + w0 + gap, card_top, w1, card_h);
	card_rects[2] = Rect2(card_rects[1].position.x + w1 + gap, card_top, w2, card_h);

	for (int c = 0; c < 3; c++) {
		const float pw = 196.0f;
		const float ph = 30.0f;
		plaque_rects[c] = Rect2(
				card_rects[c].position.x + (card_rects[c].size.x - pw) * 0.5f,
				card_top - ph * 0.5f,
				pw,
				ph);
	}

	// Botones inferiores centrados
	const float btn_y = card_top + card_h + 14.0f;
	const float buy_w = 236.0f;
	const float fin_w = 228.0f;
	const float btn_gap = 14.0f;
	const float bx0 = ox + (fw - (buy_w + fin_w + btn_gap)) * 0.5f;
	buy_btn_rect = Rect2(bx0, btn_y, buy_w, 44.0f);
	finish_btn_rect = Rect2(bx0 + buy_w + btn_gap, btn_y, fin_w, 44.0f);

	if (game == nullptr || game->get_skill_tree() == nullptr) {
		return;
	}

	// DeSiGNAR: recorre los tres hijos de categoria del MTreeNode raiz.
	const Designar::MTreeNode<int> *cat_node = game->get_skill_tree()->get_first_child();
	for (int c = 0; c < 3 && cat_node != nullptr; c++, cat_node = cat_node->get_right_sibling()) {
		const float margin_in = 10.0f;
		layout_subtree(
				cat_node,
				c,
				-1,
				0,
				card_rects[c].position.x + margin_in,
				card_rects[c].position.x + card_rects[c].size.x - margin_in,
				card_top);
	}
}

void SkillTreeCanvas::open_and_refresh() {
	ensure_icons();
	show_prereq_hint = false;
	rebuild_layout();

	// Si la seleccion actual ya no es comprable, selecciona la primera mejora disponible.
	bool keep_current = false;
	if (selected_skill_id >= 0 && selected_skill_id < S_COUNT && game != nullptr) {
		const int lv = game->skill_levels[selected_skill_id];
		keep_current = game->skill_unlocked(selected_skill_id) && lv < Game::SKILLS[selected_skill_id].max;
	}
	if (!keep_current && game != nullptr) {
		selected_skill_id = -1;
		// Prioriza una que pueda pagar ahora mismo; si no, la primera desbloqueada.
		for (int id : game->skill_options) {
			if (game->available_cores() >= Game::SKILLS[id].cost) {
				selected_skill_id = id;
				break;
			}
		}
		if (selected_skill_id < 0 && !game->skill_options.empty()) {
			selected_skill_id = game->skill_options.front();
		}
		if (selected_skill_id < 0 && !nodes.empty()) {
			selected_skill_id = nodes.front().skill_id;
		}
	}
	grab_focus();
	queue_redraw();
}

int SkillTreeCanvas::hit_test_node(const Vector2 &pos) const {
	for (const VisualNode &vn : nodes) {
		const float r = vn.radius + 8.0f;
		if (vn.center.distance_squared_to(pos) <= r * r) {
			return vn.skill_id;
		}
		// Tambien permite hacer clic sobre la etiqueta debajo del circulo.
		Rect2 label_box(vn.center.x - 48.0f, vn.center.y + vn.radius, 96.0f, 44.0f);
		if (label_box.has_point(pos)) {
			return vn.skill_id;
		}
	}
	return -1;
}

bool SkillTreeCanvas::try_buy_selected() {
	if (game == nullptr || selected_skill_id < 0 || selected_skill_id >= S_COUNT) {
		return false;
	}
	const int opt = option_index_for_skill(selected_skill_id);
	if (opt < 0) {
		return false;
	}
	const SkillDef &def = Game::SKILLS[selected_skill_id];
	if (game->available_cores() < def.cost) {
		return false;
	}
	game->choose_skill(opt);
	return true;
}

void SkillTreeCanvas::move_selection(int dx, int dy) {
	if (nodes.empty()) {
		return;
	}
	if (selected_skill_id < 0 || node_index_by_skill[selected_skill_id] < 0) {
		selected_skill_id = nodes.front().skill_id;
		queue_redraw();
		return;
	}
	const VisualNode &cur = nodes[node_index_by_skill[selected_skill_id]];
	int best_id = selected_skill_id;
	float best_metric = 1e9f;

	for (const VisualNode &cand : nodes) {
		if (cand.skill_id == cur.skill_id) {
			continue;
		}
		const Vector2 delta = cand.center - cur.center;
		if (dx != 0 && delta.x * float(dx) <= 6.0f) {
			continue;
		}
		if (dy != 0 && delta.y * float(dy) <= 6.0f) {
			continue;
		}
		const float primary = (dx != 0) ? std::fabs(delta.x) : std::fabs(delta.y);
		const float secondary = (dx != 0) ? std::fabs(delta.y) : std::fabs(delta.x);
		const float metric = primary + secondary * 2.1f;
		if (metric < best_metric) {
			best_metric = metric;
			best_id = cand.skill_id;
		}
	}
	selected_skill_id = best_id;
	queue_redraw();
}

void SkillTreeCanvas::_gui_input(const Ref<InputEvent> &event) {
	if (!is_visible_in_tree() || game == nullptr) {
		return;
	}
	rebuild_layout();

	Ref<InputEventMouseMotion> mm = event;
	if (mm.is_valid()) {
		const Vector2 p = mm->get_position();
		hovered_skill_id = hit_test_node(p);
		hover_stats_btn = stats_btn_rect.has_point(p);
		hover_close_btn = close_btn_rect.has_point(p);
		hover_buy_btn = buy_btn_rect.has_point(p);
		hover_finish_btn = finish_btn_rect.has_point(p);
		const bool clickable = hovered_skill_id >= 0 || hover_stats_btn || hover_close_btn || hover_buy_btn || hover_finish_btn;
		set_default_cursor_shape(clickable ? Control::CURSOR_POINTING_HAND : Control::CURSOR_ARROW);
		queue_redraw();
		return;
	}

	Ref<InputEventMouseButton> mb = event;
	if (mb.is_valid() && mb->get_button_index() == MOUSE_BUTTON_LEFT && mb->is_pressed()) {
		const Vector2 p = mb->get_position();
		if (stats_btn_rect.has_point(p)) {
			show_stats_popup = !show_stats_popup;
			accept_event();
			queue_redraw();
			return;
		}
		if (close_btn_rect.has_point(p) || finish_btn_rect.has_point(p)) {
			accept_event();
			game->skip_levelup();
			return;
		}
		if (buy_btn_rect.has_point(p)) {
			accept_event();
			try_buy_selected();
			return;
		}
		const int hit = hit_test_node(p);
		if (hit >= 0) {
			accept_event();
			if (selected_skill_id == hit || mb->is_double_click()) {
				selected_skill_id = hit;
				try_buy_selected();
			} else {
				selected_skill_id = hit;
			}
			queue_redraw();
			return;
		}
		if (show_stats_popup) {
			show_stats_popup = false;
			queue_redraw();
		}
	}
}

bool SkillTreeCanvas::handle_key_shortcut(const Ref<InputEvent> &event) {
	if (!is_visible_in_tree() || game == nullptr) {
		return false;
	}
	Ref<InputEventKey> key = event;
	if (!key.is_valid() || !key->is_pressed() || key->is_echo()) {
		return false;
	}
	const Key kc = key->get_physical_keycode();
	if (kc == KEY_Q || kc == KEY_ESCAPE) {
		game->skip_levelup();
		return true;
	}
	if (kc == KEY_TAB) {
		show_stats_popup = !show_stats_popup;
		queue_redraw();
		return true;
	}
	if (kc == KEY_P) {
		show_prereq_hint = !show_prereq_hint;
		queue_redraw();
		return true;
	}
	if (kc == KEY_ENTER || kc == KEY_KP_ENTER || kc == KEY_SPACE) {
		if (!try_buy_selected()) {
			// Si ya no alcanza el saldo para la seleccionada, Enter en el boton final cierra compras.
			if (selected_skill_id < 0 || game->available_cores() < Game::SKILLS[selected_skill_id].cost) {
				game->skip_levelup();
			}
		}
		return true;
	}
	if (kc == KEY_LEFT || kc == KEY_A) {
		move_selection(-1, 0);
		return true;
	}
	if (kc == KEY_RIGHT || kc == KEY_D) {
		move_selection(1, 0);
		return true;
	}
	if (kc == KEY_UP || kc == KEY_W) {
		move_selection(0, -1);
		return true;
	}
	if (kc == KEY_DOWN || kc == KEY_S) {
		move_selection(0, 1);
		return true;
	}
	return false;
}

void SkillTreeCanvas::draw_chamfer_rect(const Rect2 &r, float cut, const Color &fill,
		const Color &border, float border_w) {
	// Usa cajas rectangulares con esquinas completas (StyleBoxFlat de ui::box),
	// manteniendo el mismo lenguaje visual del menu principal sin recortes diagonales.
	const int bw = border.a > 0.0f ? std::max(1, int(std::lround(border_w))) : 0;
	const int radius = cut >= 10.0f ? 6 : 4;
	draw_style_box(ui::box(fill, border, bw, 0, radius), r);
}

void SkillTreeCanvas::draw_centered_text(const Ref<Font> &font, const String &text,
		float cx, float top_y, float max_w, int font_size, const Color &col) {
	if (font.is_null() || text.is_empty()) {
		return;
	}
	const float ascent = float(font->get_ascent(font_size));
	const Vector2 pos(cx - max_w * 0.5f, top_y + ascent);
	draw_string_outline(font, pos, text, HORIZONTAL_ALIGNMENT_CENTER, max_w, font_size, 3, Color(0, 0, 0, 0.85f));
	draw_string(font, pos, text, HORIZONTAL_ALIGNMENT_CENTER, max_w, font_size, col);
}

void SkillTreeCanvas::draw_arrow_down(const Vector2 &tip, float size, const Color &col) {
	PackedVector2Array tri;
	tri.push_back(tip);
	tri.push_back(Vector2(tip.x - size * 0.72f, tip.y - size));
	tri.push_back(Vector2(tip.x + size * 0.72f, tip.y - size));
	draw_colored_polygon(tri, col);
}

void SkillTreeCanvas::draw_circuit_traces(const Rect2 &card, const Vector2 &hub, const Color &col) {
	const float left_lim = card.position.x + 22.0f;
	const float right_lim = card.position.x + card.size.x - 22.0f;
	for (int side = -1; side <= 1; side += 2) {
		for (int t = 0; t < 3; t++) {
			const float dy = (t - 1) * 14.0f;
			const float bend_x = hub.x + side * (46.0f + t * 18.0f);
			const float end_x = hub.x + side * (112.0f + t * 24.0f);
			const float clamped_end = std::clamp(end_x, left_lim, right_lim);
			const float end_y = hub.y + dy + (t == 0 ? -16.0f : (t == 2 ? 16.0f : 0.0f));
			PackedVector2Array trace;
			trace.push_back(Vector2(hub.x + side * 30.0f, hub.y + dy * 0.45f));
			trace.push_back(Vector2(bend_x, hub.y + dy * 0.45f));
			trace.push_back(Vector2(bend_x + side * 14.0f, end_y));
			trace.push_back(Vector2(clamped_end, end_y));
			draw_polyline(trace, col, 1.5f, true);
			draw_circle(Vector2(clamped_end, end_y), 3.0f, col);
		}
	}
}

void SkillTreeCanvas::draw_edge_group(int parent_skill, int category) {
	if (parent_skill < 0 || node_index_by_skill[parent_skill] < 0 || game == nullptr) {
		return;
	}
	const VisualNode &parent_vn = nodes[node_index_by_skill[parent_skill]];
	std::vector<const VisualNode *> children;
	for (const VisualEdge &e : edges) {
		if (e.from_skill == parent_skill && e.category == category &&
				e.to_skill >= 0 && node_index_by_skill[e.to_skill] >= 0) {
			children.push_back(&nodes[node_index_by_skill[e.to_skill]]);
		}
	}
	if (children.empty()) {
		return;
	}

	const float start_y = parent_vn.center.y + parent_vn.radius + 40.0f;
	const float child_top_y = children.front()->center.y - children.front()->radius - 5.0f;
	const float bus_y = start_y + (child_top_y - start_y) * 0.36f;

	const bool parent_done = game->skill_levels[parent_skill] >= Game::SKILLS[parent_skill].max;
	const Color trunk_col = parent_done ? COL_AVAIL : Color(0.45f, 0.50f, 0.58f, 0.72f);

	if (children.size() == 1 && std::fabs(children[0]->center.x - parent_vn.center.x) < 2.0f) {
		const int cid = children[0]->skill_id;
		Color c_col = trunk_col;
		if (game->skill_levels[cid] > 0) {
			c_col = COL_OWNED;
		} else if (game->skill_branch_closed(cid)) {
			c_col = Color(COL_CLOSED.r, COL_CLOSED.g, COL_CLOSED.b, 0.55f);
		} else if (game->skill_unlocked(cid)) {
			c_col = COL_AVAIL;
		}
		draw_line(Vector2(parent_vn.center.x, start_y), Vector2(children[0]->center.x, child_top_y - 5.0f), c_col, 2.2f, true);
		draw_arrow_down(Vector2(children[0]->center.x, child_top_y), 7.5f, c_col);
		return;
	}

	// Tronco vertical desde el padre hasta la barra horizontal de distribucion.
	draw_line(Vector2(parent_vn.center.x, start_y), Vector2(parent_vn.center.x, bus_y), trunk_col, 2.2f, true);

	for (const VisualNode *ch : children) {
		const int cid = ch->skill_id;
		Color c_col = Color(0.45f, 0.50f, 0.58f, 0.72f);
		if (game->skill_levels[cid] > 0) {
			c_col = COL_OWNED;
		} else if (game->skill_branch_closed(cid)) {
			c_col = Color(COL_CLOSED.r, COL_CLOSED.g, COL_CLOSED.b, 0.55f);
		} else if (game->skill_unlocked(cid)) {
			c_col = COL_AVAIL;
		}
		const float tip_y = ch->center.y - ch->radius - 5.0f;
		PackedVector2Array branch;
		branch.push_back(Vector2(parent_vn.center.x, bus_y));
		branch.push_back(Vector2(ch->center.x, bus_y));
		branch.push_back(Vector2(ch->center.x, tip_y - 5.0f));
		draw_polyline(branch, c_col, 2.1f, true);
		draw_arrow_down(Vector2(ch->center.x, tip_y), 7.5f, c_col);
	}
}

void SkillTreeCanvas::draw_skill_node(const Ref<Font> &font, const VisualNode &vn) {
	if (game == nullptr || vn.skill_id < 0 || vn.skill_id >= S_COUNT) {
		return;
	}
	const int id = vn.skill_id;
	const SkillDef &def = Game::SKILLS[id];
	const int lv = game->skill_levels[id];
	const bool unlocked = game->skill_unlocked(id);
	const bool complete = lv >= def.max;
	const bool closed = !unlocked && game->skill_branch_closed(id);
	const bool available = unlocked && !complete;
	const bool selected = (id == selected_skill_id);
	const bool hovered = (id == hovered_skill_id);

	Color ring_col = COL_LOCKED;
	Color fill_col(0.12f, 0.15f, 0.19f, 0.96f);
	Color icon_tint(0.70f, 0.76f, 0.84f, 0.88f);
	Color status_col = COL_LOCKED;
	String status_text = "[BLOQUEADA]";

	if (complete) {
		ring_col = COL_OWNED;
		fill_col = Color(0.06f, 0.19f, 0.12f, 0.96f);
		icon_tint = Color(0.58f, 1.0f, 0.74f, 1.0f);
		status_col = COL_OWNED;
		status_text = vformat("[NV. %d/%d]", lv, def.max);
	} else if (available) {
		ring_col = COL_AVAIL;
		fill_col = lv > 0 ? Color(0.11f, 0.18f, 0.10f, 0.96f) : Color(0.20f, 0.15f, 0.05f, 0.96f);
		icon_tint = Color(1.0f, 0.88f, 0.44f, 1.0f);
		status_col = lv > 0 ? COL_OWNED : COL_AVAIL;
		status_text = lv > 0
				? vformat("[NV. %d/%d · %d N]", lv, def.max, def.cost)
				: vformat("[DISP. - %d N]", def.cost);
	} else if (closed) {
		ring_col = COL_CLOSED;
		fill_col = Color(0.17f, 0.06f, 0.07f, 0.95f);
		icon_tint = Color(0.92f, 0.42f, 0.44f, 0.78f);
		status_col = COL_CLOSED;
		status_text = "[RAMA CERRADA]";
	}

	const float pulse = 0.5f + 0.5f * std::sin(anim_time * 3.8f);

	// Halo luminoso exterior para nodos disponibles, adquiridos o seleccionados.
	if (available || complete || selected) {
		const Color glow = selected ? Color(1.0f, 0.93f, 0.60f) : ring_col;
		const float boost = available ? (3.0f + 3.0f * pulse) : 2.5f;
		draw_circle(vn.center, vn.radius + boost + 5.0f, Color(glow.r, glow.g, glow.b, 0.08f));
		draw_circle(vn.center, vn.radius + boost + 1.5f, Color(glow.r, glow.g, glow.b, 0.16f));
	}

	// Medallon circular con doble anillo.
	draw_circle(vn.center, vn.radius, fill_col);
	draw_arc(vn.center, vn.radius, 0.0f, TAU, 48, hovered ? ring_col.lightened(0.25f) : ring_col, 2.6f, true);
	draw_arc(vn.center, vn.radius - 4.5f, 0.0f, TAU, 40,
			(lv > 0 && available) ? COL_OWNED : Color(ring_col.r, ring_col.g, ring_col.b, 0.55f), 1.4f, true);

	if (selected) {
		draw_arc(vn.center, vn.radius + 4.5f, 0.0f, TAU, 48, Color(1.0f, 0.96f, 0.78f, 0.92f), 2.0f, true);
	}

	// Icono PNG desde el HashMap de DeSiGNAR.
	if (const Ref<Texture2D> *tex = skill_icons.search(id)) {
		if (tex->is_valid()) {
			const float icon_sz = vn.radius * 1.24f;
			const Rect2 icon_rect(vn.center.x - icon_sz * 0.5f, vn.center.y - icon_sz * 0.5f, icon_sz, icon_sz);
			draw_texture_rect(*tex, icon_rect, false, icon_tint);
		}
	}

	// Insignia de candado en la esquina superior derecha para habilidades bloqueadas o cerradas.
	if (!unlocked && !complete) {
		const Vector2 badge_pos = vn.center + Vector2(vn.radius * 0.68f, -vn.radius * 0.68f);
		draw_circle(badge_pos, 9.0f, Color(0.08f, 0.10f, 0.13f, 0.96f));
		draw_arc(badge_pos, 9.0f, 0.0f, TAU, 24, closed ? COL_CLOSED : COL_LOCKED, 1.4f, true);
		if (lock_icon.is_valid()) {
			draw_texture_rect(lock_icon, Rect2(badge_pos.x - 6.0f, badge_pos.y - 6.0f, 12.0f, 12.0f),
					false, closed ? COL_CLOSED.lightened(0.2f) : Color(0.82f, 0.86f, 0.92f));
		}
	}

	// Titulo (1 o 2 lineas equilibradas) + estado debajo del nodo.
	const String prefix = (vn.option_index >= 0 && vn.option_index < 9)
			? String::num_int64(vn.option_index + 1) + ") "
			: String();
	const String full_title = prefix + String::utf8(def.title);
	const float col_max_w = (vn.category == 2 && vn.depth > 0) ? 102.0f : 118.0f;
	const int title_sz = (vn.depth == 0) ? 13 : 11;

	String l1, l2;
	split_two_lines(font, full_title, title_sz, col_max_w, l1, l2);
	const Color title_col = closed ? Color(0.75f, 0.52f, 0.54f)
			: (unlocked || complete ? Color(0.95f, 0.97f, 1.0f) : Color(0.78f, 0.82f, 0.88f));

	float text_y = vn.center.y + vn.radius + 5.0f;
	draw_centered_text(font, l1, vn.center.x, text_y, col_max_w + 18.0f, title_sz, title_col);
	text_y += float(title_sz) + 2.0f;
	if (!l2.is_empty()) {
		draw_centered_text(font, l2, vn.center.x, text_y, col_max_w + 18.0f, title_sz, title_col);
		text_y += float(title_sz) + 2.0f;
	}
	draw_centered_text(font, status_text, vn.center.x, text_y + 1.0f, col_max_w + 22.0f, 11, status_col);
}

void SkillTreeCanvas::draw_tooltip_card(const Ref<Font> &font, int skill_id) {
	if (font.is_null() || game == nullptr || skill_id < 0 || skill_id >= S_COUNT ||
			node_index_by_skill[skill_id] < 0) {
		return;
	}
	const VisualNode &vn = nodes[node_index_by_skill[skill_id]];
	const SkillDef &def = Game::SKILLS[skill_id];
	const int lv = game->skill_levels[skill_id];
	const bool unlocked = game->skill_unlocked(skill_id);
	const bool closed = game->skill_branch_closed(skill_id);

	String req_line = "Requisito: Ninguno (mejora base)";
	if (def.parent >= 0 && def.parent < S_COUNT) {
		const SkillDef &pdef = Game::SKILLS[def.parent];
		const int plv = game->skill_levels[def.parent];
		req_line = vformat("Requisito: %s (%d/%d)", String::utf8(pdef.title), plv, pdef.max);
	}
	if (closed) {
		req_line = "Estado: Bloqueada permanentemente por elegir otra afinidad";
	}

	const float tw = 318.0f;
	const float th = 108.0f;
	float tx = vn.center.x + vn.radius + 14.0f;
	if (tx + tw > frame_rect.position.x + frame_rect.size.x - 12.0f) {
		tx = vn.center.x - vn.radius - tw - 14.0f;
	}
	float ty = std::clamp(vn.center.y - th * 0.5f,
			frame_rect.position.y + 56.0f,
			frame_rect.position.y + frame_rect.size.y - th - 58.0f);

	const Rect2 box(tx, ty, tw, th);
	draw_chamfer_rect(box, 8.0f, Color(0.03f, 0.045f, 0.065f, 0.97f), PALETTES[vn.category].plaque_border, 1.8f);

	const float lx = tx + 12.0f;
	const float asc14 = float(font->get_ascent(14));
	const float asc12 = float(font->get_ascent(12));
	draw_string(font, Vector2(lx, ty + 10.0f + asc14), String::utf8(def.title),
			HORIZONTAL_ALIGNMENT_LEFT, tw - 24.0f, 14, PALETTES[vn.category].title_col);
	draw_multiline_string(font, Vector2(lx, ty + 32.0f + asc12), String::utf8(def.desc),
			HORIZONTAL_ALIGNMENT_LEFT, tw - 24.0f, 12, 2, Color(0.90f, 0.93f, 0.98f));
	draw_string(font, Vector2(lx, ty + 66.0f + asc12),
			vformat("Costo: %d nucleos   |   Nivel: %d/%d", def.cost, lv, def.max),
			HORIZONTAL_ALIGNMENT_LEFT, tw - 24.0f, 12, unlocked ? COL_AVAIL : ui::MUTED);
	draw_string(font, Vector2(lx, ty + 84.0f + asc12), req_line,
			HORIZONTAL_ALIGNMENT_LEFT, tw - 24.0f, 11, closed ? COL_CLOSED : Color(0.68f, 0.78f, 0.88f));
}

void SkillTreeCanvas::draw_stats_overlay(const Ref<Font> &font) {
	if (font.is_null() || game == nullptr || game->player == nullptr) {
		return;
	}
	const Player *p = game->player;
	const float w = 310.0f;
	const float h = 236.0f;
	const Rect2 r(stats_btn_rect.position.x - 90.0f, stats_btn_rect.position.y + 38.0f, w, h);
	draw_chamfer_rect(r, 9.0f, Color(0.03f, 0.05f, 0.075f, 0.98f), COL_AVAIL, 1.8f);

	draw_centered_text(font, "ESTADISTICAS DEL SOLDADO", r.position.x + w * 0.5f, r.position.y + 10.0f, w - 20.0f, 14, COL_AVAIL);

	const String rows[8] = {
		vformat("Vida: %d / %d  (Regen: %.1f/s)", int(std::ceil(p->hp)), int(p->max_hp), p->regen),
		vformat("Escudo max.: %d  |  Reduccion: %d%%", int(p->shield_max), int(std::lround(p->damage_reduction * 100.0f))),
		vformat("Dano base: %.1f  |  Proyectiles: %d", p->damage, p->projectiles),
		vformat("Cadencia: %.2f disp/s", p->fire_interval > 0.01f ? 1.0f / p->fire_interval : 0.0f),
		vformat("Prob. critico: %d%%  |  Perforacion: %d", int(std::lround(p->crit_chance * 100.0f)), p->pierce + game->taken[U_PIERCE]),
		vformat("Velocidad: %.2f", p->speed),
		vformat("Radio magnetico: %.1f m", p->magnet_radius),
		vformat("Multiplicador de nucleos: x%.2f", p->core_mult),
	};
	const float asc = float(font->get_ascent(12));
	for (int i = 0; i < 8; i++) {
		draw_string(font, Vector2(r.position.x + 14.0f, r.position.y + 38.0f + i * 23.0f + asc),
				rows[i], HORIZONTAL_ALIGNMENT_LEFT, w - 28.0f, 12, Color(0.88f, 0.93f, 0.98f));
	}
}

void SkillTreeCanvas::_draw() {
	ensure_icons();
	rebuild_layout();

	Ref<Font> font = get_theme_default_font();
	if (font.is_null()) {
		return;
	}

	// Fondo oscurecido detras del marco tactico.
	draw_rect(Rect2(Vector2(), get_size()), Color(0.01f, 0.015f, 0.025f, 0.78f), true);

	// Marco principal con el mismo fondo y borde ambar de esquinas completas del Menu Principal.
	draw_style_box(ui::box(ui::PANEL_BG, ui::AMBER, 2, 0, 8), frame_rect);

	const float ox = frame_rect.position.x;
	const float oy = frame_rect.position.y;
	const float fw = frame_rect.size.x;
	const float cx = ox + fw * 0.5f;

	// --- Encabezado superior: "SUBISTE DE NIVEL!" ---
	const Rect2 banner_rect(cx - 196.0f, oy + 6.0f, 392.0f, 44.0f);
	draw_style_box(ui::box(Color(0.09f, 0.11f, 0.15f, 0.98f), ui::AMBER.darkened(0.35f), 2, 0, 4), banner_rect);
	draw_centered_text(font, "SUBISTE DE NIVEL!", cx, oy + 14.0f, 360.0f, 24, ui::AMBER);

	// --- Botones superiores derechos con el mismo estilo de ui::make_theme() ---
	const int cores_now = game != nullptr ? game->available_cores() : 0;
	const int lvl_now = game != nullptr ? game->level : 1;

	draw_style_box(
			ui::box(
					(show_stats_popup || hover_stats_btn) ? Color(0.22f, 0.18f, 0.10f) : Color(0.11f, 0.13f, 0.17f),
					(show_stats_popup || hover_stats_btn) ? ui::AMBER : ui::AMBER.darkened(0.5f),
					2, 0, 4),
			stats_btn_rect);
	draw_centered_text(font, "STATS", stats_btn_rect.position.x + stats_btn_rect.size.x * 0.5f,
			stats_btn_rect.position.y + 7.0f, stats_btn_rect.size.x, 12, Color(0.96f, 0.97f, 1.0f));

	draw_style_box(ui::box(Color(0.11f, 0.13f, 0.17f), ui::AMBER.darkened(0.4f), 2, 0, 4), cores_pill_rect);
	draw_circle(Vector2(cores_pill_rect.position.x + 15.0f, cores_pill_rect.position.y + 15.0f), 6.0f, COL_AVAIL);
	draw_circle(Vector2(cores_pill_rect.position.x + 15.0f, cores_pill_rect.position.y + 15.0f), 3.0f, Color(1.0f, 0.95f, 0.75f));
	draw_centered_text(font, vformat("%d NUCLEOS", cores_now),
			cores_pill_rect.position.x + cores_pill_rect.size.x * 0.5f + 7.0f,
			cores_pill_rect.position.y + 7.0f, cores_pill_rect.size.x - 18.0f, 12, COL_AVAIL);

	draw_style_box(
			ui::box(
					hover_close_btn ? Color(0.22f, 0.18f, 0.10f) : Color(0.11f, 0.13f, 0.17f),
					hover_close_btn ? ui::AMBER : ui::AMBER.darkened(0.5f),
					2, 0, 4),
			close_btn_rect);
	draw_centered_text(font, "CERRAR (Q)", close_btn_rect.position.x + close_btn_rect.size.x * 0.5f,
			close_btn_rect.position.y + 7.0f, close_btn_rect.size.x, 12, Color(0.96f, 0.97f, 1.0f));

	// --- Subtitulo + leyenda con puntos de colores ---
	draw_centered_text(font,
			vformat("Nivel %d  ·  Sigue el arbol de cada area  ·  Disponibles: %d nucleos", lvl_now, cores_now),
			cx, oy + 56.0f, 760.0f, 15, Color(0.93f, 0.96f, 1.0f));

	static const struct {
		Color col;
		const char *label;
	} LEGEND[4] = {
		{ COL_OWNED, "Verde: adquirida" },
		{ COL_AVAIL, "Dorado: disponible (muestra costo)" },
		{ COL_LOCKED, "Gris: bloqueada" },
		{ COL_CLOSED, "Rojo: rama cerrada" },
	};
	const int leg_font = 12;
	float total_leg_w = 0.0f;
	float item_w[4] = {};
	for (int i = 0; i < 4; i++) {
		item_w[i] = 16.0f + font->get_string_size(LEGEND[i].label, HORIZONTAL_ALIGNMENT_LEFT, -1, leg_font).x;
		total_leg_w += item_w[i];
		if (i < 3) total_leg_w += 24.0f;
	}
	float lx = cx - total_leg_w * 0.5f;
	const float ly = oy + 80.0f;
	const float leg_asc = float(font->get_ascent(leg_font));
	for (int i = 0; i < 4; i++) {
		draw_circle(Vector2(lx + 5.0f, ly + 7.0f), 5.0f, LEGEND[i].col);
		draw_string(font, Vector2(lx + 15.0f, ly + leg_asc), LEGEND[i].label,
				HORIZONTAL_ALIGNMENT_LEFT, -1, leg_font, LEGEND[i].col.lightened(0.18f));
		lx += item_w[i] + 24.0f;
	}

	// --- Conectores superiores dorados hacia las 3 placas de categoria ---
	const float top_split_y = oy + 106.0f;
	draw_line(Vector2(cx, oy + 96.0f), Vector2(cx, top_split_y), COL_AVAIL, 2.2f, true);
	for (int c = 0; c < 3; c++) {
		const float px = plaque_rects[c].position.x + plaque_rects[c].size.x * 0.5f;
		const float py = plaque_rects[c].position.y - 2.0f;
		PackedVector2Array top_branch;
		top_branch.push_back(Vector2(cx, top_split_y));
		top_branch.push_back(Vector2(px, top_split_y));
		top_branch.push_back(Vector2(px, py - 5.0f));
		draw_polyline(top_branch, c == 1 ? COL_AVAIL : Color(0.86f, 0.70f, 0.28f, 0.85f), 2.0f, true);
		draw_arrow_down(Vector2(px, py), 7.0f, COL_AVAIL);
	}

	// --- Las 3 tarjetas tematicas + pistas de circuito + placas con icono PNG ---
	for (int c = 0; c < 3; c++) {
		const CategoryPalette &pal = PALETTES[c];
		draw_chamfer_rect(card_rects[c], 10.0f, pal.card_bg, pal.card_border, 1.8f);

		// Busca el nodo raiz de esta tarjeta para centrar las pistas de circuito detras de el.
		for (const VisualNode &vn : nodes) {
			if (vn.category == c && vn.depth == 0) {
				draw_circuit_traces(card_rects[c], vn.center, pal.circuit_col);
				break;
			}
		}

		// Placa superior biselada con icono PNG de la rama
		draw_chamfer_rect(plaque_rects[c], 8.0f, pal.plaque_bg, pal.plaque_border, 1.8f);
		if (category_icons[c].is_valid()) {
			draw_texture_rect(category_icons[c],
					Rect2(plaque_rects[c].position.x + 18.0f, plaque_rects[c].position.y + 6.0f, 18.0f, 18.0f),
					false, pal.title_col);
		}
		draw_centered_text(font, pal.title,
				plaque_rects[c].position.x + plaque_rects[c].size.x * 0.5f + 8.0f,
				plaque_rects[c].position.y + 6.0f,
				plaque_rects[c].size.x - 36.0f, 15, pal.title_col);
	}

	// --- Aristas ortogonales padre -> hijos ---
	for (const VisualNode &vn : nodes) {
		draw_edge_group(vn.skill_id, vn.category);
	}

	// --- Nodos circulares con iconos PNG ---
	for (const VisualNode &vn : nodes) {
		draw_skill_node(font, vn);
	}

	// --- Barra inferior: pastilla de estado/compra + boton dorado TERMINAR COMPRAS ---
	String buy_label = "Selecciona una mejora";
	bool can_buy = false;
	if (game != nullptr && selected_skill_id >= 0 && selected_skill_id < S_COUNT) {
		const SkillDef &sdef = Game::SKILLS[selected_skill_id];
		const int slv = game->skill_levels[selected_skill_id];
		const bool sunlocked = game->skill_unlocked(selected_skill_id);
		if (slv >= sdef.max) {
			buy_label = "Mejora completada";
		} else if (game->skill_branch_closed(selected_skill_id)) {
			buy_label = "Rama cerrada";
		} else if (!sunlocked) {
			buy_label = "Mejora bloqueada";
		} else if (cores_now < sdef.cost) {
			buy_label = vformat("Faltan %d nucleos", sdef.cost - cores_now);
		} else {
			buy_label = vformat("COMPRAR (%d NUCLEOS)", sdef.cost);
			can_buy = true;
		}
	}

	const Color buy_bg = can_buy
			? (hover_buy_btn ? Color(0.22f, 0.18f, 0.10f) : Color(0.11f, 0.13f, 0.17f))
			: Color(0.08f, 0.08f, 0.09f);
	const Color buy_border = can_buy
			? (hover_buy_btn ? ui::AMBER : COL_OWNED)
			: Color(0.25f, 0.25f, 0.25f);
	draw_style_box(ui::box(buy_bg, buy_border, 2, 0, 4), buy_btn_rect);
	draw_centered_text(font, buy_label,
			buy_btn_rect.position.x + buy_btn_rect.size.x * 0.5f,
			buy_btn_rect.position.y + 12.0f,
			buy_btn_rect.size.x - 16.0f, 15,
			can_buy ? Color(0.96f, 0.97f, 1.0f) : Color(0.68f, 0.71f, 0.76f));

	// Boton Terminar Compras con las mismas esquinas y estilo de boton del Menu Principal
	draw_style_box(
			ui::box(
					hover_finish_btn ? Color(0.26f, 0.20f, 0.10f) : Color(0.14f, 0.15f, 0.19f),
					hover_finish_btn ? ui::AMBER : ui::AMBER.darkened(0.25f),
					2, 0, 4),
			finish_btn_rect);
	draw_centered_text(font, "Terminar compras",
			finish_btn_rect.position.x + finish_btn_rect.size.x * 0.5f,
			finish_btn_rect.position.y + 12.0f,
			finish_btn_rect.size.x - 16.0f, 16,
			hover_finish_btn ? Color(1.0f, 0.92f, 0.74f) : Color(0.96f, 0.97f, 1.0f));

	// --- Barra inferior de atajos ---
	draw_centered_text(font,
			"[ENTER] Aprender    |    [Raton / Flechas] Navegar    |    [1-9] Compra rapida    |    [TAB] Stats    |    [P] Requisito    |    [Q] Cerrar",
			cx, oy + frame_rect.size.y - 24.0f, fw - 40.0f, 12, Color(0.66f, 0.73f, 0.80f));

	// --- Overlays flotantes (Tooltip al pasar el raton / P, y panel STATS) ---
	const int inspect_id = hovered_skill_id >= 0 ? hovered_skill_id : (show_prereq_hint ? selected_skill_id : -1);
	if (inspect_id >= 0) {
		draw_tooltip_card(font, inspect_id);
	}
	if (show_stats_popup) {
		draw_stats_overlay(font);
	}
}

} // namespace cc

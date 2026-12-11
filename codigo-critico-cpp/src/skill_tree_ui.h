// Lienzo visual interactivo para el arbol de mejoras al subir de nivel.
//
// Recorre directamente el Designar::MTreeNode<int> de Game::get_skill_tree() para
// calcular el trazado jerarquico (posicion 2D por peso de hojas del subarbol y
// conectores ortogonales padre -> hijo) y renderiza las tres tarjetas tematicas
// (Armamento, Chasis, Sistemas) con iconos PNG cargados en un Designar::HashMap.
#pragma once

#include <map.hpp>
#include <mtreenode.hpp>

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/classes/texture2d.hpp>

#include <vector>

namespace cc {

class Game;

class SkillTreeCanvas : public godot::Control {
	GDCLASS(SkillTreeCanvas, godot::Control)

public:
	Game *game = nullptr;

	SkillTreeCanvas() = default;
	~SkillTreeCanvas() override = default;

	void _ready() override;
	void _exit_tree() override;
	void _process(double delta) override;
	void _draw() override;
	void _gui_input(const godot::Ref<godot::InputEvent> &event) override;

	void open_and_refresh();
	bool handle_key_shortcut(const godot::Ref<godot::InputEvent> &event);

protected:
	static void _bind_methods() {}

private:
	struct VisualNode {
		int skill_id = -1;
		int parent_id = -1;
		int category = 0;
		int depth = 0;
		int option_index = -1;
		godot::Vector2 center;
		float radius = 25.0f;
	};

	struct VisualEdge {
		int from_skill = -1;
		int to_skill = -1;
		int category = 0;
	};

	bool icons_loaded = false;
	float anim_time = 0.0f;
	int selected_skill_id = -1;
	int hovered_skill_id = -1;
	bool show_stats_popup = false;
	bool show_prereq_hint = false;

	bool hover_stats_btn = false;
	bool hover_close_btn = false;
	bool hover_buy_btn = false;
	bool hover_finish_btn = false;

	godot::Rect2 frame_rect;
	godot::Rect2 card_rects[3];
	godot::Rect2 plaque_rects[3];
	godot::Rect2 stats_btn_rect;
	godot::Rect2 cores_pill_rect;
	godot::Rect2 close_btn_rect;
	godot::Rect2 buy_btn_rect;
	godot::Rect2 finish_btn_rect;

	// DeSiGNAR: indexa en O(1) esperado las texturas PNG de cada habilidad.
	Designar::HashMap<int, godot::Ref<godot::Texture2D>> skill_icons;
	godot::Ref<godot::Texture2D> category_icons[3];
	godot::Ref<godot::Texture2D> lock_icon;

	std::vector<VisualNode> nodes;
	std::vector<VisualEdge> edges;
	int node_index_by_skill[32] = {};

	void ensure_icons();
	static godot::Ref<godot::Texture2D> load_png_icon(const char *res_path);
	static int count_subtree_leaves(const Designar::MTreeNode<int> *node);
	void layout_subtree(const Designar::MTreeNode<int> *node, int category, int parent_skill,
			int depth, float x_left, float x_right, float card_top);
	void rebuild_layout();

	int hit_test_node(const godot::Vector2 &pos) const;
	int option_index_for_skill(int skill_id) const;
	bool try_buy_selected();
	void move_selection(int dx, int dy);

	void draw_chamfer_rect(const godot::Rect2 &r, float cut, const godot::Color &fill,
			const godot::Color &border, float border_w = 1.5f);
	void draw_centered_text(const godot::Ref<godot::Font> &font, const godot::String &text,
			float cx, float top_y, float max_w, int font_size, const godot::Color &col);
	void draw_arrow_down(const godot::Vector2 &tip, float size, const godot::Color &col);
	void draw_circuit_traces(const godot::Rect2 &card, const godot::Vector2 &hub, const godot::Color &col);
	void draw_edge_group(int parent_skill, int category);
	void draw_skill_node(const godot::Ref<godot::Font> &font, const VisualNode &vn);
	void draw_tooltip_card(const godot::Ref<godot::Font> &font, int skill_id);
	void draw_stats_overlay(const godot::Ref<godot::Font> &font);
};

} // namespace cc

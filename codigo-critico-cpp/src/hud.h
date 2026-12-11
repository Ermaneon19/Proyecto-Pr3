// Interfaz durante la partida: barra de XP, nombre y vida del jugador, escudo,
// impulso, habilidades, cronometro, puntaje, panel de subida de nivel y pausa.
#pragma once

#include <godot_cpp/classes/canvas_layer.hpp>
#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/polygon2d.hpp>
#include <godot_cpp/classes/progress_bar.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/v_box_container.hpp>

#include <vector>

namespace cc {

class Game;

class Hud : public godot::CanvasLayer {
	GDCLASS(Hud, godot::CanvasLayer)

public:
	Game *game = nullptr;

	void _ready() override;
	void _process(double delta) override;
	void _unhandled_input(const godot::Ref<godot::InputEvent> &event) override;

	void toast(const godot::String &text);
	void show_levelup();
	void hide_levelup();
	void show_pause(bool visible);
	void show_passive_reward(int item_id);
	void show_passive_replacements(int item_id);
	void hide_passive_reward();
	void show_tutorial();
	void hide_tutorial();

protected:
	static void _bind_methods() {}

private:
	godot::Control *root = nullptr;
	godot::ProgressBar *xp_bar = nullptr;
	godot::Label *lvl_label = nullptr;
	godot::Label *name_label = nullptr;
	godot::ProgressBar *hp_bar = nullptr;
	godot::Label *hp_label = nullptr;
	godot::ProgressBar *shield_bar = nullptr;
	godot::ProgressBar *dash_bar = nullptr;
	godot::Label *dash_label = nullptr;
	godot::Label *plasma_grenade_label = nullptr;
	godot::Label *abilities_label = nullptr;
	godot::Label *passives_label = nullptr;
	godot::Label *timer_label = nullptr;
	godot::Label *toast_label = nullptr;
	godot::Label *score_label = nullptr;
	godot::Label *kills_label = nullptr;
	godot::Label *cores_label = nullptr;
	godot::ProgressBar *float_hp = nullptr;
	godot::Control *levelup_layer = nullptr;
	godot::VBoxContainer *levelup_box = nullptr;
	std::vector<godot::Button *> skill_buttons;
	godot::Button *purchase_skill_button = nullptr;
	godot::Control *levelup_stats_panel = nullptr;
	godot::Control *levelup_hdr_canvas = nullptr;
	godot::Label *levelup_stats_label = nullptr;
	godot::Label *levelup_hint_label = nullptr;
	int selected_skill_id = -1;
	godot::Control *pause_layer = nullptr;
	godot::Control *passive_reward_layer = nullptr;
	godot::Control *tutorial_layer = nullptr;
	godot::VBoxContainer *passive_reward_box = nullptr;
	godot::Polygon2D *breach_marker = nullptr;
	godot::Label *breach_marker_label = nullptr;
	godot::Ref<godot::ShaderMaterial> vignette;

	float toast_time = 0.0f;
	float pulse_t = 0.0f;
	// Cache para no regenerar textos que no cambiaron.
	int last_score = -1, last_kills = -1, last_cores = -1, last_seconds = -1, last_level = -1, last_hp = -1, last_max_hp = -1;
	int last_passive_inventory_revision = -1;
	int last_abilities_hash = -1;
	int last_plasma_grenades = -1;
	float last_vignette = -1.0f;

	void build_top();
	void update_breach_marker();
	void build_levelup();
	void build_pause();
	void build_passive_reward();
	void build_tutorial();
	void refresh_abilities();
	void refresh_skill_selection();
	void refresh_levelup_stats();

	void on_skill_node_pressed(int skill_id);
	void on_skill_node_focused(int skill_id);
	void on_purchase_skill_pressed();
	void on_finish_levelup_pressed();
	void on_toggle_levelup_stats();
	void on_show_skill_prerequisite();
	void on_resume_pressed();
	void on_menu_pressed();
	void on_tutorial_continue();
	void on_passive_reward_accept();
	void on_passive_reward_decline();
	void on_passive_replace_pressed(int item_id);
};

} // namespace cc

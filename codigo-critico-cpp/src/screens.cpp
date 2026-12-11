#include "screens.h"

#include "audio_manager.h"
#include "game_data.h"
#include "hud.h"
#include "ui_util.h"
#include "util.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/h_separator.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/style_box_flat.hpp>
#include <godot_cpp/classes/text_server.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>

#include <algorithm>

using namespace godot;

namespace cc {

const char *SCENE_MENU = "res://scenes/main_menu.tscn";
const char *SCENE_REGISTER = "res://scenes/register.tscn";
const char *SCENE_LOAD_GAME = "res://scenes/load_game.tscn";
const char *SCENE_GAME = "res://scenes/game.tscn";
const char *SCENE_GAME_OVER = "res://scenes/game_over.tscn";
const char *SCENE_RANKING = "res://scenes/ranking.tscn";

// ---------------------------------------------------------------- base
bool ScreenBase::in_editor() const {
	return Engine::get_singleton()->is_editor_hint();
}

void ScreenBase::go_to(const char *scene) {
	SceneTree *tree = get_tree();
	if (tree != nullptr) {
		tree->set_pause(false);
		tree->change_scene_to_file(scene);
	}
}

void ScreenBase::go_menu() {
	go_to(SCENE_MENU);
}
void ScreenBase::go_register() {
	go_to(SCENE_REGISTER);
}
void ScreenBase::go_load_game() {
	go_to(SCENE_LOAD_GAME);
}
void ScreenBase::go_game() {
	go_to(SCENE_GAME);
}
void ScreenBase::go_ranking() {
	go_to(SCENE_RANKING);
}

void ScreenBase::_unhandled_input(const Ref<InputEvent> &event) {
	if (back_scene != nullptr && !in_editor() && event->is_action_pressed("ui_cancel")) {
		get_viewport()->set_input_as_handled();
		go_to(back_scene);
	}
}

// ---------------------------------------------------------------- pantalla de inicio
void MainMenu::_ready() {
	if (in_editor()) {
		return;
	}
	GameData::setup_input();
	AudioManager::play_music(this, MUSIC_MENU);
	GameData &gd = GameData::get();
	VBoxContainer *v = ui::screen_panel(this, 520, 12);

	v->add_child(ui::label("CODIGO CRITICO", 54, ui::AMBER, true));
	v->add_child(ui::label("Arena survivor incremental - 3D", 17, ui::MUTED, true));
	v->add_child(memnew(HSeparator));

	Button *start = ui::button("Crear partida", 26, Vector2(0, 56));
	start->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_register));
	v->add_child(start);

	Button *load = ui::button("Cargar partida");
	load->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_load_game));
	v->add_child(load);

	Button *ranking = ui::button("Ver Ranking");
	ranking->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_ranking));
	v->add_child(ranking);

	Button *quit = ui::button("Salir");
	quit->connect("pressed", callable_mp(this, &MainMenu::on_quit));
	v->add_child(quit);

	v->add_child(memnew(HSeparator));
	String record = gd.best_score > 0
			? String("Mejor puntaje: ") + String::num_int64(gd.best_score) + String(" | Record: ") + GameData::format_time(gd.best_time) + String(" | ") + String::num_int64(gd.best_kills) + String(" bajas")
			: "Sobrevive a la plaga de insectos mecanicos";
	v->add_child(ui::label(record, 14, ui::MUTED, true));
	v->add_child(ui::label("WASD: moverse - ESPACIO: impulso - ESC: pausa - disparo automatico", 16, ui::MUTED, true));

	start->grab_focus();
}

void MainMenu::on_quit() {
	get_tree()->quit();
}

// ---------------------------------------------------------------- cargar partida
void LoadGameScreen::_ready() {
	if (in_editor()) {
		return;
	}
	GameData::setup_input();
	AudioManager::play_music(this, MUSIC_MENU);
	back_scene = SCENE_MENU;
	GameData &gd = GameData::get();
	VBoxContainer *v = ui::screen_panel(this, 560, 10);

	v->add_child(ui::label("CARGAR PARTIDA", 42, ui::AMBER, true));
	v->add_child(ui::label("Elige un progreso guardado", 16, ui::MUTED, true));
	v->add_child(memnew(HSeparator));
	error_label = ui::label(" ", 15, ui::RED, true);
	v->add_child(error_label);

	delete_dialog = memnew(ConfirmationDialog);
	delete_dialog->set_title("Eliminar partida");
	delete_dialog->set_ok_button_text("Eliminar");
	delete_dialog->set_cancel_button_text("Cancelar");
	delete_dialog->connect("confirmed", callable_mp(this, &LoadGameScreen::on_delete_confirmed));
	add_child(delete_dialog);

	Button *first_save = nullptr;
	if (gd.save_slots.empty()) {
		v->add_child(ui::label("No hay partidas guardadas.\nCrea una partida para comenzar.", 18, ui::MUTED, true));
	} else {
		for (const SaveSlot &slot : gd.save_slots) {
			HBoxContainer *row = memnew(HBoxContainer);
			row->add_theme_constant_override("separation", 8);
			String label = slot.name + String(" - Partida ") + slot.id;
			Button *load = ui::button(label, 22, Vector2(0, 54));
			load->set_h_size_flags(Control::SIZE_EXPAND_FILL);
			load->connect("pressed", callable_mp(this, &LoadGameScreen::on_load).bind(slot.id));
			row->add_child(load);

			Button *remove = ui::button("Eliminar", 16, Vector2(112, 54));
			remove->connect("pressed", callable_mp(this, &LoadGameScreen::on_delete_pressed).bind(slot.id, slot.name));
			row->add_child(remove);
			v->add_child(row);
			if (first_save == nullptr) {
				first_save = load;
			}
		}
	}

	Button *back = ui::button("Volver");
	back->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_menu));
	v->add_child(back);
	(first_save != nullptr ? first_save : back)->grab_focus();
}

void LoadGameScreen::on_load(const String &id) {
	if (GameData::get().load_save_slot(id)) {
		go_game();
	} else if (error_label != nullptr) {
		error_label->set_text("No se pudo cargar esa partida.");
	}
}

void LoadGameScreen::on_delete_pressed(const String &id, const String &name) {
	pending_delete_id = id;
	delete_dialog->set_text(
			String("Se eliminara el progreso de '") + name +
			String("' y su mejor resultado del ranking compartido. Esta accion no se puede deshacer.\n\nDeseas continuar?"));
	delete_dialog->popup_centered();
}

void LoadGameScreen::on_delete_confirmed() {
	if (GameData::get().delete_save_slot(pending_delete_id)) {
		go_to(SCENE_LOAD_GAME);
	} else if (error_label != nullptr) {
		error_label->set_text("No se pudo eliminar la partida.");
	}
}

// ---------------------------------------------------------------- pantalla de registro
void RegisterScreen::_ready() {
	if (in_editor()) {
		return;
	}
	GameData::setup_input();
	AudioManager::play_music(this, MUSIC_MENU);
	back_scene = SCENE_MENU;
	VBoxContainer *v = ui::screen_panel(this, 560, 12);

	v->add_child(ui::label("CREAR PARTIDA", 42, ui::AMBER, true));
	v->add_child(ui::label("Escribe un nombre o alias para esta partida.\nSu progreso se guardara por separado.", 16, ui::MUTED, true));

	name_edit = memnew(LineEdit);
	name_edit->set_placeholder("Nombre, equipo o alias");
	name_edit->set_max_length(16);
	name_edit->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	name_edit->set_custom_minimum_size(Vector2(0, 58));
	name_edit->add_theme_font_size_override("font_size", 26);
	name_edit->set_text("");
	name_edit->connect("text_submitted", callable_mp(this, &RegisterScreen::on_submitted));
	v->add_child(name_edit);

	error_label = ui::label(" ", 15, ui::RED, true);
	v->add_child(error_label);

	Button *start = ui::button("Comenzar", 26, Vector2(0, 60));
	start->connect("pressed", callable_mp(this, &RegisterScreen::on_start));
	v->add_child(start);

	overwrite_dialog = memnew(ConfirmationDialog);
	overwrite_dialog->set_title("Sobrescribir partida");
	overwrite_dialog->set_ok_button_text("Sobrescribir");
	overwrite_dialog->set_cancel_button_text("Cancelar");
	overwrite_dialog->connect("confirmed", callable_mp(this, &RegisterScreen::on_overwrite_confirmed));
	add_child(overwrite_dialog);

	Button *back = ui::button("Volver");
	back->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_menu));
	v->add_child(back);

	name_edit->grab_focus();
	name_edit->set_caret_column(name_edit->get_text().length());
}

void RegisterScreen::on_submitted(const String &text) {
	on_start();
}

void RegisterScreen::on_start() {
	String name = name_edit->get_text().strip_edges();
	if (name.length() < 2) {
		error_label->set_text(U8("Escribe al menos 2 caracteres para continuar."));
		name_edit->grab_focus();
		return;
	}
	GameData &gd = GameData::get();
	if (gd.has_save_slot_name(name)) {
		pending_name = name;
		overwrite_dialog->set_text(
				"Ya existe una partida con este nombre. Si continuas, se borrara su progreso y comenzaras desde cero.\n\nDeseas sobrescribirla.");
		overwrite_dialog->popup_centered();
		return;
	}
	if (gd.create_save_slot(name)) {
		go_game();
	} else {
		error_label->set_text("No se pudo crear la partida.");
	}
}

void RegisterScreen::on_overwrite_confirmed() {
	if (GameData::get().overwrite_save_slot(pending_name)) {
		go_game();
	} else {
		error_label->set_text("No se pudo sobrescribir la partida.");
	}
}

// ---------------------------------------------------------------- pantalla de game over
void GameOverScreen::_ready() {
	if (in_editor()) {
		return;
	}
	GameData::setup_input();
	AudioManager::play_music(this, MUSIC_DEATH);
	const GameData &gd = GameData::get();
	const RunResult &r = gd.last_run;
	VBoxContainer *v = ui::screen_panel(this, 600, 10);

	v->add_child(ui::label("FIN DEL JUEGO", 52, ui::RED, true));
	String who = r.valid ? r.name : gd.player_name;
	v->add_child(ui::label(who.to_upper() + String(", tu soldado ha caido"), 18, ui::MUTED, true));
	v->add_child(memnew(HSeparator));

	v->add_child(ui::label("PUNTAJE TOTAL", 16, ui::MUTED, true));
	v->add_child(ui::label(String::num_int64(r.score), 76, ui::AMBER, true));

	if (r.valid) {
		String stats = String("Tiempo ") + GameData::format_time(r.time) + String(" | ") + String::num_int64(r.kills) + String(" bajas | Nivel ") + String::num_int64(r.level);
		v->add_child(ui::label(stats, 18, Color(1, 1, 1), true));
		String rank = String("Tu mejor posicion en el ranking: #") + String::num_int64(r.rank);
		if (r.rank == 1) {
			rank += "   NUEVO RECORD!";
		}
		v->add_child(ui::label(rank, 20, r.rank <= 3 ? Color(0.4f, 1.0f, 0.5f) : ui::CYAN, true));
		v->add_child(ui::label(String::num_int64(r.unspent_cores) + String(" nucleos sin gastar - se pierden al morir"), 16, Color(1.0f, 0.85f, 0.2f), true));
	}
	v->add_child(memnew(HSeparator));

	Button *retry = ui::button("Reintentar", 26, Vector2(0, 60));
	retry->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_game));
	v->add_child(retry);

	Button *ranking = ui::button("Ver Ranking");
	ranking->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_ranking));
	v->add_child(ranking);

	Button *menu = ui::button("Menu Principal");
	menu->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_menu));
	v->add_child(menu);

	retry->grab_focus();
}

// ---------------------------------------------------------------- pantalla de ranking
static Label *ranking_cell(const String &text, int font_size, const Color &color,
		float min_width, HorizontalAlignment align, bool expand = false) {
	Label *l = ui::label(text, font_size, color, false);
	// Importante: ui::label activa AUTOWRAP_WORD_SMART, lo cual en Godot 4 hace que
	// el ancho minimo sea 1 px y colapse las columnas en letras verticales.
	l->set_autowrap_mode(TextServer::AUTOWRAP_OFF);
	l->set_horizontal_alignment(align);
	l->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
	l->set_custom_minimum_size(Vector2(min_width, 0));
	if (expand) {
		l->set_h_size_flags(Control::SIZE_EXPAND_FILL);
		l->set_text_overrun_behavior(TextServer::OVERRUN_TRIM_ELLIPSIS);
	}
	return l;
}

static Ref<StyleBoxFlat> row_style(const Color &bg, const Color &border, int border_w, int pad_h, int pad_v) {
	Ref<StyleBoxFlat> s = ui::box(bg, border, border_w, pad_v, 5);
	s->set_content_margin(SIDE_LEFT, pad_h);
	s->set_content_margin(SIDE_RIGHT, pad_h);
	s->set_content_margin(SIDE_TOP, pad_v);
	s->set_content_margin(SIDE_BOTTOM, pad_v);
	return s;
}

void RankingScreen::_ready() {
	if (in_editor()) {
		return;
	}
	GameData::setup_input();
	AudioManager::play_music(this, MUSIC_MENU);
	back_scene = SCENE_MENU;
	const GameData &gd = GameData::get();
	VBoxContainer *v = ui::screen_panel(this, 820, 8);

	Label *title = ui::label("TABLA DE CLASIFICACION", 36, ui::AMBER, true);
	title->set_autowrap_mode(TextServer::AUTOWRAP_OFF);
	v->add_child(title);
	v->add_child(ui::label("Los 10 mejores soldados registrados", 15, ui::MUTED, true));

	// DeSiGNAR: find_player_stats consulta el HashMap construido en GameData.
	if (const PlayerStats *stats = gd.find_player_stats(gd.player_name)) {
		PanelContainer *stats_card = memnew(PanelContainer);
		stats_card->add_theme_stylebox_override(
				"panel", row_style(Color(0.06f, 0.12f, 0.17f, 0.78f), Color(0.25f, 0.72f, 0.92f, 0.55f), 1, 14, 6));
		Label *stats_lbl = ui::label(
				String("Jugador activo: ") + gd.player_name +
						String("   |   Partidas: ") + String::num_int64(stats->games_played) +
						String("   |   Record: ") + String::num_int64(stats->best_score) +
						String("   |   Bajas totales: ") + String::num_int64(stats->total_kills),
				15, ui::CYAN, true);
		stats_lbl->set_autowrap_mode(TextServer::AUTOWRAP_OFF);
		stats_card->add_child(stats_lbl);
		v->add_child(stats_card);
	}

	if (gd.ranking.empty()) {
		v->add_child(memnew(HSeparator));
		PanelContainer *empty_card = memnew(PanelContainer);
		empty_card->set_custom_minimum_size(Vector2(0, 140));
		empty_card->add_theme_stylebox_override(
				"panel", row_style(Color(0.07f, 0.08f, 0.11f, 0.7f), Color(0.24f, 0.28f, 0.35f, 0.5f), 1, 20, 24));
		Label *empty_lbl = ui::label("Todavia no hay partidas registradas.\nCrea una partida y sobrevive para inaugurar el ranking.", 18, ui::MUTED, true);
		empty_lbl->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
		empty_card->add_child(empty_lbl);
		v->add_child(empty_card);
	} else {
		static const float COL_W[6] = { 56.0f, 220.0f, 118.0f, 92.0f, 78.0f, 96.0f };
		static const HorizontalAlignment COL_ALIGN[6] = {
			HORIZONTAL_ALIGNMENT_CENTER,
			HORIZONTAL_ALIGNMENT_LEFT,
			HORIZONTAL_ALIGNMENT_RIGHT,
			HORIZONTAL_ALIGNMENT_RIGHT,
			HORIZONTAL_ALIGNMENT_RIGHT,
			HORIZONTAL_ALIGNMENT_RIGHT,
		};
		static const char *HEADERS[6] = { "POS", "JUGADOR", "PUNTOS", "BAJAS", "NIVEL", "TIEMPO" };

		VBoxContainer *table = memnew(VBoxContainer);
		table->add_theme_constant_override("separation", 4);
		v->add_child(table);

		// Encabezado de columnas con anchos fijos para alineacion exacta.
		PanelContainer *hdr_panel = memnew(PanelContainer);
		hdr_panel->add_theme_stylebox_override(
				"panel", row_style(Color(0.12f, 0.13f, 0.17f, 0.92f), ui::AMBER.darkened(0.45f), 1, 14, 6));
		HBoxContainer *hdr_row = memnew(HBoxContainer);
		hdr_row->add_theme_constant_override("separation", 12);
		for (int c = 0; c < 6; c++) {
			hdr_row->add_child(ranking_cell(HEADERS[c], 14, ui::AMBER, COL_W[c], COL_ALIGN[c], c == 1));
		}
		hdr_panel->add_child(hdr_row);
		table->add_child(hdr_panel);

		// Resalta la partida recien jugada (si entro en el top 10).
		const int highlight = gd.last_run.valid ? gd.last_run.rank - 1 : -1;
		const int rows = std::min(10, int(gd.ranking.size()));
		for (int i = 0; i < rows; i++) {
			const RankEntry &e = gd.ranking[i];
			Color text_col(0.93f, 0.95f, 0.98f);
			Color score_col = ui::AMBER;
			Color row_bg = (i % 2 == 0) ? Color(0.08f, 0.095f, 0.125f, 0.68f) : Color(0.055f, 0.065f, 0.09f, 0.52f);
			Color row_border(0.2f, 0.24f, 0.3f, 0.35f);
			int border_w = 1;

			if (i == highlight) {
				text_col = Color(0.45f, 1.0f, 0.6f);
				score_col = Color(0.45f, 1.0f, 0.6f);
				row_bg = Color(0.06f, 0.23f, 0.13f, 0.78f);
				row_border = Color(0.35f, 0.95f, 0.55f, 0.75f);
				border_w = 2;
			} else if (i == 0) {
				text_col = Color(1.0f, 0.88f, 0.32f);
				score_col = Color(1.0f, 0.88f, 0.32f);
				row_bg = Color(0.22f, 0.17f, 0.05f, 0.72f);
				row_border = Color(1.0f, 0.82f, 0.22f, 0.65f);
			} else if (i == 1) {
				text_col = Color(0.86f, 0.9f, 0.95f);
				row_bg = Color(0.14f, 0.16f, 0.2f, 0.68f);
				row_border = Color(0.75f, 0.8f, 0.88f, 0.45f);
			} else if (i == 2) {
				text_col = Color(0.94f, 0.66f, 0.42f);
				row_bg = Color(0.19f, 0.11f, 0.06f, 0.68f);
				row_border = Color(0.88f, 0.56f, 0.32f, 0.48f);
			}

			const int font_sz = i < 3 ? 19 : 17;
			const String pos_text = String("#") + String::num_int64(i + 1);
			const String cells[6] = {
				pos_text,
				e.name,
				String::num_int64(e.score),
				String::num_int64(e.kills),
				String::num_int64(e.level),
				GameData::format_time(e.time),
			};

			PanelContainer *row_panel = memnew(PanelContainer);
			row_panel->add_theme_stylebox_override("panel", row_style(row_bg, row_border, border_w, 14, 5));
			HBoxContainer *row = memnew(HBoxContainer);
			row->add_theme_constant_override("separation", 12);
			for (int c = 0; c < 6; c++) {
				const Color cell_col = (c == 2) ? score_col : (c >= 3 && i >= 3 && i != highlight ? ui::MUTED : text_col);
				row->add_child(ranking_cell(cells[c], font_sz, cell_col, COL_W[c], COL_ALIGN[c], c == 1));
			}
			row_panel->add_child(row);
			table->add_child(row_panel);
		}

		if (highlight >= 10) {
			Label *extra = ui::label(
					String("Tu ultima partida quedo en la posicion #") + String::num_int64(highlight + 1),
					15, ui::CYAN, true);
			extra->set_autowrap_mode(TextServer::AUTOWRAP_OFF);
			v->add_child(extra);
		}
	}

	Button *back = ui::button("Menu Principal", 20, Vector2(0, 46));
	back->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_menu));
	v->add_child(back);
	back->grab_focus();
}

} // namespace cc

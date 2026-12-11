#include "screens.h"

#include "audio_manager.h"
#include "game_data.h"
#include "hud.h"
#include "menu_art.h"
#include "mesh_util.h"
#include "ui_util.h"
#include "util.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/center_container.hpp>
#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/font_variation.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/margin_container.hpp>
#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/system_font.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/texture_rect.hpp>
#include <godot_cpp/classes/tween.hpp>
#include <godot_cpp/classes/v_scroll_bar.hpp>
#include <godot_cpp/classes/v_separator.hpp>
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
namespace {

const char *MENU_BACKGROUND_PATH = "res://assets/menu_background.jpg";
const char *LOAD_BACKGROUND_PATH = "res://assets/load_background.jpg";

// Vineta suave y brasas flotantes para modales centrados (Cargar Partida).
const char *SHADER_MODAL_OVERLAY = R"(
shader_type canvas_item;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
void fragment() {
	vec2 uv = UV;
	float vig = smoothstep(0.28, 0.95, length(uv - vec2(0.5, 0.48)));
	float a = vig * 0.34;
	vec3 col = vec3(0.0);
	vec2 g = vec2(uv.x * 34.0, uv.y * 19.0 + TIME * 0.55);
	vec2 cell = floor(g);
	vec2 f = fract(g);
	float n = hash(cell);
	if (n > 0.945) {
		vec2 c = vec2(hash(cell + 1.3), hash(cell + 7.1)) * 0.8 + 0.1;
		float e = smoothstep(0.10, 0.0, length(f - c)) * (0.55 + 0.45 * sin(TIME * 3.0 + n * 50.0));
		col = mix(vec3(1.0, 0.48, 0.18), vec3(0.95, 0.32, 0.9), hash(cell + 3.7)) * e;
		a = max(a, e * 0.85);
	}
	COLOR = vec4(col, a);
}
)";

// Oscurece suavemente el lado izquierdo para leer la UI sin tapar el suelo agrietado y anade brasas.
const char *SHADER_MENU_OVERLAY = R"(
shader_type canvas_item;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
void fragment() {
	vec2 uv = UV;
	float a = smoothstep(0.54, 0.04, uv.x) * 0.48 + smoothstep(0.82, 1.0, uv.y) * 0.18;
	vec3 col = vec3(0.0);
	vec2 g = vec2(uv.x * 36.0, uv.y * 20.0 + TIME * 0.6);
	vec2 cell = floor(g);
	vec2 f = fract(g);
	float n = hash(cell);
	if (n > 0.94) {
		vec2 c = vec2(hash(cell + 1.3), hash(cell + 7.1)) * 0.8 + 0.1;
		float e = smoothstep(0.11, 0.0, length(f - c)) * (0.55 + 0.45 * sin(TIME * 3.0 + n * 50.0));
		e *= smoothstep(0.25, 0.6, uv.x);
		col = mix(vec3(1.0, 0.45, 0.15), vec3(0.95, 0.3, 0.9), hash(cell + 3.7)) * e;
		a = max(a, e * 0.9);
	}
	COLOR = vec4(col, a);
}
)";

// Fondo de respaldo si la imagen no se puede cargar.
const char *SHADER_MENU_FALLBACK = R"(
shader_type canvas_item;
void fragment() {
	vec3 top = vec3(0.03, 0.025, 0.06);
	vec3 bottom = vec3(0.12, 0.04, 0.14);
	COLOR = vec4(mix(top, bottom, UV.y), 1.0);
}
)";

// Degradado metalico vertical para el titulo (solo afecta al relleno gris, no al contorno ambar).
const char *SHADER_TITLE = R"(
shader_type canvas_item;
uniform float text_height = 100.0;
varying vec2 local_pos;
void vertex() { local_pos = VERTEX; }
void fragment() {
	vec4 c = COLOR;
	float sat = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
	if (sat < 0.12 && c.r > 0.5) {
		float t = clamp(local_pos.y / text_height, 0.0, 1.0);
		vec3 g = t < 0.55 ? mix(vec3(1.0), vec3(0.58, 0.61, 0.67), t / 0.55)
				: mix(vec3(0.58, 0.61, 0.67), vec3(0.93, 0.94, 0.96), (t - 0.55) / 0.45);
		c.rgb = g;
	}
	COLOR = c;
}
)";

Ref<Texture2D> load_menu_texture(const String &path) {
	// Importada por el editor (tambien funciona en el juego exportado).
	if (FileAccess::file_exists(path + String(".import"))) {
		Ref<Texture2D> tex = ResourceLoader::get_singleton()->load(path);
		if (tex.is_valid()) {
			return tex;
		}
	}
	// Sin importar todavia: se decodifica el archivo directamente.
	PackedByteArray bytes = FileAccess::get_file_as_bytes(path);
	if (bytes.is_empty()) {
		return Ref<Texture2D>();
	}
	Ref<Image> img;
	img.instantiate();
	const Error err = path.ends_with(".png") ? img->load_png_from_buffer(bytes) : img->load_jpg_from_buffer(bytes);
	if (err != OK) {
		return Ref<Texture2D>();
	}
	return ImageTexture::create_from_image(img);
}

Ref<Font> title_display_font() {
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
	var->set_variation_transform(Transform2D(Vector2(1.14f, 0.0f), Vector2(0.0f, 1.0f), Vector2()));
	var->set_spacing(TextServer::SPACING_GLYPH, 3);
	return var;
}

Ref<SystemFont> menu_font(int weight) {
	Ref<SystemFont> f;
	f.instantiate();
	PackedStringArray names;
	names.push_back("Bahnschrift");
	names.push_back("Arial Black");
	names.push_back("Segoe UI");
	names.push_back("DejaVu Sans");
	names.push_back("sans-serif");
	f->set_font_names(names);
	f->set_font_weight(weight);
	return f;
}

Ref<StyleBoxFlat> chamfer_box(const Color &bg, const Color &border, int border_width, int cut,
		int pad_left = 12, int pad_top = 8, int pad_right = 12, int pad_bottom = 8) {
	Ref<StyleBoxFlat> s;
	s.instantiate();
	s->set_bg_color(bg);
	s->set_border_color(border);
	s->set_border_width_all(border_width);
	s->set_corner_radius_all(cut);
	s->set_corner_detail(1); // esquinas en chaflan en vez de redondeadas
	s->set_content_margin(SIDE_LEFT, pad_left);
	s->set_content_margin(SIDE_TOP, pad_top);
	s->set_content_margin(SIDE_RIGHT, pad_right);
	s->set_content_margin(SIDE_BOTTOM, pad_bottom);
	s->set_anti_aliased(true);
	return s;
}

Label *menu_label(const String &text, int size, const Color &color, const Ref<Font> &font = Ref<Font>()) {
	Label *l = memnew(Label);
	l->set_text(text);
	l->add_theme_font_size_override("font_size", size);
	l->add_theme_color_override("font_color", color);
	l->add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.85f));
	l->add_theme_constant_override("outline_size", 3);
	if (font.is_valid()) {
		l->add_theme_font_override("font", font);
	}
	l->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	l->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
	return l;
}

HBoxContainer *icon_stat(int icon, const String &text, const Color &icon_color, const Ref<Font> &font) {
	HBoxContainer *h = memnew(HBoxContainer);
	h->add_theme_constant_override("separation", 6);
	h->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	MenuIcon *ic = memnew(MenuIcon);
	ic->setup(icon, icon_color, 15.0f);
	ic->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
	h->add_child(ic);
	h->add_child(menu_label(text, 14, Color(0.9f, 0.9f, 0.88f), font));
	return h;
}

// Boton del menu con icono a la izquierda y estilo HUD.
Button *menu_button(const String &text, int icon, bool danger, const Ref<Font> &font) {
	const Color border = danger ? Color(0.32f, 0.39f, 0.48f, 0.78f) : Color(0.46f, 0.38f, 0.24f, 0.8f);
	const Color bg = danger ? Color(0.08f, 0.105f, 0.14f, 0.82f) : Color(0.12f, 0.125f, 0.135f, 0.82f);
	const Color hot_border = danger ? Color(0.95f, 0.48f, 0.42f) : Color(1.0f, 0.78f, 0.32f);
	const Color hot_bg = danger ? Color(0.28f, 0.11f, 0.11f, 0.92f) : Color(0.37f, 0.27f, 0.10f, 0.9f);

	Button *b = memnew(Button);
	b->set_text(text.to_upper());
	b->set_text_alignment(HORIZONTAL_ALIGNMENT_LEFT);
	b->set_custom_minimum_size(Vector2(0, 50));
	b->add_theme_font_override("font", font);
	b->add_theme_font_size_override("font_size", 21);

	Ref<StyleBoxFlat> normal = chamfer_box(bg, border, 2, 7, 62, 6, 16, 6);
	Ref<StyleBoxFlat> hover = chamfer_box(hot_bg, hot_border, 2, 7, 62, 6, 16, 6);
	hover->set_shadow_color(Color(hot_border.r, hot_border.g, hot_border.b, 0.35f));
	hover->set_shadow_size(10);
	Ref<StyleBoxFlat> pressed = chamfer_box(hot_bg.lightened(0.15f), hot_border, 3, 7, 62, 6, 16, 6);
	Ref<StyleBoxFlat> focus = chamfer_box(Color(hot_bg.r, hot_bg.g, hot_bg.b, 0.75f), hot_border, 2, 7, 62, 6, 16, 6);
	focus->set_shadow_color(Color(hot_border.r, hot_border.g, hot_border.b, 0.3f));
	focus->set_shadow_size(8);
	b->add_theme_stylebox_override("normal", normal);
	b->add_theme_stylebox_override("hover", hover);
	b->add_theme_stylebox_override("pressed", pressed);
	b->add_theme_stylebox_override("focus", focus);
	b->add_theme_stylebox_override("hover_pressed", pressed);
	b->add_theme_color_override("font_color", Color(0.95f, 0.93f, 0.88f));
	b->add_theme_color_override("font_hover_color", Color(1.0f, 0.96f, 0.85f));
	b->add_theme_color_override("font_focus_color", Color(1.0f, 0.96f, 0.85f));
	b->add_theme_color_override("font_pressed_color", Color(1.0f, 1.0f, 0.95f));
	b->add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.7f));
	b->add_theme_constant_override("outline_size", 2);

	// Separador vertical decorativo entre icono y texto.
	ColorRect *sep = memnew(ColorRect);
	sep->set_color(Color(border.r, border.g, border.b, 0.5f));
	sep->set_position(Vector2(50, 12));
	sep->set_size(Vector2(1, 26));
	sep->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	b->add_child(sep);

	MenuIcon *ic = memnew(MenuIcon);
	ic->setup(icon, danger ? Color(0.75f, 0.82f, 0.9f) : Color(1.0f, 0.75f, 0.28f), 24.0f);
	ic->set_position(Vector2(16, 13));
	b->add_child(ic);
	return b;
}

// Boton de ranura de guardado en Cargar Partida (icono disquete a la izquierda + texto centrado).
Button *load_slot_button(const String &label, const Ref<Font> &font) {
	const Color bg(0.085f, 0.12f, 0.15f, 0.90f);
	const Color border(0.38f, 0.49f, 0.57f, 0.82f);
	const Color hot_bg(0.31f, 0.235f, 0.095f, 0.94f);
	const Color hot_border(1.0f, 0.78f, 0.28f, 1.0f);

	Button *b = memnew(Button);
	b->set_text(label);
	b->set_text_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	b->set_custom_minimum_size(Vector2(0, 50));
	b->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	b->add_theme_font_override("font", font);
	b->add_theme_font_size_override("font_size", 20);

	Ref<StyleBoxFlat> normal = chamfer_box(bg, border, 2, 8, 44, 6, 44, 6);
	Ref<StyleBoxFlat> hover = chamfer_box(hot_bg, hot_border, 2, 8, 44, 6, 44, 6);
	hover->set_shadow_color(Color(1.0f, 0.72f, 0.2f, 0.36f));
	hover->set_shadow_size(10);
	Ref<StyleBoxFlat> focus = chamfer_box(Color(hot_bg.r, hot_bg.g, hot_bg.b, 0.88f), hot_border, 2, 8, 44, 6, 44, 6);
	focus->set_shadow_color(Color(1.0f, 0.72f, 0.2f, 0.34f));
	focus->set_shadow_size(10);
	Ref<StyleBoxFlat> pressed = chamfer_box(hot_bg.lightened(0.14f), hot_border, 3, 8, 44, 6, 44, 6);

	b->add_theme_stylebox_override("normal", normal);
	b->add_theme_stylebox_override("hover", hover);
	b->add_theme_stylebox_override("focus", focus);
	b->add_theme_stylebox_override("pressed", pressed);
	b->add_theme_stylebox_override("hover_pressed", pressed);
	b->add_theme_color_override("font_color", Color(0.92f, 0.95f, 0.98f));
	b->add_theme_color_override("font_hover_color", Color(1.0f, 0.98f, 0.90f));
	b->add_theme_color_override("font_focus_color", Color(1.0f, 0.98f, 0.90f));
	b->add_theme_color_override("font_pressed_color", Color(1.0f, 1.0f, 0.96f));
	b->add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.7f));
	b->add_theme_constant_override("outline_size", 2);

	MenuIcon *ic = memnew(MenuIcon);
	ic->setup(MI_FLOPPY, Color(0.58f, 0.69f, 0.78f), 20.0f);
	ic->set_hot_color(Color(1.0f, 0.78f, 0.26f));
	ic->set_position(Vector2(16, 15));
	b->add_child(ic);
	return b;
}

// Boton compacto "Eliminar" con icono de papelera.
Button *delete_slot_button(const Ref<Font> &font) {
	const Color bg(0.135f, 0.115f, 0.085f, 0.88f);
	const Color border(0.54f, 0.42f, 0.22f, 0.82f);
	const Color hot_bg(0.30f, 0.12f, 0.10f, 0.94f);
	const Color hot_border(0.98f, 0.50f, 0.36f, 1.0f);

	Button *b = memnew(Button);
	b->set_text("Eliminar");
	b->set_text_alignment(HORIZONTAL_ALIGNMENT_LEFT);
	b->set_custom_minimum_size(Vector2(118, 50));
	b->add_theme_font_override("font", font);
	b->add_theme_font_size_override("font_size", 15);

	Ref<StyleBoxFlat> normal = chamfer_box(bg, border, 1, 6, 35, 6, 10, 6);
	Ref<StyleBoxFlat> hover = chamfer_box(hot_bg, hot_border, 2, 6, 35, 6, 10, 6);
	hover->set_shadow_color(Color(hot_border.r, hot_border.g, hot_border.b, 0.3f));
	hover->set_shadow_size(7);
	Ref<StyleBoxFlat> focus = chamfer_box(Color(hot_bg.r, hot_bg.g, hot_bg.b, 0.86f), hot_border, 2, 6, 35, 6, 10, 6);
	Ref<StyleBoxFlat> pressed = chamfer_box(hot_bg.lightened(0.14f), hot_border, 2, 6, 35, 6, 10, 6);

	b->add_theme_stylebox_override("normal", normal);
	b->add_theme_stylebox_override("hover", hover);
	b->add_theme_stylebox_override("focus", focus);
	b->add_theme_stylebox_override("pressed", pressed);
	b->add_theme_stylebox_override("hover_pressed", pressed);
	b->add_theme_color_override("font_color", Color(0.91f, 0.82f, 0.63f));
	b->add_theme_color_override("font_hover_color", Color(1.0f, 0.92f, 0.86f));
	b->add_theme_color_override("font_focus_color", Color(1.0f, 0.92f, 0.86f));
	b->add_theme_color_override("font_pressed_color", Color(1.0f, 0.96f, 0.92f));

	MenuIcon *ic = memnew(MenuIcon);
	ic->setup(MI_TRASH, Color(0.88f, 0.69f, 0.34f), 16.0f);
	ic->set_hot_color(Color(1.0f, 0.66f, 0.52f));
	ic->set_position(Vector2(12, 17));
	b->add_child(ic);
	return b;
}

// Boton inferior "Volver" con flecha curva centrada junto al texto.
Button *back_modal_button(const Ref<Font> &font) {
	const Color bg(0.125f, 0.11f, 0.08f, 0.90f);
	const Color border(0.62f, 0.48f, 0.22f, 0.86f);
	const Color hot_bg(0.32f, 0.24f, 0.10f, 0.95f);
	const Color hot_border(1.0f, 0.78f, 0.28f, 1.0f);

	Button *b = memnew(Button);
	b->set_text("");
	b->set_custom_minimum_size(Vector2(0, 48));

	Ref<StyleBoxFlat> normal = chamfer_box(bg, border, 2, 8, 16, 6, 16, 6);
	Ref<StyleBoxFlat> hover = chamfer_box(hot_bg, hot_border, 2, 8, 16, 6, 16, 6);
	hover->set_shadow_color(Color(1.0f, 0.72f, 0.2f, 0.34f));
	hover->set_shadow_size(9);
	Ref<StyleBoxFlat> focus = chamfer_box(Color(hot_bg.r, hot_bg.g, hot_bg.b, 0.86f), hot_border, 2, 8, 16, 6, 16, 6);
	Ref<StyleBoxFlat> pressed = chamfer_box(hot_bg.lightened(0.14f), hot_border, 3, 8, 16, 6, 16, 6);

	b->add_theme_stylebox_override("normal", normal);
	b->add_theme_stylebox_override("hover", hover);
	b->add_theme_stylebox_override("focus", focus);
	b->add_theme_stylebox_override("pressed", pressed);
	b->add_theme_stylebox_override("hover_pressed", pressed);

	HBoxContainer *content = memnew(HBoxContainer);
	content->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	content->set_alignment(BoxContainer::ALIGNMENT_CENTER);
	content->add_theme_constant_override("separation", 8);
	content->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);

	MenuIcon *ic = memnew(MenuIcon);
	ic->setup(MI_BACK, Color(0.95f, 0.74f, 0.32f), 19.0f);
	ic->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
	content->add_child(ic);

	Label *lbl = menu_label("Volver", 20, Color(0.96f, 0.95f, 0.92f), font);
	content->add_child(lbl);
	b->add_child(content);
	return b;
}

// Boton principal destacado ("Comenzar" en Crear Partida) con icono a la izquierda y texto centrado.
Button *primary_cta_button(const String &text, int icon, const Ref<Font> &font) {
	const Color bg(0.28f, 0.21f, 0.085f, 0.93f);
	const Color border(0.98f, 0.75f, 0.26f, 0.95f);
	const Color hot_bg(0.41f, 0.30f, 0.11f, 0.97f);
	const Color hot_border(1.0f, 0.84f, 0.40f, 1.0f);

	Button *b = memnew(Button);
	b->set_text(text);
	b->set_text_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	b->set_custom_minimum_size(Vector2(0, 56));
	b->add_theme_font_override("font", font);
	b->add_theme_font_size_override("font_size", 22);

	Ref<StyleBoxFlat> normal = chamfer_box(bg, border, 2, 8, 52, 6, 52, 6);
	normal->set_shadow_color(Color(1.0f, 0.68f, 0.16f, 0.26f));
	normal->set_shadow_size(9);
	Ref<StyleBoxFlat> hover = chamfer_box(hot_bg, hot_border, 2, 8, 52, 6, 52, 6);
	hover->set_shadow_color(Color(1.0f, 0.74f, 0.22f, 0.42f));
	hover->set_shadow_size(13);
	Ref<StyleBoxFlat> focus = chamfer_box(Color(hot_bg.r, hot_bg.g, hot_bg.b, 0.94f), hot_border, 2, 8, 52, 6, 52, 6);
	focus->set_shadow_color(Color(1.0f, 0.74f, 0.22f, 0.38f));
	focus->set_shadow_size(12);
	Ref<StyleBoxFlat> pressed = chamfer_box(hot_bg.lightened(0.14f), hot_border, 3, 8, 52, 6, 52, 6);

	b->add_theme_stylebox_override("normal", normal);
	b->add_theme_stylebox_override("hover", hover);
	b->add_theme_stylebox_override("focus", focus);
	b->add_theme_stylebox_override("pressed", pressed);
	b->add_theme_stylebox_override("hover_pressed", pressed);
	b->add_theme_color_override("font_color", Color(1.0f, 0.87f, 0.56f));
	b->add_theme_color_override("font_hover_color", Color(1.0f, 0.96f, 0.84f));
	b->add_theme_color_override("font_focus_color", Color(1.0f, 0.96f, 0.84f));
	b->add_theme_color_override("font_pressed_color", Color(1.0f, 1.0f, 0.95f));
	b->add_theme_color_override("font_outline_color", Color(0.15f, 0.08f, 0.02f, 0.85f));
	b->add_theme_constant_override("outline_size", 2);

	MenuIcon *ic = memnew(MenuIcon);
	ic->setup(icon, Color(1.0f, 0.78f, 0.30f), 22.0f);
	ic->set_hot_color(Color(1.0f, 0.92f, 0.62f));
	ic->set_position(Vector2(18, 17));
	b->add_child(ic);
	return b;
}

// Boton secundario oscuro pizarra con flecha de retorno a la izquierda y texto centrado ("Volver").
Button *secondary_back_button(const Ref<Font> &font) {
	const Color bg(0.105f, 0.145f, 0.185f, 0.90f);
	const Color border(0.42f, 0.50f, 0.58f, 0.82f);
	const Color hot_bg(0.26f, 0.21f, 0.11f, 0.94f);
	const Color hot_border(1.0f, 0.78f, 0.28f, 1.0f);

	Button *b = memnew(Button);
	b->set_text("Volver");
	b->set_text_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	b->set_custom_minimum_size(Vector2(0, 46));
	b->add_theme_font_override("font", font);
	b->add_theme_font_size_override("font_size", 19);

	Ref<StyleBoxFlat> normal = chamfer_box(bg, border, 2, 7, 46, 5, 46, 5);
	Ref<StyleBoxFlat> hover = chamfer_box(hot_bg, hot_border, 2, 7, 46, 5, 46, 5);
	hover->set_shadow_color(Color(1.0f, 0.72f, 0.2f, 0.3f));
	hover->set_shadow_size(8);
	Ref<StyleBoxFlat> focus = chamfer_box(Color(hot_bg.r, hot_bg.g, hot_bg.b, 0.88f), hot_border, 2, 7, 46, 5, 46, 5);
	Ref<StyleBoxFlat> pressed = chamfer_box(hot_bg.lightened(0.14f), hot_border, 3, 7, 46, 5, 46, 5);

	b->add_theme_stylebox_override("normal", normal);
	b->add_theme_stylebox_override("hover", hover);
	b->add_theme_stylebox_override("focus", focus);
	b->add_theme_stylebox_override("pressed", pressed);
	b->add_theme_stylebox_override("hover_pressed", pressed);
	b->add_theme_color_override("font_color", Color(0.92f, 0.94f, 0.97f));
	b->add_theme_color_override("font_hover_color", Color(1.0f, 0.96f, 0.86f));
	b->add_theme_color_override("font_focus_color", Color(1.0f, 0.96f, 0.86f));
	b->add_theme_color_override("font_pressed_color", Color(1.0f, 1.0f, 0.95f));

	MenuIcon *ic = memnew(MenuIcon);
	ic->setup(MI_BACK, Color(0.66f, 0.75f, 0.84f), 19.0f);
	ic->set_hot_color(Color(1.0f, 0.78f, 0.28f));
	ic->set_position(Vector2(18, 13));
	b->add_child(ic);
	return b;
}

} // namespace

void MainMenu::_ready() {
	if (in_editor()) {
		return;
	}
	GameData::setup_input();
	AudioManager::play_music(this, MUSIC_MENU);
	GameData &gd = GameData::get();

	set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	set_theme(ui::make_theme());

	const Ref<Font> font_title = title_display_font();
	const Ref<SystemFont> font_bold = menu_font(600);
	const Ref<SystemFont> font_text = menu_font(400);
	const Color amber(0.95f, 0.65f, 0.15f);
	const Color muted(0.78f, 0.8f, 0.84f);

	// --- Fondo: ilustracion + capa de oscurecido y brasas ---
	Ref<Texture2D> bg_tex = load_menu_texture(MENU_BACKGROUND_PATH);
	if (bg_tex.is_valid()) {
		TextureRect *bg = memnew(TextureRect);
		bg->set_texture(bg_tex);
		bg->set_expand_mode(TextureRect::EXPAND_IGNORE_SIZE);
		bg->set_stretch_mode(TextureRect::STRETCH_KEEP_ASPECT_COVERED);
		bg->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
		bg->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
		add_child(bg);
	} else {
		ColorRect *bg = memnew(ColorRect);
		bg->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
		bg->set_material(mu::shader_material(SHADER_MENU_FALLBACK));
		bg->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
		add_child(bg);
	}
	ColorRect *overlay = memnew(ColorRect);
	overlay->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	overlay->set_material(mu::shader_material(SHADER_MENU_OVERLAY));
	overlay->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	add_child(overlay);

	// --- Columna izquierda abierta (como en el diseno, sin tapar las rocas del fondo) ---
	const float margin = 26.0f;
	const float panel_w = 486.0f;

	PanelContainer *panel = memnew(PanelContainer);
	panel->add_theme_stylebox_override("panel",
			chamfer_box(Color(0, 0, 0, 0), Color(0, 0, 0, 0), 0, 0, 28, 22, 16, 20));
	panel->set_anchor(SIDE_LEFT, 0.0f);
	panel->set_anchor(SIDE_RIGHT, 0.0f);
	panel->set_anchor(SIDE_TOP, 0.0f);
	panel->set_anchor(SIDE_BOTTOM, 1.0f);
	panel->set_offset(SIDE_LEFT, margin);
	panel->set_offset(SIDE_RIGHT, margin + panel_w);
	panel->set_offset(SIDE_TOP, margin);
	panel->set_offset(SIDE_BOTTOM, -margin);
	add_child(panel);

	VBoxContainer *v = memnew(VBoxContainer);
	v->add_theme_constant_override("separation", 0);
	panel->add_child(v);

	// Titulo ancho en dos lineas con contorno ambar, degradado metalico y brillo.
	Ref<ShaderMaterial> title_mat = mu::shader_material(SHADER_TITLE);
	title_mat->set_shader_parameter("text_height", 86.0f);
	for (const char *word : { "C\xC3\x93" "DIGO", "CR\xC3\x8D" "TICO" }) {
		Label *t = menu_label(U8(word), 66, Color(0.91f, 0.92f, 0.95f), font_title);
		t->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
		t->add_theme_color_override("font_outline_color", Color(0.62f, 0.36f, 0.07f));
		t->add_theme_constant_override("outline_size", 9);
		t->add_theme_color_override("font_shadow_color", Color(1.0f, 0.58f, 0.12f, 0.42f));
		t->add_theme_constant_override("shadow_offset_x", 0);
		t->add_theme_constant_override("shadow_offset_y", 0);
		t->add_theme_constant_override("shadow_outline_size", 22);
		t->add_theme_constant_override("line_spacing", -8);
		t->set_custom_minimum_size(Vector2(0, 78));
		t->set_material(title_mat);
		v->add_child(t);
	}

	// Subtitulo enmarcado.
	Control *gap_title = memnew(Control);
	gap_title->set_custom_minimum_size(Vector2(0, 10));
	v->add_child(gap_title);
	PanelContainer *subtitle_box = memnew(PanelContainer);
	subtitle_box->add_theme_stylebox_override("panel",
			chamfer_box(Color(0.06f, 0.05f, 0.03f, 0.8f), Color(0.95f, 0.65f, 0.15f, 0.75f), 1, 6, 12, 5, 12, 5));
	Label *subtitle = menu_label("ARENA SURVIVOR INCREMENTAL - 3D", 16, Color(0.92f, 0.9f, 0.84f), font_bold);
	subtitle->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	subtitle_box->add_child(subtitle);
	v->add_child(subtitle_box);

	Control *spacer_a = memnew(Control);
	spacer_a->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	spacer_a->set_custom_minimum_size(Vector2(0, 18));
	v->add_child(spacer_a);

	// --- Botones (misma funcionalidad que antes) ---
	VBoxContainer *buttons = memnew(VBoxContainer);
	buttons->add_theme_constant_override("separation", 12);
	v->add_child(buttons);

	Button *start = menu_button("Crear partida", MI_CROSSHAIR, false, font_bold);
	start->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_register));
	buttons->add_child(start);

	Button *load = menu_button("Cargar partida", MI_SAVE, false, font_bold);
	load->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_load_game));
	buttons->add_child(load);

	Button *ranking = menu_button("Ver ranking", MI_TROPHY, false, font_bold);
	ranking->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_ranking));
	buttons->add_child(ranking);

	Button *quit = menu_button("Salir", MI_POWER, true, font_bold);
	quit->connect("pressed", callable_mp(this, &MainMenu::on_quit));
	buttons->add_child(quit);

	Control *spacer_b = memnew(Control);
	spacer_b->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	spacer_b->set_custom_minimum_size(Vector2(0, 18));
	v->add_child(spacer_b);

	// --- Historial de combate (datos reales de la partida activa) ---
	PanelContainer *history = memnew(PanelContainer);
	history->add_theme_stylebox_override("panel",
			chamfer_box(Color(0.06f, 0.05f, 0.035f, 0.85f), Color(0.95f, 0.65f, 0.15f, 0.7f), 1, 6, 12, 8, 12, 9));
	VBoxContainer *hv = memnew(VBoxContainer);
	hv->add_theme_constant_override("separation", 6);
	history->add_child(hv);

	HBoxContainer *hh = memnew(HBoxContainer);
	hh->add_theme_constant_override("separation", 8);
	MenuIcon *shield = memnew(MenuIcon);
	shield->setup(MI_SHIELD, amber, 18.0f);
	shield->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
	hh->add_child(shield);
	String history_title = String("HISTORIAL DE COMBATE");
	if (!gd.player_name.strip_edges().is_empty()) {
		history_title += String("  ") + U8("\xC2\xB7") + String("  ") + gd.player_name.strip_edges().to_upper();
	}
	Label *htitle = menu_label(history_title, 15, amber, font_bold);
	htitle->set_text_overrun_behavior(TextServer::OVERRUN_TRIM_ELLIPSIS);
	htitle->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	hh->add_child(htitle);
	hv->add_child(hh);

	ColorRect *hline = memnew(ColorRect);
	hline->set_color(Color(0.95f, 0.65f, 0.15f, 0.35f));
	hline->set_custom_minimum_size(Vector2(0, 1));
	hv->add_child(hline);

	HBoxContainer *stats = memnew(HBoxContainer);
	stats->add_theme_constant_override("separation", 8);
	stats->add_child(icon_stat(MI_STAR, String("Mejor puntaje: ") + String::num_int64(gd.best_score), amber, font_text));
	stats->add_child(memnew(VSeparator));
	stats->add_child(icon_stat(MI_CLOCK, U8("R\xC3\xA9" "cord: ") + GameData::format_time(gd.best_time), amber, font_text));
	stats->add_child(memnew(VSeparator));
	stats->add_child(icon_stat(MI_SKULL, String::num_int64(gd.best_kills) + String(" bajas"), amber, font_text));
	hv->add_child(stats);
	v->add_child(history);

	Control *gap_controls = memnew(Control);
	gap_controls->set_custom_minimum_size(Vector2(0, 12));
	v->add_child(gap_controls);

	// --- Controles ---
	PanelContainer *controls = memnew(PanelContainer);
	controls->add_theme_stylebox_override("panel",
			chamfer_box(Color(0.04f, 0.045f, 0.06f, 0.82f), Color(0.5f, 0.55f, 0.62f, 0.55f), 1, 6, 12, 6, 12, 7));
	VBoxContainer *cv = memnew(VBoxContainer);
	cv->add_theme_constant_override("separation", 2);
	controls->add_child(cv);
	cv->add_child(menu_label("CONTROLES:", 13, Color(0.92f, 0.92f, 0.95f), font_bold));
	const String dot = U8("  \xE2\x80\xA2  ");
	Label *keys = menu_label(String("WASD: moverse") + dot + String("ESPACIO: impulso") + dot + String("X: granada") + dot +
					String("ESC: pausa") + dot + U8("Disparo autom\xC3\xA1tico"),
			13, muted, font_text);
	keys->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	cv->add_child(keys);
	v->add_child(controls);

	// --- Marco decorativo HUD por encima del panel ---
	MenuFrame *frame = memnew(MenuFrame);
	frame->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	frame->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	frame->panel = panel;
	add_child(frame);

	// Entrada suave del panel.
	panel->set_modulate(Color(1, 1, 1, 0));
	frame->set_modulate(Color(1, 1, 1, 0));
	Ref<Tween> tw = create_tween();
	tw->set_parallel(true);
	tw->tween_property(panel, "modulate:a", 1.0, 0.45);
	tw->tween_property(frame, "modulate:a", 1.0, 0.6);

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

	set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	set_theme(ui::make_theme());

	const Ref<Font> font_header = title_display_font();
	const Ref<SystemFont> font_bold = menu_font(600);
	const Ref<SystemFont> font_text = menu_font(400);

	// --- Fondo ilustrado de arena agrietada + vineta y brasas ---
	Ref<Texture2D> bg_tex = load_menu_texture(LOAD_BACKGROUND_PATH);
	if (!bg_tex.is_valid()) {
		bg_tex = load_menu_texture(MENU_BACKGROUND_PATH);
	}
	if (bg_tex.is_valid()) {
		TextureRect *bg = memnew(TextureRect);
		bg->set_texture(bg_tex);
		bg->set_expand_mode(TextureRect::EXPAND_IGNORE_SIZE);
		bg->set_stretch_mode(TextureRect::STRETCH_KEEP_ASPECT_COVERED);
		bg->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
		bg->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
		add_child(bg);
	} else {
		ColorRect *bg = memnew(ColorRect);
		bg->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
		bg->set_material(mu::shader_material(SHADER_MENU_FALLBACK));
		bg->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
		add_child(bg);
	}

	ColorRect *overlay = memnew(ColorRect);
	overlay->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	overlay->set_material(mu::shader_material(SHADER_MODAL_OVERLAY));
	overlay->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	add_child(overlay);

	// --- Contenedor central del modal HUD ---
	CenterContainer *center = memnew(CenterContainer);
	center->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	add_child(center);

	PanelContainer *panel = memnew(PanelContainer);
	panel->set_custom_minimum_size(Vector2(616, 566));
	panel->add_theme_stylebox_override("panel",
			chamfer_box(Color(0.035f, 0.055f, 0.075f, 0.90f), Color(0.24f, 0.36f, 0.44f, 0.45f), 1, 22, 34, 22, 30, 22));
	center->add_child(panel);

	VBoxContainer *v = memnew(VBoxContainer);
	v->add_theme_constant_override("separation", 0);
	panel->add_child(v);

	// Titulo brillante "CARGAR PARTIDA"
	Label *title = menu_label("CARGAR PARTIDA", 36, Color(1.0f, 0.80f, 0.36f), font_header);
	title->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	title->add_theme_color_override("font_outline_color", Color(0.45f, 0.24f, 0.04f, 0.95f));
	title->add_theme_constant_override("outline_size", 5);
	title->add_theme_color_override("font_shadow_color", Color(1.0f, 0.56f, 0.10f, 0.50f));
	title->add_theme_constant_override("shadow_offset_x", 0);
	title->add_theme_constant_override("shadow_offset_y", 0);
	title->add_theme_constant_override("shadow_outline_size", 18);
	title->set_custom_minimum_size(Vector2(0, 48));
	v->add_child(title);

	// Espacio para la linea divisoria tecnica dorada dibujada por MenuFrame
	Control *div_gap = memnew(Control);
	div_gap->set_custom_minimum_size(Vector2(0, 22));
	div_gap->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	v->add_child(div_gap);

	Label *subtitle = menu_label("Elige un progreso guardado", 16, Color(0.76f, 0.80f, 0.85f), font_text);
	subtitle->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	v->add_child(subtitle);

	error_label = menu_label("", 14, ui::RED, font_bold);
	error_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	error_label->set_visible(false);
	v->add_child(error_label);

	Control *top_gap = memnew(Control);
	top_gap->set_custom_minimum_size(Vector2(0, 14));
	v->add_child(top_gap);

	delete_dialog = memnew(ConfirmationDialog);
	delete_dialog->set_title("Eliminar partida");
	delete_dialog->set_ok_button_text("Eliminar");
	delete_dialog->set_cancel_button_text("Cancelar");
	delete_dialog->connect("confirmed", callable_mp(this, &LoadGameScreen::on_delete_confirmed));
	add_child(delete_dialog);

	// --- Lista desplazable de partidas guardadas ---
	ScrollContainer *scroll = memnew(ScrollContainer);
	scroll->set_horizontal_scroll_mode(ScrollContainer::SCROLL_MODE_DISABLED);
	scroll->set_vertical_scroll_mode(ScrollContainer::SCROLL_MODE_AUTO);
	scroll->set_follow_focus(true);
	scroll->set_custom_minimum_size(Vector2(0, 338));
	scroll->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	if (VScrollBar *vsb = scroll->get_v_scroll_bar()) {
		vsb->set_custom_minimum_size(Vector2(6, 0));
		vsb->add_theme_stylebox_override("scroll", chamfer_box(Color(0.08f, 0.11f, 0.14f, 0.7f), Color(0, 0, 0, 0), 0, 2, 0, 0, 0, 0));
		vsb->add_theme_stylebox_override("grabber", chamfer_box(Color(0.55f, 0.66f, 0.74f, 0.8f), Color(0, 0, 0, 0), 0, 2, 0, 0, 0, 0));
		vsb->add_theme_stylebox_override("grabber_highlight", chamfer_box(Color(1.0f, 0.78f, 0.30f, 0.95f), Color(0, 0, 0, 0), 0, 2, 0, 0, 0, 0));
		vsb->add_theme_stylebox_override("grabber_pressed", chamfer_box(Color(1.0f, 0.85f, 0.45f, 1.0f), Color(0, 0, 0, 0), 0, 2, 0, 0, 0, 0));
	}
	v->add_child(scroll);

	MarginContainer *list_pad = memnew(MarginContainer);
	list_pad->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	list_pad->add_theme_constant_override("margin_right", 6);
	scroll->add_child(list_pad);

	VBoxContainer *slots_box = memnew(VBoxContainer);
	slots_box->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	slots_box->add_theme_constant_override("separation", 10);
	list_pad->add_child(slots_box);

	Button *first_save = nullptr;
	if (gd.save_slots.empty()) {
		PanelContainer *empty_card = memnew(PanelContainer);
		empty_card->add_theme_stylebox_override("panel",
				chamfer_box(Color(0.07f, 0.10f, 0.13f, 0.82f), Color(0.35f, 0.45f, 0.54f, 0.6f), 1, 8, 20, 28, 20, 28));
		Label *empty_lbl = menu_label("No hay partidas guardadas.\nCrea una partida para comenzar.", 18, Color(0.78f, 0.82f, 0.87f), font_text);
		empty_lbl->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
		empty_card->add_child(empty_lbl);
		slots_box->add_child(empty_card);
	} else {
		for (const SaveSlot &slot : gd.save_slots) {
			HBoxContainer *row = memnew(HBoxContainer);
			row->set_h_size_flags(Control::SIZE_EXPAND_FILL);
			row->add_theme_constant_override("separation", 10);

			String label = slot.name + String(" - Partida ") + slot.id;
			Button *load = load_slot_button(label, font_bold);
			load->connect("pressed", callable_mp(this, &LoadGameScreen::on_load).bind(slot.id));
			row->add_child(load);

			Button *remove = delete_slot_button(font_bold);
			remove->connect("pressed", callable_mp(this, &LoadGameScreen::on_delete_pressed).bind(slot.id, slot.name));
			row->add_child(remove);

			slots_box->add_child(row);
			if (first_save == nullptr) {
				first_save = load;
			}
		}
	}

	Control *bottom_gap = memnew(Control);
	bottom_gap->set_custom_minimum_size(Vector2(0, 14));
	v->add_child(bottom_gap);

	Button *back = back_modal_button(font_bold);
	back->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_menu));
	v->add_child(back);

	// --- Marco blindado HUD alrededor del modal ---
	MenuFrame *frame = memnew(MenuFrame);
	frame->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	frame->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	frame->panel = panel;
	frame->mode = MF_MODAL_BOX;
	frame->header_divider_offset = 78.0f;
	frame->draw_screen_reticle = true;
	add_child(frame);

	panel->set_modulate(Color(1, 1, 1, 0));
	frame->set_modulate(Color(1, 1, 1, 0));
	Ref<Tween> tw = create_tween();
	tw->set_parallel(true);
	tw->tween_property(panel, "modulate:a", 1.0, 0.35);
	tw->tween_property(frame, "modulate:a", 1.0, 0.5);

	(first_save != nullptr ? first_save : back)->grab_focus();
}

void LoadGameScreen::on_load(const String &id) {
	if (GameData::get().load_save_slot(id)) {
		go_game();
	} else if (error_label != nullptr) {
		error_label->set_text("No se pudo cargar esa partida.");
		error_label->set_visible(true);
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
		error_label->set_visible(true);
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

	set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	set_theme(ui::make_theme());

	const Ref<Font> font_header = title_display_font();
	const Ref<SystemFont> font_bold = menu_font(600);
	const Ref<SystemFont> font_text = menu_font(400);

	// --- Fondo ilustrado de arena agrietada + vineta y brasas ---
	Ref<Texture2D> bg_tex = load_menu_texture(LOAD_BACKGROUND_PATH);
	if (!bg_tex.is_valid()) {
		bg_tex = load_menu_texture(MENU_BACKGROUND_PATH);
	}
	if (bg_tex.is_valid()) {
		TextureRect *bg = memnew(TextureRect);
		bg->set_texture(bg_tex);
		bg->set_expand_mode(TextureRect::EXPAND_IGNORE_SIZE);
		bg->set_stretch_mode(TextureRect::STRETCH_KEEP_ASPECT_COVERED);
		bg->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
		bg->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
		add_child(bg);
	} else {
		ColorRect *bg = memnew(ColorRect);
		bg->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
		bg->set_material(mu::shader_material(SHADER_MENU_FALLBACK));
		bg->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
		add_child(bg);
	}

	ColorRect *overlay = memnew(ColorRect);
	overlay->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	overlay->set_material(mu::shader_material(SHADER_MODAL_OVERLAY));
	overlay->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	add_child(overlay);

	// --- Ventana modal HUD centrada ---
	CenterContainer *center = memnew(CenterContainer);
	center->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	add_child(center);

	PanelContainer *panel = memnew(PanelContainer);
	panel->set_custom_minimum_size(Vector2(564, 0));
	panel->add_theme_stylebox_override("panel",
			chamfer_box(Color(0.055f, 0.075f, 0.10f, 0.91f), Color(0.28f, 0.39f, 0.48f, 0.45f), 1, 22, 42, 26, 42, 28));
	center->add_child(panel);

	VBoxContainer *v = memnew(VBoxContainer);
	v->add_theme_constant_override("separation", 0);
	panel->add_child(v);

	// Titulo "CREAR PARTIDA"
	Label *title = menu_label("CREAR PARTIDA", 36, Color(1.0f, 0.80f, 0.35f), font_header);
	title->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	title->add_theme_color_override("font_outline_color", Color(0.42f, 0.22f, 0.04f, 0.95f));
	title->add_theme_constant_override("outline_size", 5);
	title->add_theme_color_override("font_shadow_color", Color(1.0f, 0.56f, 0.10f, 0.48f));
	title->add_theme_constant_override("shadow_offset_x", 0);
	title->add_theme_constant_override("shadow_offset_y", 0);
	title->add_theme_constant_override("shadow_outline_size", 18);
	title->set_custom_minimum_size(Vector2(0, 48));
	v->add_child(title);

	// Espacio para la linea divisoria tecnica dorada dibujada por MenuFrame
	Control *div_gap = memnew(Control);
	div_gap->set_custom_minimum_size(Vector2(0, 24));
	div_gap->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	v->add_child(div_gap);

	Label *subtitle = menu_label(
			U8("Escribe un nombre o alias para esta partida.\nSu progreso se guardar\xC3\xA1 por separado."),
			15, Color(0.80f, 0.84f, 0.89f), font_text);
	subtitle->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	v->add_child(subtitle);

	Control *gap_input = memnew(Control);
	gap_input->set_custom_minimum_size(Vector2(0, 18));
	v->add_child(gap_input);

	// --- Campo de entrada con icono de credencial a la izquierda ---
	name_edit = memnew(LineEdit);
	name_edit->set_placeholder("Nombre, equipo o alias");
	name_edit->set_max_length(16);
	name_edit->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	name_edit->set_custom_minimum_size(Vector2(0, 58));
	name_edit->add_theme_font_override("font", font_text);
	name_edit->add_theme_font_size_override("font_size", 23);
	name_edit->set_caret_blink_enabled(true);
	name_edit->set_text("");

	Ref<StyleBoxFlat> edit_normal = chamfer_box(
			Color(0.025f, 0.035f, 0.05f, 0.95f), Color(0.76f, 0.56f, 0.22f, 0.85f), 2, 7, 54, 8, 54, 8);
	Ref<StyleBoxFlat> edit_focus = chamfer_box(
			Color(0.03f, 0.04f, 0.06f, 0.97f), Color(1.0f, 0.76f, 0.28f, 1.0f), 2, 7, 54, 8, 54, 8);
	edit_focus->set_shadow_color(Color(1.0f, 0.68f, 0.16f, 0.28f));
	edit_focus->set_shadow_size(9);
	name_edit->add_theme_stylebox_override("normal", edit_normal);
	name_edit->add_theme_stylebox_override("focus", edit_focus);
	name_edit->add_theme_color_override("font_color", Color(0.95f, 0.96f, 0.98f));
	name_edit->add_theme_color_override("font_placeholder_color", Color(0.70f, 0.74f, 0.79f));
	name_edit->add_theme_color_override("caret_color", Color(1.0f, 0.78f, 0.28f));
	name_edit->add_theme_color_override("selection_color", Color(0.95f, 0.65f, 0.15f, 0.35f));
	name_edit->connect("text_submitted", callable_mp(this, &RegisterScreen::on_submitted));

	MenuIcon *id_icon = memnew(MenuIcon);
	id_icon->setup(MI_ID_CARD, Color(0.90f, 0.69f, 0.30f), 24.0f);
	id_icon->set_position(Vector2(17, 17));
	name_edit->add_child(id_icon);
	v->add_child(name_edit);

	// Espacio fijo entre el campo y "Comenzar" (tambien aloja errores de validacion sin mover botones).
	error_label = menu_label(" ", 14, ui::RED, font_bold);
	error_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	error_label->set_custom_minimum_size(Vector2(0, 22));
	v->add_child(error_label);

	// --- Boton principal "Comenzar" ---
	Button *start = primary_cta_button("Comenzar", MI_PLAY_FRAME, font_bold);
	start->connect("pressed", callable_mp(this, &RegisterScreen::on_start));
	v->add_child(start);

	Control *gap_back = memnew(Control);
	gap_back->set_custom_minimum_size(Vector2(0, 14));
	v->add_child(gap_back);

	overwrite_dialog = memnew(ConfirmationDialog);
	overwrite_dialog->set_title("Sobrescribir partida");
	overwrite_dialog->set_ok_button_text("Sobrescribir");
	overwrite_dialog->set_cancel_button_text("Cancelar");
	overwrite_dialog->connect("confirmed", callable_mp(this, &RegisterScreen::on_overwrite_confirmed));
	add_child(overwrite_dialog);

	// --- Boton secundario "Volver" ---
	Button *back = secondary_back_button(font_bold);
	back->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_menu));
	v->add_child(back);

	// --- Marco blindado HUD + escuadras exteriores en campo y boton principal ---
	MenuFrame *frame = memnew(MenuFrame);
	frame->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	frame->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	frame->panel = panel;
	frame->accent_box = name_edit;
	frame->cta_box = start;
	frame->mode = MF_MODAL_BOX;
	frame->header_divider_offset = 80.0f;
	frame->draw_screen_reticle = true;
	add_child(frame);

	panel->set_modulate(Color(1, 1, 1, 0));
	frame->set_modulate(Color(1, 1, 1, 0));
	Ref<Tween> tw = create_tween();
	tw->set_parallel(true);
	tw->tween_property(panel, "modulate:a", 1.0, 0.35);
	tw->tween_property(frame, "modulate:a", 1.0, 0.5);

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
		float min_width, HorizontalAlignment align, const Ref<Font> &font, bool expand = false) {
	Label *l = menu_label(text, font_size, color, font);
	// Importante: desactivar autowrap evita que en Godot 4 colapsen las columnas.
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

void RankingScreen::_ready() {
	if (in_editor()) {
		return;
	}
	GameData::setup_input();
	AudioManager::play_music(this, MUSIC_MENU);
	back_scene = SCENE_MENU;
	const GameData &gd = GameData::get();

	set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	set_theme(ui::make_theme());

	const Ref<Font> font_header = title_display_font();
	const Ref<SystemFont> font_bold = menu_font(600);
	const Ref<SystemFont> font_text = menu_font(400);

	// --- Fondo ilustrado de arena agrietada + vineta y brasas ---
	Ref<Texture2D> bg_tex = load_menu_texture(LOAD_BACKGROUND_PATH);
	if (!bg_tex.is_valid()) {
		bg_tex = load_menu_texture(MENU_BACKGROUND_PATH);
	}
	if (bg_tex.is_valid()) {
		TextureRect *bg = memnew(TextureRect);
		bg->set_texture(bg_tex);
		bg->set_expand_mode(TextureRect::EXPAND_IGNORE_SIZE);
		bg->set_stretch_mode(TextureRect::STRETCH_KEEP_ASPECT_COVERED);
		bg->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
		bg->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
		add_child(bg);
	} else {
		ColorRect *bg = memnew(ColorRect);
		bg->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
		bg->set_material(mu::shader_material(SHADER_MENU_FALLBACK));
		bg->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
		add_child(bg);
	}

	ColorRect *overlay = memnew(ColorRect);
	overlay->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	overlay->set_material(mu::shader_material(SHADER_MODAL_OVERLAY));
	overlay->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	add_child(overlay);

	// --- Ventana modal HUD ancha para la tabla de clasificacion ---
	CenterContainer *center = memnew(CenterContainer);
	center->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	add_child(center);

	PanelContainer *panel = memnew(PanelContainer);
	panel->set_custom_minimum_size(Vector2(856, 0));
	panel->add_theme_stylebox_override("panel",
			chamfer_box(Color(0.045f, 0.065f, 0.09f, 0.91f), Color(0.26f, 0.38f, 0.46f, 0.45f), 1, 22, 34, 24, 34, 24));
	center->add_child(panel);

	VBoxContainer *v = memnew(VBoxContainer);
	v->add_theme_constant_override("separation", 0);
	panel->add_child(v);

	// Titulo "TABLA DE CLASIFICACION" flanqueado por alas doradas en MenuFrame (MF_LEADERBOARD)
	Label *title = menu_label(U8("TABLA DE CLASIFICACI\xC3\x93N"), 32, Color(1.0f, 0.80f, 0.35f), font_header);
	title->set_autowrap_mode(TextServer::AUTOWRAP_OFF);
	title->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	title->add_theme_color_override("font_outline_color", Color(0.42f, 0.22f, 0.04f, 0.95f));
	title->add_theme_constant_override("outline_size", 5);
	title->add_theme_color_override("font_shadow_color", Color(1.0f, 0.56f, 0.10f, 0.48f));
	title->add_theme_constant_override("shadow_offset_x", 0);
	title->add_theme_constant_override("shadow_offset_y", 0);
	title->add_theme_constant_override("shadow_outline_size", 18);
	title->set_custom_minimum_size(Vector2(0, 44));
	v->add_child(title);

	Control *gap_sub = memnew(Control);
	gap_sub->set_custom_minimum_size(Vector2(0, 4));
	v->add_child(gap_sub);

	Label *subtitle = menu_label("Los 10 mejores soldados registrados", 15, Color(0.84f, 0.88f, 0.92f), font_text);
	subtitle->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	v->add_child(subtitle);

	Control *gap_stats = memnew(Control);
	gap_stats->set_custom_minimum_size(Vector2(0, 10));
	v->add_child(gap_stats);

	// DeSiGNAR: find_player_stats consulta el HashMap construido en GameData.
	if (const PlayerStats *stats = gd.find_player_stats(gd.player_name)) {
		PanelContainer *stats_card = memnew(PanelContainer);
		stats_card->add_theme_stylebox_override("panel",
				chamfer_box(Color(0.055f, 0.145f, 0.20f, 0.84f), Color(0.24f, 0.68f, 0.88f, 0.72f), 1, 6, 16, 7, 16, 7));
		Label *stats_lbl = menu_label(
				String("Jugador activo: ") + gd.player_name +
						String("   |   Partidas: ") + String::num_int64(stats->games_played) +
						U8("   |   R\xC3\xA9" "cord: ") + String::num_int64(stats->best_score) +
						String("   |   Bajas totales: ") + String::num_int64(stats->total_kills),
				15, Color(0.52f, 0.88f, 1.0f), font_bold);
		stats_lbl->set_autowrap_mode(TextServer::AUTOWRAP_OFF);
		stats_lbl->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
		stats_card->add_child(stats_lbl);
		v->add_child(stats_card);

		Control *gap_after_stats = memnew(Control);
		gap_after_stats->set_custom_minimum_size(Vector2(0, 10));
		v->add_child(gap_after_stats);
	}

	if (gd.ranking.empty()) {
		PanelContainer *empty_card = memnew(PanelContainer);
		empty_card->set_custom_minimum_size(Vector2(0, 180));
		empty_card->add_theme_stylebox_override("panel",
				chamfer_box(Color(0.065f, 0.09f, 0.12f, 0.82f), Color(0.32f, 0.42f, 0.52f, 0.55f), 1, 8, 22, 28, 22, 28));
		Label *empty_lbl = menu_label(
				U8("Todav\xC3\xAD" "a no hay partidas registradas.\nCrea una partida y sobrevive para inaugurar el ranking."),
				18, Color(0.80f, 0.84f, 0.89f), font_text);
		empty_lbl->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
		empty_lbl->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
		empty_card->add_child(empty_lbl);
		v->add_child(empty_card);
	} else {
		static const float COL_W[6] = { 68.0f, 236.0f, 118.0f, 94.0f, 82.0f, 96.0f };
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
		table->add_theme_constant_override("separation", 6);
		v->add_child(table);

		// Encabezado de columnas con anchos fijos para alineacion exacta.
		PanelContainer *hdr_panel = memnew(PanelContainer);
		hdr_panel->add_theme_stylebox_override("panel",
				chamfer_box(Color(0.085f, 0.115f, 0.145f, 0.88f), Color(0.42f, 0.48f, 0.54f, 0.45f), 1, 5, 16, 6, 16, 6));
		HBoxContainer *hdr_row = memnew(HBoxContainer);
		hdr_row->add_theme_constant_override("separation", 12);
		for (int c = 0; c < 6; c++) {
			hdr_row->add_child(ranking_cell(HEADERS[c], 14, Color(0.95f, 0.73f, 0.28f), COL_W[c], COL_ALIGN[c], font_bold, c == 1));
		}
		hdr_panel->add_child(hdr_row);
		table->add_child(hdr_panel);

		const int highlight = gd.last_run.valid ? gd.last_run.rank - 1 : -1;
		const int rows = std::min(10, int(gd.ranking.size()));

		// Si hay mas de 6 filas, un ScrollContainer compacto evita desbordar 720p.
		VBoxContainer *rows_box = memnew(VBoxContainer);
		rows_box->set_h_size_flags(Control::SIZE_EXPAND_FILL);
		rows_box->add_theme_constant_override("separation", 6);
		if (rows > 6) {
			ScrollContainer *scroll = memnew(ScrollContainer);
			scroll->set_horizontal_scroll_mode(ScrollContainer::SCROLL_MODE_DISABLED);
			scroll->set_vertical_scroll_mode(ScrollContainer::SCROLL_MODE_AUTO);
			scroll->set_custom_minimum_size(Vector2(0, 278));
			if (VScrollBar *vsb = scroll->get_v_scroll_bar()) {
				vsb->set_custom_minimum_size(Vector2(6, 0));
				vsb->add_theme_stylebox_override("scroll", chamfer_box(Color(0.08f, 0.11f, 0.14f, 0.7f), Color(0, 0, 0, 0), 0, 2, 0, 0, 0, 0));
				vsb->add_theme_stylebox_override("grabber", chamfer_box(Color(0.55f, 0.66f, 0.74f, 0.8f), Color(0, 0, 0, 0), 0, 2, 0, 0, 0, 0));
				vsb->add_theme_stylebox_override("grabber_highlight", chamfer_box(Color(1.0f, 0.78f, 0.30f, 0.95f), Color(0, 0, 0, 0), 0, 2, 0, 0, 0, 0));
			}
			scroll->add_child(rows_box);
			table->add_child(scroll);
		} else {
			table->add_child(rows_box);
		}

		for (int i = 0; i < rows; i++) {
			const RankEntry &e = gd.ranking[i];
			Color text_col(0.93f, 0.95f, 0.98f);
			Color score_col(1.0f, 0.74f, 0.25f);
			Color row_bg = (i % 2 == 1) ? Color(0.07f, 0.09f, 0.12f, 0.78f) : Color(0.055f, 0.075f, 0.10f, 0.70f);
			Color row_border(0.22f, 0.28f, 0.35f, 0.42f);
			Color glow_col(0, 0, 0, 0);
			int border_w = 1;
			int glow_sz = 0;

			if (i == 0) {
				// #1 Oro brillante con estrella
				text_col = Color(1.0f, 0.93f, 0.60f);
				score_col = Color(1.0f, 0.92f, 0.52f);
				row_bg = Color(0.26f, 0.20f, 0.06f, 0.86f);
				row_border = Color(1.0f, 0.80f, 0.26f, 0.96f);
				glow_col = Color(1.0f, 0.74f, 0.18f, 0.28f);
				border_w = 2;
				glow_sz = 8;
			} else if (i == 1) {
				// #2 Plata / hielo metalico brillante
				text_col = Color(0.94f, 0.97f, 1.0f);
				score_col = Color(1.0f, 0.78f, 0.28f);
				row_bg = Color(0.17f, 0.22f, 0.28f, 0.88f);
				row_border = Color(0.70f, 0.86f, 1.0f, 0.94f);
				glow_col = Color(0.55f, 0.80f, 1.0f, 0.26f);
				border_w = 2;
				glow_sz = 8;
			} else if (i == 2) {
				// #3 Bronce / cobre
				text_col = Color(0.98f, 0.83f, 0.67f);
				score_col = Color(0.98f, 0.76f, 0.44f);
				row_bg = Color(0.24f, 0.14f, 0.08f, 0.86f);
				row_border = Color(0.88f, 0.55f, 0.30f, 0.90f);
				glow_col = Color(0.90f, 0.50f, 0.22f, 0.20f);
				border_w = 2;
				glow_sz = 5;
			} else if (i == highlight) {
				text_col = Color(0.55f, 1.0f, 0.72f);
				score_col = Color(0.55f, 1.0f, 0.72f);
				row_bg = Color(0.06f, 0.22f, 0.14f, 0.82f);
				row_border = Color(0.35f, 0.95f, 0.58f, 0.85f);
				border_w = 2;
			}

			const int font_sz = i < 3 ? 19 : 17;
			const Ref<Font> &row_font = i < 3 ? Ref<Font>(font_bold) : Ref<Font>(font_text);
			const String pos_text = String("#") + String::num_int64(i + 1);
			const String cells[6] = {
				pos_text,
				e.name,
				String::num_int64(e.score),
				String::num_int64(e.kills),
				String::num_int64(e.level),
				GameData::format_time(e.time),
			};

			Ref<StyleBoxFlat> rs = chamfer_box(row_bg, row_border, border_w, 6, 16, 7, 16, 7);
			if (glow_sz > 0) {
				rs->set_shadow_color(glow_col);
				rs->set_shadow_size(glow_sz);
			}
			PanelContainer *row_panel = memnew(PanelContainer);
			row_panel->add_theme_stylebox_override("panel", rs);
			HBoxContainer *row = memnew(HBoxContainer);
			row->add_theme_constant_override("separation", 12);

			// Celda POS: en #1 incluye la estrella dorada ★ junto a #1
			if (i == 0) {
				HBoxContainer *pos_box = memnew(HBoxContainer);
				pos_box->set_custom_minimum_size(Vector2(COL_W[0], 0));
				pos_box->set_alignment(BoxContainer::ALIGNMENT_CENTER);
				pos_box->add_theme_constant_override("separation", 5);
				MenuIcon *star = memnew(MenuIcon);
				star->setup(MI_STAR, Color(1.0f, 0.84f, 0.28f), 15.0f);
				star->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
				pos_box->add_child(star);
				Label *p_lbl = menu_label(pos_text, font_sz, text_col, row_font);
				p_lbl->set_autowrap_mode(TextServer::AUTOWRAP_OFF);
				pos_box->add_child(p_lbl);
				row->add_child(pos_box);
			} else {
				row->add_child(ranking_cell(cells[0], font_sz, text_col, COL_W[0], COL_ALIGN[0], row_font, false));
			}

			for (int c = 1; c < 6; c++) {
				const Color cell_col = (c == 2) ? score_col : (c >= 3 && i >= 3 && i != highlight ? Color(0.84f, 0.87f, 0.91f) : text_col);
				const Ref<Font> &cf = (c == 1 || c == 2 || i < 3) ? Ref<Font>(font_bold) : Ref<Font>(font_text);
				row->add_child(ranking_cell(cells[c], font_sz, cell_col, COL_W[c], COL_ALIGN[c], cf, c == 1));
			}
			row_panel->add_child(row);
			rows_box->add_child(row_panel);
		}

		if (highlight >= 10) {
			Control *gap_extra = memnew(Control);
			gap_extra->set_custom_minimum_size(Vector2(0, 6));
			v->add_child(gap_extra);
			Label *extra = menu_label(
					U8("Tu \xC3\xBAltima partida qued\xC3\xB3 en la posici\xC3\xB3n #") + String::num_int64(highlight + 1),
					15, Color(0.45f, 0.88f, 1.0f), font_bold);
			extra->set_autowrap_mode(TextServer::AUTOWRAP_OFF);
			extra->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
			v->add_child(extra);
		}
	}

	Control *gap_btn = memnew(Control);
	gap_btn->set_custom_minimum_size(Vector2(0, 18));
	v->add_child(gap_btn);

	// --- Boton centrado compacto "↩ Menu Principal" con doble marco dorado ---
	HBoxContainer *btn_row = memnew(HBoxContainer);
	btn_row->set_alignment(BoxContainer::ALIGNMENT_CENTER);
	v->add_child(btn_row);

	Button *back = primary_cta_button(U8("Men\xC3\xBA Principal"), MI_BACK, font_bold);
	back->set_custom_minimum_size(Vector2(310, 46));
	back->add_theme_font_size_override("font_size", 19);
	if (MenuIcon *ic = Object::cast_to<MenuIcon>(back->get_child(0))) {
		ic->setup(MI_BACK, Color(1.0f, 0.78f, 0.30f), 19.0f);
		ic->set_hot_color(Color(1.0f, 0.92f, 0.62f));
		ic->set_position(Vector2(18, 13));
	}
	back->connect("pressed", callable_mp(static_cast<ScreenBase *>(this), &ScreenBase::go_menu));
	btn_row->add_child(back);

	// --- Marco blindado HUD de clasificacion ---
	MenuFrame *frame = memnew(MenuFrame);
	frame->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	frame->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	frame->panel = panel;
	frame->cta_box = back;
	frame->mode = MF_LEADERBOARD;
	frame->draw_screen_reticle = true;
	add_child(frame);

	panel->set_modulate(Color(1, 1, 1, 0));
	frame->set_modulate(Color(1, 1, 1, 0));
	Ref<Tween> tw = create_tween();
	tw->set_parallel(true);
	tw->tween_property(panel, "modulate:a", 1.0, 0.35);
	tw->tween_property(frame, "modulate:a", 1.0, 0.5);

	back->grab_focus();
}

} // namespace cc

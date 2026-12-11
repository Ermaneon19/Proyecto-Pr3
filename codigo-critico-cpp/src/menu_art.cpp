#include "menu_art.h"

#include "game.h"
#include "util.h"

#include <godot_cpp/classes/base_button.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/style_box_empty.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <cmath>

using namespace godot;

namespace cc {

namespace {

const char *SKILL_ICON_PATHS[S_COUNT] = {
	"res://icons/rifle_calibration.png",
	"res://icons/heavy_caliber.png",
	"res://icons/burst_fire.png",
	"res://icons/piercing_ammo.png",
	"res://icons/orbital_strike.png",
	"res://icons/reinforced_frame.png",
	"res://icons/bastion_affinity.png",
	"res://icons/mobility_affinity.png",
	"res://icons/energy_shield.png",
	"res://icons/magnetic_pickup.png",
	"res://icons/regeneration_affinity.png",
	"res://icons/extractor_affinity.png",
	"res://icons/shockwave_pulse.png",
	"res://icons/escort_drones.png",
	"res://icons/chain_lightning.png",
	"res://icons/precision_affinity.png",
	"res://icons/precision_ammo.png",
	"res://icons/reactive_armor.png",
	"res://icons/absorption_plates.png",
	"res://icons/missile_network.png",
	"res://icons/missile_payload.png",
};

const char *CATEGORY_ICON_PATHS[3] = {
	"res://icons/cat_armament.png",
	"res://icons/cat_chassis.png",
	"res://icons/cat_systems.png",
};

Ref<Texture2D> skill_icon_cache[S_COUNT];
bool skill_icon_attempted[S_COUNT] = {};
Ref<Texture2D> category_icon_cache[3];
bool category_icon_attempted[3] = {};
Ref<Texture2D> lock_icon_cache;
bool lock_icon_attempted = false;

Ref<Texture2D> load_png_icon(const char *path) {
	const String resource_path(path);
	DisplayServer *display_server = DisplayServer::get_singleton();
	if (display_server == nullptr || display_server->get_name() == "headless") {
		return Ref<Texture2D>();
	}
	if (ResourceLoader::get_singleton()->exists(resource_path)) {
		Ref<Resource> resource = ResourceLoader::get_singleton()->load(resource_path);
		Ref<Texture2D> texture = resource;
		if (texture.is_valid()) {
			return texture;
		}
	}
	UtilityFunctions::push_warning(String("No se pudo cargar el icono del arbol de habilidades: ") + resource_path);
	return Ref<Texture2D>();
}

Ref<Texture2D> skill_icon_texture(int skill_id) {
	if (skill_id < 0 || skill_id >= S_COUNT) {
		return Ref<Texture2D>();
	}
	if (!skill_icon_attempted[skill_id]) {
		skill_icon_attempted[skill_id] = true;
		skill_icon_cache[skill_id] = load_png_icon(SKILL_ICON_PATHS[skill_id]);
	}
	return skill_icon_cache[skill_id];
}

Ref<Texture2D> lock_icon_texture() {
	if (!lock_icon_attempted) {
		lock_icon_attempted = true;
		lock_icon_cache = load_png_icon("res://icons/lock.png");
	}
	return lock_icon_cache;
}

} // namespace

// ---------------------------------------------------------------- MenuIcon
void MenuIcon::setup(int p_kind, const Color &p_color, float p_size) {
	kind = p_kind;
	color = p_color;
	icon_texture.unref();
	set_custom_minimum_size(Vector2(p_size, p_size));
	set_size(Vector2(p_size, p_size));
	set_mouse_filter(MOUSE_FILTER_IGNORE);
	queue_redraw();
}

void MenuIcon::setup_texture(const Ref<Texture2D> &p_texture, const Color &p_color, float p_size) {
	icon_texture = p_texture;
	color = p_color;
	set_custom_minimum_size(Vector2(p_size, p_size));
	set_size(Vector2(p_size, p_size));
	set_mouse_filter(MOUSE_FILTER_IGNORE);
	queue_redraw();
}

void MenuIcon::set_hot_color(const Color &p_hot) {
	hot_color = p_hot;
	use_parent_hot = true;
	set_process(true);
	queue_redraw();
}

void MenuIcon::_process(double) {
	if (!use_parent_hot) {
		return;
	}
	bool hot = false;
	if (BaseButton *btn = Object::cast_to<BaseButton>(get_parent())) {
		hot = btn->is_hovered() || btn->has_focus() || btn->is_pressed();
	}
	if (hot != last_hot) {
		last_hot = hot;
		queue_redraw();
	}
}

void MenuIcon::_draw() {
	const Vector2 sz = get_size();
	const float s = std::min(sz.x, sz.y);
	const Vector2 c = sz * 0.5f;
	const float w = std::max(1.5f, s * 0.09f); // grosor de linea
	const Color dark(0.06f, 0.07f, 0.09f, 1.0f);
	bool hot = false;
	if (use_parent_hot) {
		if (BaseButton *btn = Object::cast_to<BaseButton>(get_parent())) {
			hot = btn->is_hovered() || btn->has_focus() || btn->is_pressed();
		}
	}
	const Color col = hot ? hot_color : color;
	if (icon_texture.is_valid()) {
		draw_texture_rect(icon_texture, Rect2(Vector2(), sz), false, col);
		return;
	}

	switch (kind) {
		case MI_CROSSHAIR: {
			const float r = s * 0.34f;
			draw_arc(c, r, 0.0f, TAU, 32, col, w, true);
			draw_circle(c, s * 0.07f, col);
			const float a = s * 0.18f, b = s * 0.48f;
			draw_line(c + Vector2(0, -b), c + Vector2(0, -a), col, w, true);
			draw_line(c + Vector2(0, a), c + Vector2(0, b), col, w, true);
			draw_line(c + Vector2(-b, 0), c + Vector2(-a, 0), col, w, true);
			draw_line(c + Vector2(a, 0), c + Vector2(b, 0), col, w, true);
		} break;

		case MI_SAVE: {
			const float m = s * 0.12f;
			const float x0 = m, y0 = m, x1 = s - m, y1 = s - m;
			const float cut = s * 0.16f;
			PackedVector2Array body;
			body.push_back(Vector2(x0, y0));
			body.push_back(Vector2(x1 - cut, y0));
			body.push_back(Vector2(x1, y0 + cut));
			body.push_back(Vector2(x1, y1));
			body.push_back(Vector2(x0, y1));
			body.push_back(Vector2(x0, y0));
			draw_polyline(body, col, w, true);
			draw_rect(Rect2(x0 + s * 0.16f, y0 + w * 0.5f, s * 0.38f, s * 0.22f), col, true);
			draw_rect(Rect2(x0 + s * 0.14f, y1 - s * 0.34f, s * 0.48f, s * 0.26f), col, false, w);
		} break;

		case MI_FLOPPY: {
			const float m = s * 0.1f;
			const float x0 = m, y0 = m, x1 = s - m, y1 = s - m;
			const float cut = s * 0.18f;
			PackedVector2Array body;
			body.push_back(Vector2(x0, y0));
			body.push_back(Vector2(x1 - cut, y0));
			body.push_back(Vector2(x1, y0 + cut));
			body.push_back(Vector2(x1, y1));
			body.push_back(Vector2(x0, y1));
			draw_colored_polygon(body, col);
			draw_rect(Rect2(x0 + s * 0.15f, y0 + s * 0.05f, s * 0.4f, s * 0.23f), dark, true);
			draw_rect(Rect2(x0 + s * 0.39f, y0 + s * 0.09f, s * 0.1f, s * 0.15f), col, true);
			draw_rect(Rect2(x0 + s * 0.15f, y1 - s * 0.34f, s * 0.5f, s * 0.25f), dark, true);
		} break;

		case MI_TROPHY: {
			// copa pequena arriba + podio de 3 escalones abajo (como en el diseno)
			PackedVector2Array cup;
			cup.push_back(Vector2(s * 0.34f, s * 0.1f));
			cup.push_back(Vector2(s * 0.66f, s * 0.1f));
			cup.push_back(Vector2(s * 0.61f, s * 0.34f));
			cup.push_back(Vector2(s * 0.5f, s * 0.43f));
			cup.push_back(Vector2(s * 0.39f, s * 0.34f));
			draw_colored_polygon(cup, col);
			draw_arc(Vector2(s * 0.33f, s * 0.22f), s * 0.08f, PI * 0.5f, PI * 1.5f, 10, col, w * 0.85f, true);
			draw_arc(Vector2(s * 0.67f, s * 0.22f), s * 0.08f, -PI * 0.5f, PI * 0.5f, 10, col, w * 0.85f, true);
			draw_rect(Rect2(s * 0.46f, s * 0.42f, s * 0.08f, s * 0.11f), col, true);
			draw_rect(Rect2(s * 0.37f, s * 0.52f, s * 0.26f, s * 0.05f), col, true);
			// podio 2 - 1 - 3
			draw_rect(Rect2(s * 0.14f, s * 0.69f, s * 0.22f, s * 0.21f), col, true);
			draw_rect(Rect2(s * 0.39f, s * 0.6f, s * 0.22f, s * 0.3f), col, true);
			draw_rect(Rect2(s * 0.64f, s * 0.75f, s * 0.22f, s * 0.15f), col, true);
		} break;

		case MI_POWER: {
			const float r = s * 0.34f;
			const float gap = 0.62f;
			draw_arc(c + Vector2(0, s * 0.04f), r, -PI * 0.5f + gap, -PI * 0.5f + TAU - gap, 32, col, w, true);
			draw_line(c + Vector2(0, -s * 0.42f), c + Vector2(0, -s * 0.02f), col, w, true);
		} break;

		case MI_SHIELD: {
			PackedVector2Array sh;
			sh.push_back(Vector2(s * 0.5f, s * 0.08f));
			sh.push_back(Vector2(s * 0.86f, s * 0.22f));
			sh.push_back(Vector2(s * 0.8f, s * 0.6f));
			sh.push_back(Vector2(s * 0.5f, s * 0.92f));
			sh.push_back(Vector2(s * 0.2f, s * 0.6f));
			sh.push_back(Vector2(s * 0.14f, s * 0.22f));
			sh.push_back(Vector2(s * 0.5f, s * 0.08f));
			draw_polyline(sh, col, w, true);
			draw_arc(Vector2(s * 0.5f, s * 0.46f), s * 0.14f, 0.0f, TAU, 16, col, w * 0.8f, true);
		} break;

		case MI_STAR: {
			PackedVector2Array st;
			for (int i = 0; i < 10; i++) {
				const float ang = -PI * 0.5f + i * PI / 5.0f;
				const float r = (i % 2 == 0) ? s * 0.46f : s * 0.19f;
				st.push_back(c + Vector2(std::cos(ang), std::sin(ang)) * r);
			}
			draw_colored_polygon(st, col);
		} break;

		case MI_CLOCK: {
			const float r = s * 0.38f;
			draw_arc(c + Vector2(0, s * 0.04f), r, 0.0f, TAU, 32, col, w, true);
			const Vector2 cc = c + Vector2(0, s * 0.04f);
			draw_line(cc, cc + Vector2(0, -r * 0.65f), col, w, true);
			draw_line(cc, cc + Vector2(r * 0.5f, 0), col, w, true);
			draw_rect(Rect2(s * 0.42f, s * 0.02f, s * 0.16f, s * 0.08f), col, true);
		} break;

		case MI_SKULL: {
			draw_circle(Vector2(s * 0.5f, s * 0.42f), s * 0.34f, col);
			draw_rect(Rect2(s * 0.3f, s * 0.6f, s * 0.4f, s * 0.24f), col, true);
			draw_circle(Vector2(s * 0.36f, s * 0.44f), s * 0.1f, dark);
			draw_circle(Vector2(s * 0.64f, s * 0.44f), s * 0.1f, dark);
			draw_rect(Rect2(s * 0.47f, s * 0.58f, s * 0.06f, s * 0.08f), dark, true);
			draw_line(Vector2(s * 0.42f, s * 0.72f), Vector2(s * 0.42f, s * 0.84f), dark, std::max(1.0f, w * 0.6f));
			draw_line(Vector2(s * 0.58f, s * 0.72f), Vector2(s * 0.58f, s * 0.84f), dark, std::max(1.0f, w * 0.6f));
		} break;

		case MI_TRASH: {
			const float lw = std::max(1.3f, s * 0.085f);
			draw_line(Vector2(s * 0.18f, s * 0.24f), Vector2(s * 0.82f, s * 0.24f), col, lw, true);
			draw_rect(Rect2(s * 0.38f, s * 0.12f, s * 0.24f, s * 0.1f), col, false, lw);
			PackedVector2Array bin;
			bin.push_back(Vector2(s * 0.24f, s * 0.26f));
			bin.push_back(Vector2(s * 0.29f, s * 0.88f));
			bin.push_back(Vector2(s * 0.71f, s * 0.88f));
			bin.push_back(Vector2(s * 0.76f, s * 0.26f));
			draw_polyline(bin, col, lw, true);
			draw_line(Vector2(s * 0.4f, s * 0.38f), Vector2(s * 0.41f, s * 0.76f), col, lw * 0.85f);
			draw_line(Vector2(s * 0.5f, s * 0.38f), Vector2(s * 0.5f, s * 0.76f), col, lw * 0.85f);
			draw_line(Vector2(s * 0.6f, s * 0.38f), Vector2(s * 0.59f, s * 0.76f), col, lw * 0.85f);
		} break;

		case MI_BACK: {
			const float lw = std::max(1.6f, s * 0.105f);
			// Flecha curva de retorno (↩)
			draw_line(Vector2(s * 0.22f, s * 0.36f), Vector2(s * 0.62f, s * 0.36f), col, lw, true);
			draw_arc(Vector2(s * 0.62f, s * 0.56f), s * 0.2f, -PI * 0.5f, PI * 0.5f, 16, col, lw, true);
			draw_line(Vector2(s * 0.62f, s * 0.76f), Vector2(s * 0.34f, s * 0.76f), col, lw, true);
			draw_line(Vector2(s * 0.38f, s * 0.18f), Vector2(s * 0.18f, s * 0.36f), col, lw, true);
			draw_line(Vector2(s * 0.38f, s * 0.54f), Vector2(s * 0.18f, s * 0.36f), col, lw, true);
		} break;

		case MI_ID_CARD: {
			const float lw = std::max(1.4f, s * 0.075f);
			// Credencial / tarjeta de identificacion militar
			draw_rect(Rect2(s * 0.08f, s * 0.20f, s * 0.84f, s * 0.64f), col, false, lw);
			draw_rect(Rect2(s * 0.40f, s * 0.11f, s * 0.20f, s * 0.11f), col, false, lw);
			// Silueta de usuario a la izquierda
			draw_circle(Vector2(s * 0.30f, s * 0.44f), s * 0.095f, col);
			draw_arc(Vector2(s * 0.30f, s * 0.72f), s * 0.14f, PI + 0.25f, TAU - 0.25f, 12, col, lw, true);
			// Lineas de datos a la derecha
			draw_line(Vector2(s * 0.52f, s * 0.43f), Vector2(s * 0.80f, s * 0.43f), col, lw);
			draw_line(Vector2(s * 0.52f, s * 0.59f), Vector2(s * 0.74f, s * 0.59f), col, lw);
		} break;

		case MI_PLAY_FRAME: {
			const float lw = std::max(1.5f, s * 0.085f);
			// 4 escuadras de mira en las esquinas + triangulo de inicio en el centro
			const float m = s * 0.12f;
			const float a = s * 0.20f;
			// arriba-izquierda
			draw_line(Vector2(m, m + a), Vector2(m, m), col, lw);
			draw_line(Vector2(m, m), Vector2(m + a, m), col, lw);
			// arriba-derecha
			draw_line(Vector2(s - m - a, m), Vector2(s - m, m), col, lw);
			draw_line(Vector2(s - m, m), Vector2(s - m, m + a), col, lw);
			// abajo-izquierda
			draw_line(Vector2(m, s - m - a), Vector2(m, s - m), col, lw);
			draw_line(Vector2(m, s - m), Vector2(m + a, s - m), col, lw);
			// abajo-derecha
			draw_line(Vector2(s - m - a, s - m), Vector2(s - m, s - m), col, lw);
			draw_line(Vector2(s - m, s - m - a), Vector2(s - m, s - m), col, lw);
			// Triangulo play central
			PackedVector2Array tri;
			tri.push_back(Vector2(s * 0.39f, s * 0.31f));
			tri.push_back(Vector2(s * 0.68f, s * 0.50f));
			tri.push_back(Vector2(s * 0.39f, s * 0.69f));
			draw_colored_polygon(tri, col);
		} break;

		case MI_WASD: {
			// 4 teclas tipo teclado [W] arriba y [A][S][D] abajo
			const float kw = s * 0.25f;
			const float kh = s * 0.25f;
			const float gap = s * 0.045f;
			const float x_mid = (s - kw) * 0.5f;
			const float y_top = s * 0.17f;
			const float y_bot = y_top + kh + gap;
			auto keycap = [&](float kx, float ky, int glyph) {
				draw_rect(Rect2(kx, ky, kw, kh), col, true);
				// Pequeno glifo oscuro interior
				const Vector2 kc(kx + kw * 0.5f, ky + kh * 0.5f);
				const float gw = std::max(1.2f, s * 0.045f);
				if (glyph == 0) { // arriba / A
					draw_line(kc + Vector2(-kw * 0.22f, kh * 0.2f), kc + Vector2(0, -kh * 0.22f), dark, gw, true);
					draw_line(kc + Vector2(0, -kh * 0.22f), kc + Vector2(kw * 0.22f, kh * 0.2f), dark, gw, true);
				} else if (glyph == 1) { // izquierda
					draw_line(kc + Vector2(kw * 0.18f, -kh * 0.2f), kc + Vector2(-kw * 0.18f, 0), dark, gw, true);
					draw_line(kc + Vector2(-kw * 0.18f, 0), kc + Vector2(kw * 0.18f, kh * 0.2f), dark, gw, true);
				} else if (glyph == 2) { // abajo
					draw_line(kc + Vector2(-kw * 0.2f, -kh * 0.15f), kc + Vector2(0, kh * 0.2f), dark, gw, true);
					draw_line(kc + Vector2(0, kh * 0.2f), kc + Vector2(kw * 0.2f, -kh * 0.15f), dark, gw, true);
				} else { // derecha
					draw_line(kc + Vector2(-kw * 0.18f, -kh * 0.2f), kc + Vector2(kw * 0.18f, 0), dark, gw, true);
					draw_line(kc + Vector2(kw * 0.18f, 0), kc + Vector2(-kw * 0.18f, kh * 0.2f), dark, gw, true);
				}
			};
			keycap(x_mid, y_top, 0);
			keycap(x_mid - kw - gap, y_bot, 1);
			keycap(x_mid, y_bot, 2);
			keycap(x_mid + kw + gap, y_bot, 3);
		} break;

		case MI_RIFLE_SCOPE: {
			const float lw = std::max(1.4f, s * 0.075f);
			// Mira circular arriba-izquierda + silueta de rifle cruzando en diagonal
			const Vector2 sc(s * 0.36f, s * 0.36f);
			const float sr = s * 0.21f;
			draw_arc(sc, sr, 0.0f, TAU, 24, col, lw, true);
			draw_line(sc + Vector2(0, -sr * 1.35f), sc + Vector2(0, -sr * 0.55f), col, lw);
			draw_line(sc + Vector2(0, sr * 0.55f), sc + Vector2(0, sr * 1.35f), col, lw);
			draw_line(sc + Vector2(-sr * 1.35f, 0), sc + Vector2(-sr * 0.55f, 0), col, lw);
			draw_line(sc + Vector2(sr * 0.55f, 0), sc + Vector2(sr * 1.35f, 0), col, lw);
			// Rifle inclinado (-40 grados)
			draw_line(Vector2(s * 0.22f, s * 0.80f), Vector2(s * 0.86f, s * 0.24f), col, lw * 1.8f, true);
			draw_line(Vector2(s * 0.16f, s * 0.85f), Vector2(s * 0.34f, s * 0.70f), col, lw * 2.4f, true); // culata
			draw_line(Vector2(s * 0.50f, s * 0.56f), Vector2(s * 0.55f, s * 0.72f), col, lw * 1.5f, true); // cargador
			draw_line(Vector2(s * 0.42f, s * 0.56f), Vector2(s * 0.56f, s * 0.44f), col, lw * 2.3f, true); // cajon
		} break;

		case MI_URN: {
			const float lw = std::max(1.4f, s * 0.075f);
			// Jarron / anfora con boca, asas laterales, cuerpo y banda luminosa
			draw_rect(Rect2(s * 0.32f, s * 0.13f, s * 0.36f, s * 0.08f), col, true); // boca
			draw_rect(Rect2(s * 0.37f, s * 0.21f, s * 0.26f, s * 0.08f), col, true); // cuello
			PackedVector2Array body;
			body.push_back(Vector2(s * 0.34f, s * 0.29f));
			body.push_back(Vector2(s * 0.66f, s * 0.29f));
			body.push_back(Vector2(s * 0.76f, s * 0.50f));
			body.push_back(Vector2(s * 0.64f, s * 0.77f));
			body.push_back(Vector2(s * 0.36f, s * 0.77f));
			body.push_back(Vector2(s * 0.24f, s * 0.50f));
			draw_colored_polygon(body, col);
			draw_rect(Rect2(s * 0.33f, s * 0.79f, s * 0.34f, s * 0.08f), col, true); // base
			// Asas
			draw_arc(Vector2(s * 0.28f, s * 0.43f), s * 0.11f, PI * 0.45f, PI * 1.55f, 12, col, lw, true);
			draw_arc(Vector2(s * 0.72f, s * 0.43f), s * 0.11f, -PI * 0.55f, PI * 0.55f, 12, col, lw, true);
			// Franja decorativa oscura en el centro
			draw_line(Vector2(s * 0.28f, s * 0.52f), Vector2(s * 0.72f, s * 0.52f), dark, lw * 1.2f);
			draw_circle(Vector2(s * 0.50f, s * 0.52f), s * 0.055f, dark);
		} break;

		case MI_BREACH: {
			const float lw = std::max(1.5f, s * 0.08f);
			// Espiral de brecha dimensional + triangulo de alerta abajo a la derecha
			const Vector2 vc(s * 0.43f, s * 0.46f);
			for (int i = 0; i < 3; i++) {
				const float a0 = float(i) * (TAU / 3.0f) + 0.3f;
				draw_arc(vc, s * 0.28f, a0, a0 + 1.35f, 14, col, lw, true);
				draw_arc(vc, s * 0.17f, a0 + 0.45f, a0 + 1.65f, 12, col, lw * 0.9f, true);
			}
			draw_circle(vc, s * 0.065f, col);
			// Triangulo de advertencia ⚠ abajo a la derecha
			PackedVector2Array warn_bg;
			warn_bg.push_back(Vector2(s * 0.74f, s * 0.46f));
			warn_bg.push_back(Vector2(s * 0.94f, s * 0.86f));
			warn_bg.push_back(Vector2(s * 0.54f, s * 0.86f));
			draw_colored_polygon(warn_bg, dark);
			warn_bg.push_back(Vector2(s * 0.74f, s * 0.46f));
			draw_polyline(warn_bg, col, lw * 0.95f, true);
			draw_line(Vector2(s * 0.74f, s * 0.59f), Vector2(s * 0.74f, s * 0.73f), col, lw * 0.9f);
			draw_circle(Vector2(s * 0.74f, s * 0.80f), s * 0.03f, col);
		} break;

		case MI_TARGET_PLAY: {
			const float lw = std::max(1.5f, s * 0.085f);
			const float r = s * 0.38f;
			draw_arc(c, r, 0.0f, TAU, 28, col, lw, true);
			draw_line(c + Vector2(0, -s * 0.48f), c + Vector2(0, -r * 0.78f), col, lw);
			draw_line(c + Vector2(0, r * 0.78f), c + Vector2(0, s * 0.48f), col, lw);
			draw_line(c + Vector2(-s * 0.48f, 0), c + Vector2(-r * 0.78f, 0), col, lw);
			draw_line(c + Vector2(r * 0.78f, 0), c + Vector2(s * 0.48f, 0), col, lw);
			PackedVector2Array tri;
			tri.push_back(c + Vector2(-s * 0.10f, -s * 0.15f));
			tri.push_back(c + Vector2(s * 0.17f, 0.0f));
			tri.push_back(c + Vector2(-s * 0.10f, s * 0.15f));
			draw_colored_polygon(tri, col);
		} break;

		case MI_CHIP: {
			const float lw = std::max(1.3f, s * 0.08f);
			// Microchip cuadrado con pines en los 4 lados (para SISTEMAS)
			draw_rect(Rect2(s * 0.25f, s * 0.25f, s * 0.50f, s * 0.50f), col, false, lw);
			draw_rect(Rect2(s * 0.37f, s * 0.37f, s * 0.26f, s * 0.26f), col, true);
			for (int i = 0; i < 3; i++) {
				const float p = s * (0.33f + i * 0.17f);
				draw_line(Vector2(p, s * 0.10f), Vector2(p, s * 0.24f), col, lw);
				draw_line(Vector2(p, s * 0.76f), Vector2(p, s * 0.90f), col, lw);
				draw_line(Vector2(s * 0.10f, p), Vector2(s * 0.24f, p), col, lw);
				draw_line(Vector2(s * 0.76f, p), Vector2(s * 0.90f, p), col, lw);
			}
		} break;

		default:
			break;
	}
}

// ---------------------------------------------------------------- MenuFrame
void MenuFrame::_ready() {
	set_mouse_filter(MOUSE_FILTER_IGNORE);
	set_process(true);
}

void MenuFrame::_process(double delta) {
	t += float(delta);
	queue_redraw();
}

void MenuFrame::_draw() {
	if (panel == nullptr || !panel->is_inside_tree()) {
		return;
	}
	const Rect2 panel_rect(panel->get_position(), panel->get_size());
	if (panel_rect.size.x <= 0.0f) {
		return;
	}
	const Color amber(0.95f, 0.65f, 0.15f);
	const Color amber_mid(0.92f, 0.64f, 0.2f, 0.65f);
	const Color amber_dim(0.92f, 0.64f, 0.2f, 0.36f);
	const Color amber_faint(0.95f, 0.68f, 0.25f, 0.2f);
	const float pulse = 0.78f + 0.22f * std::sin(t * 2.2f);
	const Color accent(1.0f, 0.74f, 0.26f, pulse);

	if (mode == MF_TUTORIAL) {
		const float x0 = panel_rect.position.x;
		const float y0 = panel_rect.position.y;
		const float x1 = x0 + panel_rect.size.x;
		const float y1 = y0 + panel_rect.size.y;
		const float mid_x = (x0 + x1) * 0.5f;
		const float mid_y = (y0 + y1) * 0.5f;
		const float cut = 24.0f;
		const Color steel_hi(0.36f, 0.43f, 0.50f, 0.85f);
		const Color steel_lo(0.20f, 0.25f, 0.31f, 0.90f);
		const Color glow_outer(1.0f, 0.68f, 0.18f, 0.24f * pulse);

		// Bisel metalico exterior + contorno interior ambar tenue
		PackedVector2Array outer_bezel;
		outer_bezel.push_back(Vector2(x0 + cut, y0));
		outer_bezel.push_back(Vector2(x1 - cut, y0));
		outer_bezel.push_back(Vector2(x1, y0 + cut));
		outer_bezel.push_back(Vector2(x1, y1 - cut));
		outer_bezel.push_back(Vector2(x1 - cut, y1));
		outer_bezel.push_back(Vector2(x0 + cut, y1));
		outer_bezel.push_back(Vector2(x0, y1 - cut));
		outer_bezel.push_back(Vector2(x0, y0 + cut));
		outer_bezel.push_back(Vector2(x0 + cut, y0));
		draw_polyline(outer_bezel, steel_lo, 5.0f, true);
		draw_polyline(outer_bezel, steel_hi, 2.0f, true);

		// Placas blindadas metalicas en las 4 esquinas + acentos dorados
		const float out = 4.0f, ocut = 26.0f, ah = 92.0f, av = 74.0f;
		auto tut_corner = [&](float sx, float sy) {
			const float cx = sx < 0.0f ? x0 - out : x1 + out;
			const float cy = sy < 0.0f ? y0 - out : y1 + out;
			const float dx = -sx, dy = -sy;
			PackedVector2Array p;
			p.push_back(Vector2(cx, cy + dy * (ocut + av)));
			p.push_back(Vector2(cx, cy + dy * ocut));
			p.push_back(Vector2(cx + dx * ocut, cy));
			p.push_back(Vector2(cx + dx * (ocut + ah), cy));
			draw_polyline(p, steel_hi, 4.5f, true);
			// Acento dorado interior en esquina
			PackedVector2Array g;
			g.push_back(Vector2(cx - dx * 6.0f, cy - dy * 6.0f + dy * (ocut + 36.0f)));
			g.push_back(Vector2(cx - dx * 6.0f, cy - dy * 6.0f + dy * (ocut - 4.0f)));
			g.push_back(Vector2(cx - dx * 6.0f + dx * (ocut - 4.0f), cy - dy * 6.0f));
			g.push_back(Vector2(cx - dx * 6.0f + dx * (ocut + 44.0f), cy - dy * 6.0f));
			draw_polyline(g, amber_dim, 1.4f, true);
		};
		tut_corner(-1.0f, -1.0f);
		tut_corner(1.0f, -1.0f);
		tut_corner(-1.0f, 1.0f);
		tut_corner(1.0f, 1.0f);

		// Barras doradas luminosas verticales en los flancos izquierdo y derecho + abajo
		const float fh = 128.0f;
		for (float s : { -1.0f, 1.0f }) {
			const float fx = s < 0.0f ? x0 - 2.0f : x1 + 2.0f;
			draw_line(Vector2(fx, mid_y - fh), Vector2(fx, mid_y + fh), glow_outer, 8.0f);
			draw_line(Vector2(fx, mid_y - fh), Vector2(fx, mid_y + fh), accent, 3.0f);
			// Acentos dorados en el borde inferior
			const float bx = mid_x + s * 255.0f;
			draw_line(Vector2(bx - 28.0f, y1 + 2.0f), Vector2(bx + 28.0f, y1 + 2.0f), glow_outer, 7.0f);
			draw_line(Vector2(bx - 28.0f, y1 + 2.0f), Vector2(bx + 28.0f, y1 + 2.0f), accent, 3.0f);
		}

		// Reticula circular decorativa arriba a la derecha + cruces '+' de calibracion
		const Vector2 rc(x1 - 44.0f, y0 + 28.0f);
		draw_arc(rc, 9.0f, 0.0f, TAU, 20, amber_dim, 1.2f, true);
		draw_line(rc + Vector2(-14, 0), rc + Vector2(14, 0), amber_dim, 1.0f);
		draw_line(rc + Vector2(0, -14), rc + Vector2(0, 14), amber_dim, 1.0f);
		for (float s : { -1.0f, 1.0f }) {
			const Vector2 pc(mid_x + s * (panel_rect.size.x * 0.5f - 36.0f), y0 + 94.0f);
			draw_line(pc + Vector2(-5, 0), pc + Vector2(5, 0), amber_dim, 1.2f);
			draw_line(pc + Vector2(0, -5), pc + Vector2(0, 5), amber_dim, 1.2f);
		}

		// Chevrones dorados < GUIA RAPIDA > + pistas de circuito impreso + subrayado luminoso
		const float hy = y0 + 44.0f;
		const float chev_x = 168.0f;
		for (float s : { -1.0f, 1.0f }) {
			const float cx = mid_x + s * chev_x;
			PackedVector2Array ch;
			ch.push_back(Vector2(cx - s * 10.0f, hy - 18.0f));
			ch.push_back(Vector2(cx + s * 4.0f, hy));
			ch.push_back(Vector2(cx - s * 10.0f, hy + 18.0f));
			draw_polyline(ch, glow_outer, 8.0f, true);
			draw_polyline(ch, accent, 3.6f, true);

			// 3 pistas de circuito (PCB) con nodos circulares
			const float p0 = cx + s * 12.0f;
			PackedVector2Array t1, t2, t3;
			t1.push_back(Vector2(p0, hy - 8.0f));
			t1.push_back(Vector2(p0 + s * 28.0f, hy - 8.0f));
			t1.push_back(Vector2(p0 + s * 40.0f, hy - 18.0f));
			t1.push_back(Vector2(p0 + s * 96.0f, hy - 18.0f));
			draw_polyline(t1, amber_dim, 1.3f, true);
			draw_arc(Vector2(p0 + s * 100.0f, hy - 18.0f), 3.0f, 0.0f, TAU, 12, amber_mid, 1.3f, true);

			t2.push_back(Vector2(p0 + s * 4.0f, hy));
			t2.push_back(Vector2(p0 + s * 124.0f, hy));
			draw_polyline(t2, amber_mid, 1.4f, true);
			draw_circle(Vector2(p0 + s * 128.0f, hy), 2.6f, amber_mid);

			t3.push_back(Vector2(p0, hy + 8.0f));
			t3.push_back(Vector2(p0 + s * 34.0f, hy + 8.0f));
			t3.push_back(Vector2(p0 + s * 46.0f, hy + 18.0f));
			t3.push_back(Vector2(p0 + s * 86.0f, hy + 18.0f));
			draw_polyline(t3, amber_dim, 1.3f, true);
			draw_arc(Vector2(p0 + s * 90.0f, hy + 18.0f), 3.0f, 0.0f, TAU, 12, amber_mid, 1.3f, true);
		}
		// Subrayado dorado brillante bajo GUIA RAPIDA
		draw_line(Vector2(mid_x - 165.0f, hy + 26.0f), Vector2(mid_x + 165.0f, hy + 26.0f), amber_dim, 1.4f);
		draw_line(Vector2(mid_x - 74.0f, hy + 26.0f), Vector2(mid_x + 74.0f, hy + 26.0f), glow_outer, 6.0f);
		draw_line(Vector2(mid_x - 74.0f, hy + 26.0f), Vector2(mid_x + 74.0f, hy + 26.0f), accent, 2.6f);

		// Acentos dorados y esquinas tecnicas sobre cada una de las 4 tarjetas
		for (Control *card : sub_cards) {
			if (card == nullptr || !card->is_inside_tree()) {
				continue;
			}
			const Vector2 cp = card->get_global_position() - get_global_position();
			const Vector2 cs = card->get_size();
			if (cs.x <= 0.0f) {
				continue;
			}
			const float cx0 = cp.x, cy0 = cp.y, cx1 = cp.x + cs.x, cy1 = cp.y + cs.y;
			const float cmid = (cx0 + cx1) * 0.5f;
			// Brillo dorado superior central de la tarjeta
			draw_line(Vector2(cmid - 58.0f, cy0), Vector2(cmid + 58.0f, cy0), glow_outer, 6.0f);
			draw_line(Vector2(cmid - 58.0f, cy0), Vector2(cmid + 58.0f, cy0), accent, 2.4f);
			// Escuadras interiores finas abajo-izquierda y abajo-derecha
			const Color in_c(0.55f, 0.72f, 0.84f, 0.32f);
			draw_line(Vector2(cx0 + 12.0f, cy1 - 18.0f), Vector2(cx0 + 12.0f, cy1 - 10.0f), in_c, 1.3f);
			draw_line(Vector2(cx0 + 12.0f, cy1 - 10.0f), Vector2(cx0 + 22.0f, cy1 - 10.0f), in_c, 1.3f);
			draw_line(Vector2(cx1 - 12.0f, cy1 - 18.0f), Vector2(cx1 - 12.0f, cy1 - 10.0f), in_c, 1.3f);
			draw_line(Vector2(cx1 - 22.0f, cy1 - 10.0f), Vector2(cx1 - 12.0f, cy1 - 10.0f), in_c, 1.3f);
		}

		// Escuadras exteriores dobles y marcas laterales alrededor de "Empezar a jugar"
		if (cta_box != nullptr && cta_box->is_inside_tree()) {
			const Vector2 gp = cta_box->get_global_position() - get_global_position();
			const Vector2 sz = cta_box->get_size();
			if (sz.x > 0.0f) {
				const float pad = 4.0f, c_cut = 8.0f;
				const float bx0 = gp.x - pad, by0 = gp.y - pad;
				const float bx1 = gp.x + sz.x + pad, by1 = gp.y + sz.y + pad;
				auto brk = [&](float sx, float sy) {
					const float cx = sx < 0.0f ? bx0 : bx1;
					const float cy = sy < 0.0f ? by0 : by1;
					const float dx = -sx, dy = -sy;
					PackedVector2Array p;
					p.push_back(Vector2(cx, cy + dy * (c_cut + 10.0f)));
					p.push_back(Vector2(cx, cy + dy * c_cut));
					p.push_back(Vector2(cx + dx * c_cut, cy));
					p.push_back(Vector2(cx + dx * (c_cut + 24.0f), cy));
					draw_polyline(p, accent, 1.8f, true);
				};
				brk(-1.0f, -1.0f);
				brk(1.0f, -1.0f);
				brk(-1.0f, 1.0f);
				brk(1.0f, 1.0f);

				// Lineas inferiores con muescas ////// a izquierda y derecha del boton
				const float ry = (by0 + by1) * 0.5f;
				draw_line(Vector2(x0 + 42.0f, ry), Vector2(bx0 - 18.0f, ry), Color(0.32f, 0.40f, 0.48f, 0.40f), 1.2f);
				draw_line(Vector2(bx1 + 18.0f, ry), Vector2(x1 - 42.0f, ry), Color(0.32f, 0.40f, 0.48f, 0.40f), 1.2f);
				for (int i = 0; i < 8; i++) {
					const float o = float(i) * 5.5f;
					draw_line(Vector2(x0 + 68.0f + o, ry - 4.0f), Vector2(x0 + 71.0f + o, ry), amber_dim, 1.3f);
					draw_line(Vector2(x1 - 68.0f - o, ry - 4.0f), Vector2(x1 - 71.0f - o, ry), amber_dim, 1.3f);
				}
			}
		}
		return;
	}

	if (mode == MF_MODAL_BOX || mode == MF_LEADERBOARD) {
		// Reticula HUD tenue en los bordes exteriores de la pantalla 16:9.
		if (draw_screen_reticle) {
			const Vector2 vp = get_size();
			const Color ret(0.45f, 0.54f, 0.64f, 0.22f);
			const float m = 18.0f, c = 18.0f, len = 180.0f, vlen = 130.0f;
			auto scr_corner = [&](float sx, float sy) {
				const float cx = sx < 0.0f ? m : vp.x - m;
				const float cy = sy < 0.0f ? m : vp.y - m;
				const float dx = -sx, dy = -sy;
				PackedVector2Array p;
				p.push_back(Vector2(cx, cy + dy * (c + vlen)));
				p.push_back(Vector2(cx, cy + dy * c));
				p.push_back(Vector2(cx + dx * c, cy));
				p.push_back(Vector2(cx + dx * (c + len), cy));
				draw_polyline(p, ret, 1.2f, true);
				for (int i = 0; i < 5; i++) {
					const float tx = cx + dx * (c + 64.0f + i * 7.0f);
					draw_line(Vector2(tx, cy), Vector2(tx + dx * 3.0f, cy - dy * 4.0f), ret, 1.1f);
				}
			};
			scr_corner(-1.0f, -1.0f);
			scr_corner(1.0f, -1.0f);
			scr_corner(-1.0f, 1.0f);
			scr_corner(1.0f, 1.0f);
		}

		const float x0 = panel_rect.position.x;
		const float y0 = panel_rect.position.y;
		const float x1 = x0 + panel_rect.size.x;
		const float y1 = y0 + panel_rect.size.y;
		const float cut = 22.0f;

		// Contorno interior biselado completo.
		PackedVector2Array box;
		box.push_back(Vector2(x0 + cut, y0));
		box.push_back(Vector2(x1 - cut, y0));
		box.push_back(Vector2(x1, y0 + cut));
		box.push_back(Vector2(x1, y1 - cut));
		box.push_back(Vector2(x1 - cut, y1));
		box.push_back(Vector2(x0 + cut, y1));
		box.push_back(Vector2(x0, y1 - cut));
		box.push_back(Vector2(x0, y0 + cut));
		box.push_back(Vector2(x0 + cut, y0));
		draw_polyline(box, amber_mid, 1.6f, true);

		// Placas blindadas gruesas en las 4 esquinas (como en la imagen de Cargar Partida).
		const float out = 6.0f;
		const float ocut = 25.0f;
		const float arm_h = 115.0f;
		const float arm_v = 78.0f;
		const Color glow_outer(1.0f, 0.68f, 0.18f, 0.26f * pulse);
		auto corner_bracket = [&](float sx, float sy) {
			const float cx = sx < 0.0f ? x0 - out : x1 + out;
			const float cy = sy < 0.0f ? y0 - out : y1 + out;
			const float dx = -sx;
			const float dy = -sy;
			PackedVector2Array p;
			p.push_back(Vector2(cx, cy + dy * (ocut + arm_v)));
			p.push_back(Vector2(cx, cy + dy * ocut));
			p.push_back(Vector2(cx + dx * ocut, cy));
			p.push_back(Vector2(cx + dx * (ocut + arm_h), cy));
			// escalon hacia el borde interior
			p.push_back(Vector2(cx + dx * (ocut + arm_h + 8.0f), cy + dy * out));
			draw_polyline(p, glow_outer, 9.0f, true);
			draw_polyline(p, accent, 4.0f, true);
		};
		corner_bracket(-1.0f, -1.0f);
		corner_bracket(1.0f, -1.0f);
		corner_bracket(-1.0f, 1.0f);
		corner_bracket(1.0f, 1.0f);

		// Barras doradas verticales en los flancos izquierdo y derecho.
		const float mid_y = (y0 + y1) * 0.5f;
		const float flank_h = 84.0f;
		for (float s : { -1.0f, 1.0f }) {
			const float fx = s < 0.0f ? x0 - 5.0f : x1 + 5.0f;
			const float ix = s < 0.0f ? x0 : x1;
			PackedVector2Array fl;
			fl.push_back(Vector2(ix, mid_y - flank_h - 8.0f));
			fl.push_back(Vector2(fx, mid_y - flank_h));
			fl.push_back(Vector2(fx, mid_y + flank_h));
			fl.push_back(Vector2(ix, mid_y + flank_h + 8.0f));
			draw_polyline(fl, glow_outer, 7.0f, true);
			draw_polyline(fl, accent, 3.2f, true);
		}

		// Muescas diagonales centrales arriba y abajo (///).
		const float mid_x = (x0 + x1) * 0.5f;
		if (mode == MF_LEADERBOARD) {
			// Placa trapezoidal blindada superior con dos remaches (como en Tabla de Clasificacion).
			const float cap_w = 108.0f, cap_in = 92.0f, cap_h = 15.0f;
			PackedVector2Array cap;
			cap.push_back(Vector2(mid_x - cap_w, y0 - 6.0f));
			cap.push_back(Vector2(mid_x + cap_w, y0 - 6.0f));
			cap.push_back(Vector2(mid_x + cap_in, y0 + cap_h));
			cap.push_back(Vector2(mid_x - cap_in, y0 + cap_h));
			draw_colored_polygon(cap, Color(0.12f, 0.15f, 0.19f, 0.96f));
			cap.push_back(Vector2(mid_x - cap_w, y0 - 6.0f));
			draw_polyline(cap, amber_mid, 1.8f, true);
			draw_circle(Vector2(mid_x - cap_in + 10.0f, y0 + 4.0f), 2.2f, amber_dim);
			draw_circle(Vector2(mid_x + cap_in - 10.0f, y0 + 4.0f), 2.2f, amber_dim);
			for (int i = 0; i < 5; i++) {
				const float o = float(i) * 7.0f;
				draw_line(Vector2(mid_x - cap_w - 52.0f + o, y0), Vector2(mid_x - cap_w - 48.0f + o, y0 - 4.0f), amber_mid, 1.6f);
				draw_line(Vector2(mid_x + cap_w + 18.0f + o, y0), Vector2(mid_x + cap_w + 22.0f + o, y0 - 4.0f), amber_mid, 1.6f);
			}
			draw_line(Vector2(mid_x - 64.0f, y1 + 3.0f), Vector2(mid_x + 64.0f, y1 + 3.0f), accent, 2.4f);

			// Alas tecnicas doradas a izquierda y derecha del titulo "TABLA DE CLASIFICACION".
			const float wy = y0 + 47.0f;
			auto draw_wing = [&](float dir) {
				// dir = -1 izquierda, +1 derecha
				const float wx_in = mid_x + dir * 255.0f;
				const float wx_out = mid_x + dir * (panel_rect.size.x * 0.5f - 36.0f);
				if ((wx_out - wx_in) * dir <= 16.0f) {
					return;
				}
				draw_line(Vector2(wx_in, wy - 2.0f), Vector2(wx_out, wy - 2.0f), amber_mid, 2.0f);
				PackedVector2Array step;
				step.push_back(Vector2(wx_in, wy + 3.0f));
				step.push_back(Vector2(wx_in + dir * 32.0f, wy + 3.0f));
				step.push_back(Vector2(wx_in + dir * 40.0f, wy - 2.0f));
				draw_polyline(step, accent, 2.2f, true);
			};
			draw_wing(-1.0f);
			draw_wing(1.0f);
		} else {
			draw_line(Vector2(mid_x - 54.0f, y0 - 3.0f), Vector2(mid_x + 10.0f, y0 - 3.0f), accent, 2.4f);
			draw_line(Vector2(mid_x - 54.0f, y1 + 3.0f), Vector2(mid_x + 10.0f, y1 + 3.0f), accent, 2.4f);
			for (int i = 0; i < 3; i++) {
				const float tx = mid_x + 20.0f + i * 8.0f;
				draw_line(Vector2(tx, y0), Vector2(tx + 4.0f, y0 - 4.0f), amber_mid, 1.8f, true);
				draw_line(Vector2(tx, y1), Vector2(tx + 4.0f, y1 + 4.0f), amber_mid, 1.8f, true);
			}
		}

		// Reticula tecnica tenue en las esquinas superiores interiores.
		const Color grid_col(0.45f, 0.72f, 0.85f, 0.11f);
		for (int i = 1; i <= 3; i++) {
			const float o = float(i) * 12.0f;
			draw_line(Vector2(x0 + 16.0f, y0 + 18.0f + o), Vector2(x0 + 68.0f, y0 + 18.0f + o), grid_col, 1.0f);
			draw_line(Vector2(x1 - 68.0f, y0 + 18.0f + o), Vector2(x1 - 16.0f, y0 + 18.0f + o), grid_col, 1.0f);
		}

		// Linea divisoria tecnica dorada bajo el titulo con escalones y marcas diagonales.
		if (header_divider_offset > 0.0f) {
			const float ly = y0 + header_divider_offset;
			const float lx0 = x0 + 38.0f;
			const float lx1 = x1 - 38.0f;
			const float mid = (lx0 + lx1) * 0.5f;
			draw_line(Vector2(lx0 + 10.0f, ly), Vector2(lx1 - 10.0f, ly), amber_dim, 1.4f);
			draw_line(Vector2(mid - 36.0f, ly), Vector2(mid + 36.0f, ly), accent, 2.4f);
			// Pestanas trapecio a izquierda y derecha
			PackedVector2Array tl, tr;
			tl.push_back(Vector2(lx0, ly - 5.0f));
			tl.push_back(Vector2(lx0 + 10.0f, ly + 4.0f));
			tl.push_back(Vector2(lx0 + 30.0f, ly + 4.0f));
			tl.push_back(Vector2(lx0 + 36.0f, ly));
			draw_polyline(tl, amber_mid, 1.6f, true);
			tr.push_back(Vector2(lx1, ly - 5.0f));
			tr.push_back(Vector2(lx1 - 10.0f, ly + 4.0f));
			tr.push_back(Vector2(lx1 - 30.0f, ly + 4.0f));
			tr.push_back(Vector2(lx1 - 36.0f, ly));
			draw_polyline(tr, amber_mid, 1.6f, true);
			for (int i = 0; i < 4; i++) {
				const float o = float(i) * 5.5f;
				draw_line(Vector2(mid - 62.0f + o, ly + 1.0f), Vector2(mid - 59.0f + o, ly + 5.0f), amber_dim, 1.2f);
				draw_line(Vector2(mid + 44.0f + o, ly + 1.0f), Vector2(mid + 41.0f + o, ly + 5.0f), amber_dim, 1.2f);
			}
			draw_rect(Rect2(lx0 - 5.0f, ly - 7.0f, 5.0f, 5.0f), amber_mid, false, 1.2f);
			draw_rect(Rect2(lx1, ly - 7.0f, 5.0f, 5.0f), amber_mid, false, 1.2f);
		}

		// Tres puntos luminosos de estado arriba a la izquierda (solo en MF_MODAL_BOX).
		if (mode == MF_MODAL_BOX) {
			for (int i = 0; i < 3; i++) {
				draw_rect(Rect2(x0 + 74.0f + i * 6.0f, y0 + 7.0f, 3.5f, 3.5f), accent, true);
			}
		}

		// Escuadras dobles exteriores alrededor del campo de texto y del boton principal (Crear Partida).
		auto draw_double_corners = [&](Control *ctrl, const Color &c_line, float pad, float c_cut) {
			if (ctrl == nullptr || !ctrl->is_inside_tree()) {
				return;
			}
			const Vector2 gp = ctrl->get_global_position() - get_global_position();
			const Vector2 sz = ctrl->get_size();
			if (sz.x <= 0.0f) {
				return;
			}
			const float bx0 = gp.x - pad, by0 = gp.y - pad;
			const float bx1 = gp.x + sz.x + pad, by1 = gp.y + sz.y + pad;
			const float ah = 26.0f, av = 12.0f;
			auto brk = [&](float sx, float sy) {
				const float cx = sx < 0.0f ? bx0 : bx1;
				const float cy = sy < 0.0f ? by0 : by1;
				const float dx = -sx, dy = -sy;
				PackedVector2Array p;
				p.push_back(Vector2(cx, cy + dy * (c_cut + av)));
				p.push_back(Vector2(cx, cy + dy * c_cut));
				p.push_back(Vector2(cx + dx * c_cut, cy));
				p.push_back(Vector2(cx + dx * (c_cut + ah), cy));
				draw_polyline(p, c_line, 1.7f, true);
			};
			brk(-1.0f, -1.0f);
			brk(1.0f, -1.0f);
			brk(-1.0f, 1.0f);
			brk(1.0f, 1.0f);
		};
		draw_double_corners(accent_box, amber_mid, 4.0f, 8.0f);
		draw_double_corners(cta_box, accent, 4.0f, 8.0f);
		return;
	}

	// Marco HUD abierto a la derecha (como en el arte conceptual):
	// espina doble a la izquierda + riel superior e inferior con marcas diagonales.
	const float x0 = panel_rect.position.x - 6.0f;
	const float y0 = panel_rect.position.y - 6.0f;
	const float x1 = panel_rect.position.x + panel_rect.size.x + 12.0f;
	const float y1 = panel_rect.position.y + panel_rect.size.y + 6.0f;
	const float cut = 24.0f;

	// Riel exterior abierto (arriba -> izquierda -> abajo).
	PackedVector2Array outer;
	outer.push_back(Vector2(x1 - 14.0f, y0));
	outer.push_back(Vector2(x0 + cut, y0));
	outer.push_back(Vector2(x0, y0 + cut));
	outer.push_back(Vector2(x0, y1 - cut));
	outer.push_back(Vector2(x0 + cut, y1));
	outer.push_back(Vector2(x1 - 14.0f, y1));
	draw_polyline(outer, amber_mid, 1.8f, true);

	// Riel interior paralelo en la espina izquierda.
	const float in = 7.0f;
	const float icut = 20.0f;
	PackedVector2Array inner;
	inner.push_back(Vector2(x0 + in + 150.0f, y0 + in));
	inner.push_back(Vector2(x0 + in + icut, y0 + in));
	inner.push_back(Vector2(x0 + in, y0 + in + icut));
	inner.push_back(Vector2(x0 + in, y1 - in - icut));
	inner.push_back(Vector2(x0 + in + icut, y1 - in));
	inner.push_back(Vector2(x0 + in + 160.0f, y1 - in));
	draw_polyline(inner, amber_dim, 1.2f, true);

	// Esquinas reforzadas brillantes a la izquierda.
	draw_line(Vector2(x0, y0 + cut + 54.0f), Vector2(x0, y0 + cut), accent, 3.0f);
	draw_line(Vector2(x0, y0 + cut), Vector2(x0 + cut, y0), accent, 3.0f, true);
	draw_line(Vector2(x0 + cut, y0), Vector2(x0 + cut + 74.0f, y0), accent, 3.0f);

	draw_line(Vector2(x0, y1 - cut - 54.0f), Vector2(x0, y1 - cut), accent, 3.0f);
	draw_line(Vector2(x0, y1 - cut), Vector2(x0 + cut, y1), accent, 3.0f, true);
	draw_line(Vector2(x0 + cut, y1), Vector2(x0 + cut + 74.0f, y1), accent, 3.0f);

	// Marcas diagonales tipo HUD en los rieles superior e inferior + cuadrito terminal.
	const float tick_x0 = x0 + (x1 - x0) * 0.56f;
	for (int i = 0; i < 6; i++) {
		const float tx = tick_x0 + i * 7.0f;
		draw_line(Vector2(tx, y0 + 5.0f), Vector2(tx + 4.0f, y0), amber_mid, 1.6f, true);
		draw_line(Vector2(tx, y1 - 5.0f), Vector2(tx + 4.0f, y1), amber_mid, 1.6f, true);
	}
	// Flechitas y nodos cuadrados al final de los rieles superior e inferior.
	draw_line(Vector2(x1 - 20.0f, y0 - 4.0f), Vector2(x1 - 14.0f, y0), amber_mid, 1.6f, true);
	draw_line(Vector2(x1 - 20.0f, y0 + 4.0f), Vector2(x1 - 14.0f, y0), amber_mid, 1.6f, true);
	draw_rect(Rect2(x1 - 4.0f, y0 - 3.5f, 7.0f, 7.0f), amber_mid, false, 1.4f);

	draw_line(Vector2(x1 - 20.0f, y1 - 4.0f), Vector2(x1 - 14.0f, y1), amber_mid, 1.6f, true);
	draw_line(Vector2(x1 - 20.0f, y1 + 4.0f), Vector2(x1 - 14.0f, y1), amber_mid, 1.6f, true);
	draw_rect(Rect2(x1 - 4.0f, y1 - 3.5f, 7.0f, 7.0f), amber_mid, false, 1.4f);

	// Muescas laterales sutiles en la espina izquierda.
	const float mid = (y0 + y1) * 0.5f;
	for (int i = 0; i < 5; i++) {
		const float yy = mid - 40.0f + i * 20.0f;
		draw_line(Vector2(x0 - 5.0f, yy), Vector2(x0 - 1.0f, yy), amber_dim, 2.0f);
	}

	// Destellos horizontales sutiles junto al titulo (estilo sci-fi).
	const float ty1 = panel_rect.position.y + 66.0f;
	const float ty2 = panel_rect.position.y + 148.0f;
	const Color glitch_cyan(0.45f, 0.8f, 0.95f, 0.26f);
	draw_line(Vector2(x0 + 18.0f, ty1), Vector2(x0 + 44.0f, ty1), amber_faint, 1.5f);
	draw_line(Vector2(x1 - 44.0f, ty1 + 6.0f), Vector2(x1 - 8.0f, ty1 + 6.0f), glitch_cyan, 1.5f);
	draw_line(Vector2(x0 + 14.0f, ty2), Vector2(x0 + 46.0f, ty2), glitch_cyan, 1.5f);
	draw_line(Vector2(x1 - 48.0f, ty2 - 4.0f), Vector2(x1 - 10.0f, ty2 - 4.0f), amber_faint, 1.5f);

	// Pulso luminoso que recorre el riel superior.
	const float k = std::fmod(t * 0.32f, 1.0f);
	const float sx = lerpf(x0 + cut, x1 - 16.0f, k);
	draw_circle(Vector2(sx, y0), 2.3f, Color(1.0f, 0.86f, 0.5f, 0.85f));
	draw_line(Vector2(std::max(x0 + cut, sx - 36.0f), y0), Vector2(sx, y0), Color(1.0f, 0.8f, 0.4f, 0.55f), 2.0f);
}

// ---------------------------------------------------------------- SkillNodeButton
void SkillNodeButton::setup_node(int p_skill_id, int p_state, bool p_is_root, float diameter) {
	skill_id = p_skill_id;
	visual_state = p_state;
	is_root = p_is_root;
	skill_icon = skill_icon_texture(skill_id);
	set_text("");
	set_flat(true);
	set_custom_minimum_size(Vector2(diameter, diameter));
	set_size(Vector2(diameter, diameter));
	set_focus_mode(FOCUS_ALL);
	Ref<StyleBoxEmpty> empty;
	empty.instantiate();
	add_theme_stylebox_override("normal", empty);
	add_theme_stylebox_override("hover", empty);
	add_theme_stylebox_override("pressed", empty);
	add_theme_stylebox_override("focus", empty);
	add_theme_stylebox_override("disabled", empty);
	set_process(true);
	queue_redraw();
}

void SkillNodeButton::_process(double delta) {
	pulse_t += float(delta);
	if (highlight_flash > 0.0f) {
		highlight_flash = std::max(0.0f, highlight_flash - float(delta) * 1.8f);
		queue_redraw();
	} else if (selected || has_focus() || is_hovered() || visual_state == SVS_AVAILABLE) {
		queue_redraw();
	}
}

void SkillNodeButton::draw_skill_glyph(const Vector2 &c, float r, const Color &col) {
	if (skill_icon.is_valid()) {
		const float icon_size = r * 1.72f;
		draw_texture_rect(skill_icon, Rect2(c - Vector2(icon_size * 0.5f, icon_size * 0.5f),
				Vector2(icon_size, icon_size)), false, col);
		return;
	}

	const float lw = std::max(1.5f, r * 0.115f);
	const Color dark_cut(0.08f, 0.12f, 0.18f, 1.0f);

	switch (skill_id) {
		case SK_RIFLE_BASE: { // Mira de calibracion
			draw_arc(c, r * 0.62f, 0.0f, TAU, 28, col, lw, true);
			draw_arc(c, r * 0.26f, 0.0f, TAU, 20, col, lw * 0.85f, true);
			draw_line(c + Vector2(0, -r * 0.82f), c + Vector2(0, -r * 0.34f), col, lw);
			draw_line(c + Vector2(0, r * 0.34f), c + Vector2(0, r * 0.82f), col, lw);
			draw_line(c + Vector2(-r * 0.82f, 0), c + Vector2(-r * 0.34f, 0), col, lw);
			draw_line(c + Vector2(r * 0.34f, 0), c + Vector2(r * 0.82f, 0), col, lw);
		} break;

		case SK_HEAVY_CALIBER: { // Proyectil pesado en diagonal
			PackedVector2Array b;
			b.push_back(c + Vector2(-r * 0.52f, r * 0.28f));
			b.push_back(c + Vector2(r * 0.12f, -r * 0.36f));
			b.push_back(c + Vector2(r * 0.56f, -r * 0.56f));
			b.push_back(c + Vector2(r * 0.36f, -r * 0.12f));
			b.push_back(c + Vector2(-r * 0.28f, r * 0.52f));
			draw_colored_polygon(b, col);
			draw_line(c + Vector2(-r * 0.62f, r * 0.38f), c + Vector2(-r * 0.38f, r * 0.62f), col, lw * 1.2f, true);
		} break;

		case SK_BURST_FIRE: { // Estrella de rafaga / fogonazo
			PackedVector2Array st;
			for (int i = 0; i < 16; i++) {
				const float a = i * TAU / 16.0f;
				const float rad = (i % 2 == 0) ? r * 0.68f : r * 0.30f;
				st.push_back(c + Vector2(std::cos(a), std::sin(a)) * rad);
			}
			draw_colored_polygon(st, col);
			draw_circle(c, r * 0.16f, dark_cut);
		} break;

		case SK_PRECISION_AFFINITY: { // Reticula de francotirador
			draw_arc(c, r * 0.58f, 0.0f, TAU, 28, col, lw, true);
			draw_circle(c, r * 0.14f, col);
			for (int i = 0; i < 4; i++) {
				const float a = i * PI * 0.5f;
				const Vector2 d(std::cos(a), std::sin(a));
				draw_line(c + d * r * 0.32f, c + d * r * 0.78f, col, lw);
			}
		} break;

		case SK_PIERCING: { // Bala atravesando blindaje con chispas
			draw_line(c + Vector2(-r * 0.10f, -r * 0.56f), c + Vector2(-r * 0.10f, r * 0.56f), col, lw * 1.1f);
			draw_line(c + Vector2(-r * 0.65f, r * 0.35f), c + Vector2(r * 0.58f, -r * 0.35f), col, lw * 1.7f, true);
			draw_line(c + Vector2(r * 0.05f, -r * 0.05f), c + Vector2(r * 0.25f, -r * 0.48f), col, lw * 0.9f);
			draw_line(c + Vector2(r * 0.08f, 0.0f), c + Vector2(r * 0.48f, r * 0.08f), col, lw * 0.9f);
		} break;

		case SK_ORBITAL: { // Haz orbital vertical cayendo con explosion
			draw_rect(Rect2(c.x - r * 0.11f, c.y - r * 0.68f, r * 0.22f, r * 0.85f), col, true);
			draw_arc(c + Vector2(0, r * 0.25f), r * 0.52f, 0.15f, PI - 0.15f, 16, col, lw * 1.2f, true);
			draw_line(c + Vector2(-r * 0.58f, r * 0.25f), c + Vector2(r * 0.58f, r * 0.25f), col, lw);
		} break;

		case SK_PRECISION_AMMO: { // Cartucho vertical dentro de mira
			draw_arc(c, r * 0.60f, 0.0f, TAU, 24, col, lw * 0.85f, true);
			draw_rect(Rect2(c.x - r * 0.14f, c.y - r * 0.12f, r * 0.28f, r * 0.50f), col, true);
			PackedVector2Array tip;
			tip.push_back(c + Vector2(-r * 0.14f, -r * 0.12f));
			tip.push_back(c + Vector2(0.0f, -r * 0.48f));
			tip.push_back(c + Vector2(r * 0.14f, -r * 0.12f));
			draw_colored_polygon(tip, col);
		} break;

		case SK_FRAME_BASE: { // Peto y hombreras de armadura pesada
			draw_circle(c + Vector2(0, -r * 0.36f), r * 0.18f, col); // casco
			PackedVector2Array chest;
			chest.push_back(c + Vector2(-r * 0.58f, -r * 0.14f));
			chest.push_back(c + Vector2(r * 0.58f, -r * 0.14f));
			chest.push_back(c + Vector2(r * 0.42f, r * 0.28f));
			chest.push_back(c + Vector2(r * 0.28f, r * 0.60f));
			chest.push_back(c + Vector2(-r * 0.28f, r * 0.60f));
			chest.push_back(c + Vector2(-r * 0.42f, r * 0.28f));
			draw_colored_polygon(chest, col);
			draw_line(c + Vector2(-r * 0.22f, r * 0.08f), c + Vector2(r * 0.22f, r * 0.08f), dark_cut, lw);
			draw_line(c + Vector2(0, -r * 0.08f), c + Vector2(0, r * 0.42f), dark_cut, lw);
		} break;

		case SK_TANK_FRAME: { // Torre / bastion almenado
			draw_rect(Rect2(c.x - r * 0.36f, c.y - r * 0.22f, r * 0.72f, r * 0.74f), col, true);
			for (int i = 0; i < 3; i++) {
				draw_rect(Rect2(c.x - r * 0.44f + i * r * 0.33f, c.y - r * 0.48f, r * 0.22f, r * 0.26f), col, true);
			}
			draw_rect(Rect2(c.x - r * 0.48f, c.y + r * 0.46f, r * 0.96f, r * 0.14f), col, true);
			draw_rect(Rect2(c.x - r * 0.12f, c.y + r * 0.08f, r * 0.24f, r * 0.38f), dark_cut, true);
		} break;

		case SK_MOBILITY_FRAME: { // Propulsor / cohete agil
			PackedVector2Array rk;
			rk.push_back(c + Vector2(r * 0.52f, -r * 0.52f));
			rk.push_back(c + Vector2(r * 0.24f, r * 0.08f));
			rk.push_back(c + Vector2(-r * 0.18f, r * 0.36f));
			rk.push_back(c + Vector2(-r * 0.36f, r * 0.18f));
			rk.push_back(c + Vector2(-r * 0.08f, -r * 0.24f));
			draw_colored_polygon(rk, col);
			// Aletas y estela
			draw_line(c + Vector2(-r * 0.06f, r * 0.24f), c + Vector2(r * 0.16f, r * 0.52f), col, lw * 1.3f);
			draw_line(c + Vector2(-r * 0.24f, r * 0.06f), c + Vector2(-r * 0.52f, -r * 0.16f), col, lw * 1.3f);
			draw_line(c + Vector2(-r * 0.34f, r * 0.34f), c + Vector2(-r * 0.62f, r * 0.62f), col, lw * 1.2f);
		} break;

		case SK_REACTIVE_ARMOR: { // Escudo con destello reactivo interior
			PackedVector2Array sh;
			sh.push_back(c + Vector2(0, -r * 0.62f));
			sh.push_back(c + Vector2(r * 0.52f, -r * 0.40f));
			sh.push_back(c + Vector2(r * 0.44f, r * 0.18f));
			sh.push_back(c + Vector2(0, r * 0.64f));
			sh.push_back(c + Vector2(-r * 0.44f, r * 0.18f));
			sh.push_back(c + Vector2(-r * 0.52f, -r * 0.40f));
			sh.push_back(c + Vector2(0, -r * 0.62f));
			draw_polyline(sh, col, lw * 1.15f, true);
			for (int i = 0; i < 4; i++) {
				const float a = i * PI * 0.25f;
				const Vector2 d(std::cos(a), std::sin(a));
				draw_line(c - d * r * 0.26f, c + d * r * 0.26f, col, lw * 0.9f);
			}
		} break;

		case SK_ENERGY_SHIELD: { // Escudo solido de energia
			PackedVector2Array sh;
			sh.push_back(c + Vector2(0, -r * 0.62f));
			sh.push_back(c + Vector2(r * 0.52f, -r * 0.38f));
			sh.push_back(c + Vector2(r * 0.44f, r * 0.18f));
			sh.push_back(c + Vector2(0, r * 0.64f));
			sh.push_back(c + Vector2(-r * 0.44f, r * 0.18f));
			sh.push_back(c + Vector2(-r * 0.52f, -r * 0.38f));
			draw_colored_polygon(sh, col);
			draw_line(c + Vector2(0, -r * 0.44f), c + Vector2(0, r * 0.44f), dark_cut, lw);
		} break;

		case SK_ABSORPTION_PLATES: { // Placas superpuestas de blindaje
			for (int i = -1; i <= 1; i++) {
				const Vector2 off(i * r * 0.18f, -i * r * 0.08f);
				PackedVector2Array pl;
				pl.push_back(c + off + Vector2(-r * 0.22f, -r * 0.42f));
				pl.push_back(c + off + Vector2(r * 0.26f, -r * 0.22f));
				pl.push_back(c + off + Vector2(r * 0.22f, r * 0.42f));
				pl.push_back(c + off + Vector2(-r * 0.26f, r * 0.22f));
				pl.push_back(c + off + Vector2(-r * 0.22f, -r * 0.42f));
				if (i == 1) {
					draw_colored_polygon(pl, col);
				} else {
					draw_polyline(pl, col, lw, true);
				}
			}
		} break;

		case SK_CORE_BASE: { // Iman en herradura (U)
			draw_arc(c + Vector2(0, r * 0.06f), r * 0.42f, 0.0f, PI, 18, col, lw * 2.1f, true);
			draw_line(c + Vector2(-r * 0.42f, -r * 0.44f), c + Vector2(-r * 0.42f, r * 0.06f), col, lw * 2.1f);
			draw_line(c + Vector2(r * 0.42f, -r * 0.44f), c + Vector2(r * 0.42f, r * 0.06f), col, lw * 2.1f);
			draw_line(c + Vector2(-r * 0.54f, -r * 0.30f), c + Vector2(-r * 0.30f, -r * 0.30f), dark_cut, lw);
			draw_line(c + Vector2(r * 0.30f, -r * 0.30f), c + Vector2(r * 0.54f, -r * 0.30f), dark_cut, lw);
		} break;

		case SK_REGENERATOR: { // Arco de regeneracion + cruz medica '+'
			draw_arc(c, r * 0.56f, -PI * 0.35f, PI * 1.35f, 24, col, lw * 1.1f, true);
			draw_line(c + Vector2(-r * 0.24f, 0), c + Vector2(r * 0.24f, 0), col, lw * 1.4f);
			draw_line(c + Vector2(0, -r * 0.24f), c + Vector2(0, r * 0.24f), col, lw * 1.4f);
		} break;

		case SK_EXTRACTOR: { // Capsula / contenedor extractor de nucleos
			draw_rect(Rect2(c.x - r * 0.30f, c.y - r * 0.54f, r * 0.60f, r * 0.14f), col, true);
			draw_rect(Rect2(c.x - r * 0.34f, c.y + r * 0.42f, r * 0.68f, r * 0.14f), col, true);
			PackedVector2Array jar;
			jar.push_back(c + Vector2(-r * 0.24f, -r * 0.38f));
			jar.push_back(c + Vector2(r * 0.24f, -r * 0.38f));
			jar.push_back(c + Vector2(r * 0.36f, r * 0.40f));
			jar.push_back(c + Vector2(-r * 0.36f, r * 0.40f));
			jar.push_back(c + Vector2(-r * 0.24f, -r * 0.38f));
			draw_polyline(jar, col, lw * 1.1f, true);
			draw_circle(c + Vector2(0, r * 0.04f), r * 0.16f, col);
		} break;

		case SK_MISSILE_NETWORK: { // Par de misiles buscadores paralelos
			for (int i = -1; i <= 1; i += 2) {
				const Vector2 o(i * r * 0.20f, i * r * 0.14f);
				draw_line(c + o + Vector2(-r * 0.34f, r * 0.34f), c + o + Vector2(r * 0.28f, -r * 0.28f), col, lw * 1.6f, true);
				draw_circle(c + o + Vector2(r * 0.32f, -r * 0.32f), lw * 0.9f, col);
			}
		} break;

		case SK_SHOCKWAVE: { // Ondas de choque laterales + pulso central
			draw_circle(c, r * 0.17f, col);
			for (int i = 1; i <= 2; i++) {
				const float rad = r * (0.28f + i * 0.20f);
				draw_arc(c, rad, -0.75f, 0.75f, 12, col, lw, true);
				draw_arc(c, rad, PI - 0.75f, PI + 0.75f, 12, col, lw, true);
			}
		} break;

		case SK_DRONES: { // Dron cuadricoptero en X
			draw_line(c + Vector2(-r * 0.36f, -r * 0.36f), c + Vector2(r * 0.36f, r * 0.36f), col, lw * 1.1f);
			draw_line(c + Vector2(r * 0.36f, -r * 0.36f), c + Vector2(-r * 0.36f, r * 0.36f), col, lw * 1.1f);
			draw_circle(c, r * 0.18f, col);
			for (float sx : { -1.0f, 1.0f }) {
				for (float sy : { -1.0f, 1.0f }) {
					draw_arc(c + Vector2(sx * r * 0.40f, sy * r * 0.40f), r * 0.16f, 0.0f, TAU, 14, col, lw * 0.9f, true);
				}
			}
		} break;

		case SK_CHAIN_LIGHTNING: { // Rayo electrico en zigzag
			PackedVector2Array bolt;
			bolt.push_back(c + Vector2(r * 0.14f, -r * 0.64f));
			bolt.push_back(c + Vector2(-r * 0.34f, r * 0.04f));
			bolt.push_back(c + Vector2(r * 0.04f, r * 0.04f));
			bolt.push_back(c + Vector2(-r * 0.16f, r * 0.64f));
			bolt.push_back(c + Vector2(r * 0.36f, -r * 0.06f));
			bolt.push_back(c + Vector2(-r * 0.02f, -r * 0.06f));
			draw_colored_polygon(bolt, col);
		} break;

		case SK_MISSILE_PAYLOAD: { // Ojiva pesada de misil
			PackedVector2Array m;
			m.push_back(c + Vector2(r * 0.54f, -r * 0.54f));
			m.push_back(c + Vector2(r * 0.28f, -r * 0.02f));
			m.push_back(c + Vector2(-r * 0.22f, r * 0.48f));
			m.push_back(c + Vector2(-r * 0.48f, r * 0.22f));
			m.push_back(c + Vector2(r * 0.02f, -r * 0.28f));
			draw_colored_polygon(m, col);
			draw_line(c + Vector2(-r * 0.14f, r * 0.42f), c + Vector2(r * 0.08f, r * 0.64f), col, lw * 1.4f);
			draw_line(c + Vector2(-r * 0.42f, r * 0.14f), c + Vector2(-r * 0.64f, -r * 0.08f), col, lw * 1.4f);
		} break;

		default: {
			draw_circle(c, r * 0.35f, col);
		} break;
	}
}

void SkillNodeButton::_draw() {
	const Vector2 sz = get_size();
	const Vector2 c = sz * 0.5f;
	const float r_outer = std::min(sz.x, sz.y) * 0.46f;
	const bool hot = selected || has_focus() || is_hovered();

	Color ring_col(0.76f, 0.84f, 0.94f);
	Color fill_col(0.16f, 0.24f, 0.38f, 0.95f);
	Color glyph_col(0.90f, 0.95f, 1.0f);
	Color halo_col(0.65f, 0.78f, 0.95f, 0.22f);

	if (visual_state == SVS_ACQUIRED) {
		ring_col = Color(0.32f, 0.96f, 0.56f);
		fill_col = Color(0.06f, 0.28f, 0.16f, 0.96f);
		glyph_col = Color(0.86f, 1.0f, 0.90f);
		halo_col = Color(0.25f, 0.95f, 0.52f, 0.32f);
	} else if (visual_state == SVS_AVAILABLE) {
		ring_col = Color(1.0f, 0.80f, 0.24f);
		fill_col = Color(0.42f, 0.28f, 0.05f, 0.96f);
		glyph_col = Color(1.0f, 0.94f, 0.72f);
		halo_col = Color(1.0f, 0.76f, 0.18f, 0.36f);
	} else if (visual_state == SVS_CLOSED) {
		ring_col = Color(0.95f, 0.32f, 0.32f);
		fill_col = Color(0.24f, 0.06f, 0.08f, 0.95f);
		glyph_col = Color(0.95f, 0.58f, 0.58f);
		halo_col = Color(0.95f, 0.25f, 0.25f, 0.28f);
	}

	// Halo pulsante exterior cuando esta seleccionado, enfocado o disponible
	if (highlight_flash > 0.0f) {
		draw_circle(c, r_outer + 7.0f, Color(0.35f, 0.95f, 1.0f, 0.55f * highlight_flash));
		draw_arc(c, r_outer + 5.0f, 0.0f, TAU, 36, Color(0.65f, 0.98f, 1.0f, highlight_flash), 3.0f, true);
	} else if (hot) {
		const float p = 0.80f + 0.20f * std::sin(pulse_t * 4.5f);
		draw_circle(c, r_outer + 5.0f, Color(halo_col.r, halo_col.g, halo_col.b, halo_col.a * p * 1.35f));
		draw_arc(c, r_outer + 3.5f, 0.0f, TAU, 36, Color(1.0f, 0.94f, 0.72f, 0.85f * p), 2.2f, true);
	} else if (visual_state == SVS_AVAILABLE) {
		const float p = 0.70f + 0.30f * std::sin(pulse_t * 3.0f);
		draw_circle(c, r_outer + 3.5f, Color(halo_col.r, halo_col.g, halo_col.b, halo_col.a * p));
	}

	// Disco de fondo + doble anillo concéntrico (igual a los medallones de la referencia)
	draw_circle(c, r_outer, Color(0.05f, 0.08f, 0.13f, 0.98f));
	draw_circle(c, r_outer * 0.82f, fill_col);
	draw_arc(c, r_outer, 0.0f, TAU, 36, ring_col, is_root ? 3.0f : 2.5f, true);
	draw_arc(c, r_outer * 0.79f, 0.0f, TAU, 32, Color(ring_col.r, ring_col.g, ring_col.b, 0.88f), 1.8f, true);

	// Glifo vectorial propio de la habilidad
	draw_skill_glyph(c, r_outer * 0.68f, glyph_col);

	// Insignia circular pequena arriba a la derecha (candado en bloqueadas, X en cerradas, check en adquiridas)
	if (visual_state == SVS_LOCKED || visual_state == SVS_CLOSED || visual_state == SVS_ACQUIRED) {
		const Vector2 bc = c + Vector2(r_outer * 0.68f, -r_outer * 0.68f);
		const float br = std::max(6.8f, r_outer * 0.31f);
		const Color b_bg = visual_state == SVS_CLOSED ? Color(0.28f, 0.06f, 0.08f)
				: (visual_state == SVS_ACQUIRED ? Color(0.06f, 0.28f, 0.16f) : Color(0.10f, 0.16f, 0.26f));
		draw_circle(bc, br, b_bg);
		draw_arc(bc, br, 0.0f, TAU, 20, ring_col, 1.6f, true);

		if (visual_state == SVS_LOCKED) {
			Ref<Texture2D> lock_icon = lock_icon_texture();
			if (lock_icon.is_valid()) {
				const float icon_size = br * 1.15f;
				draw_texture_rect(lock_icon, Rect2(bc - Vector2(icon_size * 0.5f, icon_size * 0.5f),
						Vector2(icon_size, icon_size)), false, glyph_col);
			} else {
				draw_rect(Rect2(bc.x - br * 0.40f, bc.y - br * 0.04f, br * 0.80f, br * 0.56f), glyph_col, true);
				draw_arc(bc + Vector2(0, -br * 0.08f), br * 0.26f, PI, TAU, 10, glyph_col, 1.4f, true);
			}
		} else if (visual_state == SVS_CLOSED) {
			// X de rama bloqueada
			const float d = br * 0.36f;
			draw_line(bc + Vector2(-d, -d), bc + Vector2(d, d), glyph_col, 1.6f, true);
			draw_line(bc + Vector2(d, -d), bc + Vector2(-d, d), glyph_col, 1.6f, true);
		} else if (visual_state == SVS_ACQUIRED) {
			// Check ✓
			draw_line(bc + Vector2(-br * 0.38f, 0.0f), bc + Vector2(-br * 0.08f, br * 0.32f), glyph_col, 1.8f, true);
			draw_line(bc + Vector2(-br * 0.08f, br * 0.32f), bc + Vector2(br * 0.42f, -br * 0.28f), glyph_col, 1.8f, true);
		}
	}
}

Ref<Texture2D> skill_category_icon_texture(int category) {
	if (category < 0 || category >= 3) {
		return Ref<Texture2D>();
	}
	if (!category_icon_attempted[category]) {
		category_icon_attempted[category] = true;
		category_icon_cache[category] = load_png_icon(CATEGORY_ICON_PATHS[category]);
	}
	return category_icon_cache[category];
}

// ---------------------------------------------------------------- SkillTreeCanvas
void SkillTreeCanvas::_draw() {
	// 1. Pistas de circuito impreso alrededor del medallon raiz
	if (root_center.x > 0.0f) {
		const Color c_line = circuit_color;
		const Color c_node(circuit_color.r, circuit_color.g, circuit_color.b, std::min(1.0f, circuit_color.a * 1.4f));
		for (float s : { -1.0f, 1.0f }) {
			const float x_start = root_center.x + s * (root_radius + 4.0f);
			// Pista superior
			PackedVector2Array p1;
			p1.push_back(Vector2(x_start, root_center.y - 11.0f));
			p1.push_back(Vector2(x_start + s * 36.0f, root_center.y - 11.0f));
			p1.push_back(Vector2(x_start + s * 48.0f, root_center.y - 22.0f));
			p1.push_back(Vector2(x_start + s * 102.0f, root_center.y - 22.0f));
			draw_polyline(p1, c_line, 1.5f, true);
			draw_circle(Vector2(x_start + s * 105.0f, root_center.y - 22.0f), 2.8f, c_node);

			// Pista central
			draw_line(Vector2(x_start + s * 2.0f, root_center.y), Vector2(x_start + s * 122.0f, root_center.y), c_line, 1.5f);
			draw_circle(Vector2(x_start + s * 125.0f, root_center.y), 2.8f, c_node);

			// Pista inferior
			PackedVector2Array p3;
			p3.push_back(Vector2(x_start, root_center.y + 11.0f));
			p3.push_back(Vector2(x_start + s * 30.0f, root_center.y + 11.0f));
			p3.push_back(Vector2(x_start + s * 42.0f, root_center.y + 23.0f));
			p3.push_back(Vector2(x_start + s * 88.0f, root_center.y + 23.0f));
			draw_polyline(p3, c_line, 1.5f, true);
			draw_circle(Vector2(x_start + s * 91.0f, root_center.y + 23.0f), 2.8f, c_node);
		}
	}

	// 2. Conectores ortogonales blancos/coloreados con puntas de flecha ▼ hacia cada hijo
	for (const SkillBranchGroup &g : branches) {
		if (g.child_tops.empty()) {
			continue;
		}
		if (g.child_tops.size() == 1 && std::fabs(g.child_tops[0].x - g.parent_bottom.x) < 2.0f) {
			const Vector2 tip = g.child_tops[0];
			const Color col = g.child_colors.empty() ? g.trunk_color : g.child_colors[0];
			draw_line(g.parent_bottom, tip - Vector2(0, 5.0f), col, 2.2f, true);
			PackedVector2Array arr;
			arr.push_back(tip);
			arr.push_back(tip + Vector2(-4.8f, -7.5f));
			arr.push_back(tip + Vector2(4.8f, -7.5f));
			draw_colored_polygon(arr, col);
			continue;
		}

		const float junction_y = g.parent_bottom.y + (g.child_tops.front().y - g.parent_bottom.y) * 0.36f;
		draw_line(g.parent_bottom, Vector2(g.parent_bottom.x, junction_y), g.trunk_color, 2.2f, true);

		float min_x = g.parent_bottom.x, max_x = g.parent_bottom.x;
		for (const Vector2 &ct : g.child_tops) {
			min_x = std::min(min_x, ct.x);
			max_x = std::max(max_x, ct.x);
		}
		if (max_x - min_x > 1.0f) {
			draw_line(Vector2(min_x, junction_y), Vector2(max_x, junction_y), g.trunk_color, 2.2f, true);
		}

		for (size_t i = 0; i < g.child_tops.size(); i++) {
			const Vector2 tip = g.child_tops[i];
			const Color col = i < g.child_colors.size() ? g.child_colors[i] : g.trunk_color;
			draw_line(Vector2(tip.x, junction_y), tip - Vector2(0, 5.0f), col, 2.2f, true);
			PackedVector2Array arr;
			arr.push_back(tip);
			arr.push_back(tip + Vector2(-4.8f, -7.5f));
			arr.push_back(tip + Vector2(4.8f, -7.5f));
			draw_colored_polygon(arr, col);
		}
	}
}

// ---------------------------------------------------------------- LevelUpHeaderCanvas
void LevelUpHeaderCanvas::_process(double delta) {
	t += float(delta);
	queue_redraw();
}

void LevelUpHeaderCanvas::_draw() {
	const Color gold(1.0f, 0.78f, 0.22f, 0.95f);
	const Color gold_glow(1.0f, 0.72f, 0.16f, 0.28f);

	// Barras oblicuas doradas brillantes \ SUBISTE DE NIVEL! / a los lados del banner
	if (banner_box != nullptr && banner_box->is_inside_tree()) {
		const Vector2 bp = banner_box->get_global_position() - get_global_position();
		const Vector2 bs = banner_box->get_size();
		if (bs.x > 0.0f) {
			const Vector2 l_top(bp.x - 14.0f, bp.y + 2.0f);
			const Vector2 l_bot(bp.x - 4.0f, bp.y + bs.y - 2.0f);
			draw_line(l_top, l_bot, gold_glow, 9.0f, true);
			draw_line(l_top, l_bot, gold, 3.6f, true);

			const Vector2 r_top(bp.x + bs.x + 14.0f, bp.y + 2.0f);
			const Vector2 r_bot(bp.x + bs.x + 4.0f, bp.y + bs.y - 2.0f);
			draw_line(r_top, r_bot, gold_glow, 9.0f, true);
			draw_line(r_top, r_bot, gold, 3.6f, true);
		}
	}

	// Tronco dorado horizontal que reparte 3 flechas ▼ hacia ARMAMENTO, CHASIS y SISTEMAS
	if (category_badges.size() == 3) {
		Vector2 tops[3];
		bool ok = true;
		for (int i = 0; i < 3; i++) {
			Control *b = category_badges[i];
			if (b == nullptr || !b->is_inside_tree() || b->get_size().x <= 0.0f) {
				ok = false;
				break;
			}
			const Vector2 gp = b->get_global_position() - get_global_position();
			tops[i] = Vector2(gp.x + b->get_size().x * 0.5f, gp.y - 2.0f);
		}
		if (ok) {
			const float bar_y = tops[1].y - 10.0f;
			draw_line(Vector2(tops[1].x, bar_y - 7.0f), Vector2(tops[1].x, bar_y), gold, 2.2f);
			draw_line(Vector2(tops[0].x, bar_y), Vector2(tops[2].x, bar_y), gold, 2.2f);
			for (int i = 0; i < 3; i++) {
				draw_line(Vector2(tops[i].x, bar_y), tops[i] - Vector2(0, 4.0f), gold, 2.2f);
				PackedVector2Array arr;
				arr.push_back(tops[i] + Vector2(0, 1.0f));
				arr.push_back(tops[i] + Vector2(-4.8f, -6.5f));
				arr.push_back(tops[i] + Vector2(4.8f, -6.5f));
				draw_colored_polygon(arr, gold);
			}
		}
	}
}

} // namespace cc

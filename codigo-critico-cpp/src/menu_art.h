// Piezas graficas de la pantalla de inicio dibujadas por codigo:
// - MenuIcon: iconos vectoriales pequenos (mira, disquete, trofeo, apagado...).
// - MenuFrame: marco decorativo tipo HUD alrededor del panel izquierdo.
// Solo dibujan; no contienen logica de juego.
#pragma once

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <vector>

namespace cc {

enum MenuIconKind {
	MI_CROSSHAIR,
	MI_SAVE,
	MI_FLOPPY,
	MI_TROPHY,
	MI_POWER,
	MI_SHIELD,
	MI_STAR,
	MI_CLOCK,
	MI_SKULL,
	MI_TRASH,
	MI_BACK,
	MI_ID_CARD,
	MI_PLAY_FRAME,
	MI_WASD,
	MI_RIFLE_SCOPE,
	MI_URN,
	MI_BREACH,
	MI_TARGET_PLAY,
	MI_CHIP,
};

enum MenuFrameMode {
	MF_LEFT_OPEN = 0,
	MF_MODAL_BOX = 1,
	MF_LEADERBOARD = 2,
	MF_TUTORIAL = 3,
};

class MenuIcon : public godot::Control {
	GDCLASS(MenuIcon, godot::Control)

public:
	int kind = MI_CROSSHAIR;
	godot::Color color = godot::Color(0.95f, 0.7f, 0.25f);
	godot::Color hot_color = godot::Color(1.0f, 0.78f, 0.28f);
	bool use_parent_hot = false;
	godot::Ref<godot::Texture2D> icon_texture;

	void setup(int p_kind, const godot::Color &p_color, float p_size);
	void setup_texture(const godot::Ref<godot::Texture2D> &p_texture, const godot::Color &p_color, float p_size);
	void set_hot_color(const godot::Color &p_hot);
	void _process(double delta) override;
	void _draw() override;

protected:
	static void _bind_methods() {}

private:
	bool last_hot = false;
};

class MenuFrame : public godot::Control {
	GDCLASS(MenuFrame, godot::Control)

public:
	godot::Control *panel = nullptr; // panel que rodea el marco (hermano en la escena)
	godot::Control *accent_box = nullptr; // caja interior opcional con esquinas dobles (ej. LineEdit)
	godot::Control *cta_box = nullptr; // boton principal opcional con marco exterior (ej. Comenzar)
	std::vector<godot::Control *> sub_cards; // tarjetas interiores (ej. las 4 cajas de Guia Rapida)
	int mode = MF_LEFT_OPEN;
	float header_divider_offset = 0.0f; // > 0 dibuja linea divisoria HUD bajo el titulo del modal
	bool draw_screen_reticle = false; // dibuja marco tecnico tenue en los bordes 16:9 de la pantalla

	void _ready() override;
	void _process(double delta) override;
	void _draw() override;

protected:
	static void _bind_methods() {}

private:
	float t = 0.0f;
};

// Estados visuales de cada nodo del arbol de mejoras.
enum SkillVisualState {
	SVS_LOCKED = 0, // Gris azulado + candado
	SVS_AVAILABLE = 1, // Dorado brillante
	SVS_ACQUIRED = 2, // Verde esmeralda
	SVS_CLOSED = 3, // Rojo rama cerrada
};

// Medallon circular interactivo de habilidad (dibujado 100% por codigo con su icono propio).
class SkillNodeButton : public godot::Button {
	GDCLASS(SkillNodeButton, godot::Button)

public:
	int skill_id = 0;
	int visual_state = SVS_LOCKED;
	bool is_root = false;
	bool selected = false;
	float highlight_flash = 0.0f; // destello temporal al pulsar [P] Requisito
	godot::Ref<godot::Texture2D> skill_icon;

	void setup_node(int p_skill_id, int p_state, bool p_is_root, float diameter);
	void _process(double delta) override;
	void _draw() override;

protected:
	static void _bind_methods() {}

private:
	float pulse_t = 0.0f;
	void draw_skill_glyph(const godot::Vector2 &c, float r, const godot::Color &col);
};

godot::Ref<godot::Texture2D> skill_category_icon_texture(int category);

struct SkillBranchGroup {
	godot::Vector2 parent_bottom;
	std::vector<godot::Vector2> child_tops;
	std::vector<godot::Color> child_colors;
	godot::Color trunk_color;
};

// Lienzo de fondo de cada columna (Armamento / Chasis / Sistemas):
// dibuja pistas de circuito alrededor del nodo raiz y flechas ortogonales padre -> hijos.
class SkillTreeCanvas : public godot::Control {
	GDCLASS(SkillTreeCanvas, godot::Control)

public:
	godot::Vector2 root_center;
	float root_radius = 28.0f;
	godot::Color circuit_color = godot::Color(1.0f, 0.5f, 0.2f, 0.35f);
	std::vector<SkillBranchGroup> branches;

	void _draw() override;

protected:
	static void _bind_methods() {}
};

// Lienzo decorativo superior del panel de subida de nivel:
// dibuja las barras oblicuas doradas de "SUBISTE DE NIVEL!" y la linea con 3 flechas
// que baja hacia ARMAMENTO, CHASIS y SISTEMAS.
class LevelUpHeaderCanvas : public godot::Control {
	GDCLASS(LevelUpHeaderCanvas, godot::Control)

public:
	godot::Control *banner_box = nullptr;
	std::vector<godot::Control *> category_badges;

	void _process(double delta) override;
	void _draw() override;

protected:
	static void _bind_methods() {}

private:
	float t = 0.0f;
};

} // namespace cc

#include "game.h"

#include "audio_manager.h"
#include "game_data.h"
#include "hud.h"
#include "mesh_util.h"
#include "player.h"
#include "util.h"

#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>

using namespace godot;

namespace cc {

static const Vector3 CAM_OFFSET(0, 15, 10);
static const Vector2 BOSS_HAZARD_OFFSETS[] = {
	Vector2(-7.0f, -6.0f),
	Vector2(7.0f, 5.0f),
	Vector2(-6.0f, 7.0f),
	Vector2(7.0f, -7.0f),
	Vector2(-8.0f, 1.0f),
	Vector2(1.0f, 12.0f),
	Vector2(12.0f, -1.0f),
	Vector2(-12.0f, 9.0f),
};
static constexpr float BOSS_HAZARD_RADIUS = 3.2f;
static constexpr float PLASMA_GRENADE_RADIUS = 8.5f;
static constexpr float JAR_OPEN_SECONDS = 2.0f;
static constexpr float JAR_INTERACTION_RADIUS = 1.8f;
static constexpr float JAR_STATIONARY_STEP = 0.02f;
static constexpr float JAR_TRAP_CHANCE = 0.2f;
static constexpr float JAR_TRAP_DAMAGE = 10.0f;
static constexpr float JAR_TRAP_SLOW_MULTIPLIER = 0.7f;
static constexpr float JAR_TRAP_SLOW_SECONDS = 4.0f;
static constexpr float JAR_TRAP_CORE_LOSS = 3.0f;

const UpgradeDef Game::UPGRADES[U_COUNT] = {
	{ "Calibre mayor", "+20% dano de todas las armas", 99, false },
	{ "Gatillo ligero", "+15% cadencia del rifle", 10, false },
	{ "Rafaga", "+1 proyectil por disparo", 5, false },
	{ "Perforacion", "Las balas atraviesan +1 enemigo", 5, false },
	{ "Municion critica", "+10% probabilidad de critico (dano x2)", 5, false },
	{ "Servo-piernas", "+10% velocidad", 5, false },
	{ "Placas de blindaje", "+25 vida maxima", 99, false },
	{ "Iman", "+30% radio de recoleccion", 5, false },
	{ "Bombardeo orbital", "Explosiones desde la orbita", 8, true },
	{ "Drones de escolta", "+1 dron que gira a tu alrededor", 6, true },
	{ "Pulso de choque", "Onda que dana y empuja a los enemigos cercanos", 6, true },
	{ "Rayo en cadena", "Descarga que salta de enemigo en enemigo", 6, true },
	{ "Misiles buscadores", "Misiles que persiguen y explotan", 6, true },
	{ "Escudo de energia", "Barrera que absorbe dano y se recarga sola", 5, true },
	{ "Botiquin", "Recupera 50% de vida", 99, false },
};

const SkillDef Game::SKILLS[S_COUNT] = {
	{ "Calibracion del rifle", "+15% dano por nivel, pero -2% vida maxima por nivel", SK_ARMAMENT, -1, 2, 2, 0 },
	{ "Afinidad: calibre pesado", "+65% dano, pero dispara 15% mas lento", SK_ARMAMENT, SK_RIFLE_BASE, 6, 1, 1 },
	{ "Afinidad: rafaga", "+2 proyectiles y 20% mas cadencia, pero -12% dano", SK_ARMAMENT, SK_RIFLE_BASE, 6, 1, 1 },
	{ "Municion perforante", "+1 enemigo atravesado, pero -3% dano por nivel", SK_ARMAMENT, SK_HEAVY_CALIBER, 7, 2, 0 },
	{ "Bombardeo orbital", "Desbloquea explosiones orbitales, pero -2% velocidad", SK_ARMAMENT, SK_BURST_FIRE, 8, 1, 0 },
	{ "Estructura reforzada", "+20% vida maxima por nivel, pero -4% velocidad por nivel", SK_CHASSIS, -1, 2, 2, 0 },
	{ "Afinidad: bastion", "+60% vida maxima, pero -10% velocidad", SK_CHASSIS, SK_FRAME_BASE, 6, 1, 2 },
	{ "Afinidad: movilidad", "+35% velocidad, pero -8% vida maxima", SK_CHASSIS, SK_FRAME_BASE, 6, 1, 2 },
	{ "Escudo de energia", "Desbloquea un escudo, pero -5% cadencia", SK_CHASSIS, SK_TANK_FRAME, 8, 1, 0 },
	{ "Recoleccion magnetica", "+20% radio por nivel, pero -2% dano por nivel", SK_SYSTEMS, -1, 2, 2, 0 },
	{ "Afinidad: regeneracion", "+1 vida/s, pero -3% vida maxima", SK_SYSTEMS, SK_CORE_BASE, 6, 1, 3 },
	{ "Afinidad: extractor", "+50% nucleos, pero -5% vida maxima", SK_SYSTEMS, SK_CORE_BASE, 6, 1, 3 },
	{ "Pulso de choque", "Desbloquea una onda que empuja y dana, pero -2% velocidad", SK_SYSTEMS, SK_REGENERATOR, 8, 1, 0 },
	{ "Drones de escolta", "Desbloquea drones de ataque, pero -2% dano", SK_SYSTEMS, SK_EXTRACTOR, 8, 1, 0 },
	{ "Rayo en cadena", "Desbloquea una descarga entre enemigos, pero -2% vida maxima", SK_SYSTEMS, SK_EXTRACTOR, 9, 1, 0 },
	{ "Afinidad: precision", "+15% probabilidad de critico, pero -8% cadencia", SK_ARMAMENT, SK_RIFLE_BASE, 7, 1, 1 },
	{ "Municion de precision", "+8% probabilidad de critico por nivel, pero -2% dano por nivel", SK_ARMAMENT, SK_PRECISION_AFFINITY, 8, 2, 0 },
	{ "Afinidad: armadura reactiva", "+10% reduccion de dano, pero -5% velocidad", SK_CHASSIS, SK_FRAME_BASE, 7, 1, 2 },
	{ "Placas de absorcion", "+5% reduccion de dano por nivel, pero -2% vida maxima por nivel", SK_CHASSIS, SK_REACTIVE_ARMOR, 8, 2, 0 },
	{ "Red de misiles", "Desbloquea misiles buscadores, pero -3% vida maxima", SK_SYSTEMS, SK_CORE_BASE, 7, 1, 3 },
	{ "Carga de misiles", "+1 nivel de misiles, pero -2% velocidad por nivel", SK_SYSTEMS, SK_MISSILE_NETWORK, 8, 2, 0 },
};

static const PassiveItemDef PASSIVE_ITEMS[] = {
	{ "Municion ligera", "+8% dano por acumulacion", PC_ATTACK, PR_COMMON, PE_DAMAGE, 3, 0.08f, Color(0.55f, 0.82f, 1.0f) },
	{ "Lente de rastreo", "+8% probabilidad de critico por acumulacion", PC_ATTACK, PR_RARE, PE_CRIT_CHANCE, 2, 0.08f, Color(0.7f, 0.45f, 1.0f) },
	{ "Cargador expandido", "+1 proyectil", PC_ATTACK, PR_EPIC, PE_PROJECTILE, 1, 1.0f, Color(1.0f, 0.68f, 0.2f) },
	{ "Placa medica", "+12% vida maxima por acumulacion", PC_DEFENSE, PR_COMMON, PE_MAX_HP, 3, 0.12f, Color(0.55f, 0.82f, 1.0f) },
	{ "Malla reactiva", "+5% reduccion de dano por acumulacion", PC_DEFENSE, PR_RARE, PE_DAMAGE_REDUCTION, 3, 0.05f, Color(0.7f, 0.45f, 1.0f) },
	{ "Escudo auxiliar", "+20 capacidad de escudo por acumulacion", PC_DEFENSE, PR_EPIC, PE_SHIELD, 2, 20.0f, Color(1.0f, 0.68f, 0.2f) },
	{ "Bobina magnetica", "+20% radio de recoleccion por acumulacion", PC_UTILITY, PR_COMMON, PE_MAGNET, 3, 0.20f, Color(0.55f, 0.82f, 1.0f) },
	{ "Nucleo extractor", "+20% nucleos obtenidos por acumulacion", PC_UTILITY, PR_RARE, PE_CORE_MULT, 2, 0.20f, Color(0.7f, 0.45f, 1.0f) },
	{ "Servo optimizado", "+10% velocidad por acumulacion", PC_UTILITY, PR_EPIC, PE_SPEED, 2, 0.10f, Color(1.0f, 0.68f, 0.2f) },
};

// ---------------------------------------------------------------- shaders de los lotes
// Opaco con luz: el color de instancia es el albedo; INSTANCE_CUSTOM lleva
// (destello, emision, metalico). Un borde de luz (rim) separa las siluetas del suelo.
static const char *SHADER_LIT = R"(
shader_type spatial;
varying vec4 cust;
void vertex() {
	cust = INSTANCE_CUSTOM;
}
void fragment() {
	ALBEDO = COLOR.rgb;
	METALLIC = cust.b;
	ROUGHNESS = 0.45;
	float rim = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 2.5);
	// Borde de luz bicolor (turquesa arriba/izquierda, magenta abajo/derecha) como en
	// el arte conceptual; cust.a decide cuanto se aplica (solo enemigos).
	vec3 rim_color = mix(vec3(0.1, 0.95, 0.8), vec3(1.0, 0.2, 0.75), smoothstep(-0.35, 0.35, NORMAL.x - NORMAL.y * 0.6));
	// La emision se atenua para que el bloom no queme los colores hasta el blanco.
	EMISSION = COLOR.rgb * (cust.g * 0.4 + rim * 0.3) + rim_color * rim * cust.a * 0.85 + vec3(cust.r * 1.1);
}
)";

// Aditivo sin luz: balas, rayos, explosiones, alas.
static const char *SHADER_ADD = R"(
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled;
varying float energy;
void vertex() {
	energy = INSTANCE_CUSTOM.g;
}
void fragment() {
	ALBEDO = COLOR.rgb * energy;
	ALPHA = COLOR.a;
}
)";

// Mezcla alfa sin luz: sombras falsas bajo los enemigos.
static const char *SHADER_MIX = R"(
shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, shadows_disabled;
void fragment() {
	ALBEDO = COLOR.rgb;
	ALPHA = COLOR.a;
}
)";

static const char *SHADER_GROUND = R"(
// Terreno alienigena procedural en coordenadas de mundo (el plano sigue al jugador
// y el dibujo no se mueve): tierra con ruido fractal, losas agrietadas (voronoi),
// vetas que laten con luz violeta, manchas de musgo luminiscente y relieve falso.
shader_type spatial;
varying vec3 wpos;

float hash21(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}
float vnoise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash21(i), hash21(i + vec2(1.0, 0.0)), f.x),
			mix(hash21(i + vec2(0.0, 1.0)), hash21(i + vec2(1.0, 1.0)), f.x), f.y);
}
float fbm(vec2 p) {
	float a = 0.5;
	float s = 0.0;
	for (int i = 0; i < 4; i++) {
		s += a * vnoise(p);
		p = p * 2.03 + vec2(17.0, 9.0);
		a *= 0.5;
	}
	return s;
}
// Distancias al punto mas cercano y al segundo: su diferencia marca las grietas.
vec2 voronoi(vec2 p) {
	vec2 n = floor(p);
	vec2 f = fract(p);
	float d1 = 8.0;
	float d2 = 8.0;
	for (int j = -1; j <= 1; j++) {
		for (int i = -1; i <= 1; i++) {
			vec2 g = vec2(float(i), float(j));
			vec2 o = vec2(hash21(n + g), hash21(n + g + vec2(31.7, 12.3)));
			float d = length(g + o - f);
			if (d < d1) {
				d2 = d1;
				d1 = d;
			} else if (d < d2) {
				d2 = d;
			}
		}
	}
	return vec2(d1, d2);
}

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

void fragment() {
	vec2 p = wpos.xz;
	float n = fbm(p * 0.35);
	float fine = fbm(p * 2.2);
	vec2 v = voronoi(p * 0.42 + n * 0.7);
	float edge = v.y - v.x;
	float crack = 1.0 - smoothstep(0.0, 0.07, edge);
	float bevel = 1.0 - smoothstep(0.0, 0.3, edge);

	vec3 soil = mix(vec3(0.03, 0.034, 0.058), vec3(0.085, 0.08, 0.125), n);
	soil *= 0.7 + 0.6 * fine;
	float moss = smoothstep(0.52, 0.72, fbm(p * 0.11 + vec2(40.0, 3.0)));
	soil = mix(soil, vec3(0.03, 0.12, 0.12), moss * 0.65);
	ALBEDO = soil * (1.0 - crack * 0.75);

	// Solo algunas zonas tienen vetas encendidas, asi el suelo no se ve repetido.
	float region = smoothstep(0.45, 0.62, fbm(p * 0.07 + vec2(7.0, 21.0)));
	float pulse = 0.55 + 0.45 * sin(TIME * 1.4 + n * 14.0);
	EMISSION = vec3(0.7, 0.14, 0.95) * crack * region * pulse * 1.3
			+ vec3(0.05, 0.55, 0.5) * moss * fine * 0.22;

	ROUGHNESS = mix(0.95, 0.5, smoothstep(0.5, 0.8, fine) * 0.6);
	METALLIC = 0.12;

	// Relieve por derivadas en pantalla (sin texturas ni tangentes).
	float h = fine * 0.5 + n * 0.4 - bevel * 0.5 - crack * 0.6;
	vec3 dpdx = dFdx(VERTEX);
	vec3 dpdy = dFdy(VERTEX);
	float dhx = dFdx(h);
	float dhy = dFdy(h);
	vec3 r1 = cross(dpdy, NORMAL);
	vec3 r2 = cross(NORMAL, dpdx);
	float det = dot(dpdx, r1);
	vec3 grad = sign(det) * (dhx * r1 + dhy * r2);
	NORMAL = normalize(abs(det) * NORMAL - 0.55 * grad);
}
)";

// ---------------------------------------------------------------- modelos de enemigos
// Cada enemigo se describe como una lista de piezas (primitiva + transform local)
// que se envian a los lotes. Nada de nodos por enemigo.
enum { B_SPHERE, B_BOX, B_CONE, B_WING };
enum { A_NONE, A_WING_L, A_WING_R, A_BLADE_L, A_BLADE_R, A_LEG };

struct Part {
	Transform3D local;
	Vector3 pivot;
	Color color;
	float emis = 0.0f;
	float metal = 0.35f;
	float phase = 0.0f;
	uint8_t batch = B_SPHERE;
	uint8_t anim = A_NONE;
};

static const int MODEL_ELITE = E_TYPE_COUNT; // modelo extra: insecto elite
static std::vector<Part> g_models[E_TYPE_COUNT + 1];

static void add_part(std::vector<Part> &m, uint8_t batch, const Vector3 &pos, const Vector3 &rot, const Vector3 &scl,
		const Color &col, float emis = 0.0f, float metal = 0.35f) {
	Part p;
	p.batch = batch;
	p.local = make_xf(pos, rot, scl);
	p.color = col;
	p.emis = emis;
	p.metal = metal;
	m.push_back(p);
}

static void add_anim(std::vector<Part> &m, uint8_t batch, uint8_t anim, float phase, const Vector3 &pivot, const Vector3 &pos,
		const Vector3 &rot, const Vector3 &scl, const Color &col, float emis = 0.0f, float metal = 0.35f) {
	Part p;
	p.batch = batch;
	p.anim = anim;
	p.phase = phase;
	p.pivot = pivot;
	p.local = make_xf(pos, rot, scl);
	p.color = col;
	p.emis = emis;
	p.metal = metal;
	m.push_back(p);
}

static void add_legs(std::vector<Part> &m, int pairs, float x, float y, float z0, float dz, const Vector3 &size, float tilt, const Color &col) {
	for (int side = -1; side <= 1; side += 2) {
		for (int i = 0; i < pairs; i++) {
			float phase = i * 2.1f + (side > 0 ? PI : 0.0f);
			add_anim(m, B_BOX, A_LEG, phase, Vector3(x * side, y, z0 + i * dz), Vector3(), Vector3(0, 0, tilt * side), size, col, 0.0f, 0.3f);
		}
	}
}

// Insecto mecanico: blindaje gris acero, ojos rasgados naranjas, antenas, mandibulas,
// abdomen segmentado con aguijon y dos guadanas en media luna que van de magenta a naranja.
static void build_insect(std::vector<Part> &m, bool elite) {
	Color plate = elite ? Color(0.36f, 0.12f, 0.14f) : Color(0.3f, 0.33f, 0.37f);
	Color dark = elite ? Color(0.15f, 0.05f, 0.07f) : Color(0.11f, 0.12f, 0.15f);
	Color teal(0.15f, 0.85f, 0.75f);
	Color magenta(1.0f, 0.15f, 0.8f);
	Color orange(1.0f, 0.55f, 0.08f);
	Color eye = elite ? Color(1.0f, 0.08f, 0.05f) : Color(1.0f, 0.38f, 0.04f);
	Color bone(0.78f, 0.74f, 0.66f);
	Color blade_a = elite ? Color(1.0f, 0.1f, 0.25f) : magenta;
	Color blade_b = elite ? Color(1.0f, 0.75f, 0.15f) : orange;

	// --- Torax blindado (frente = -Z) ---
	add_part(m, B_SPHERE, Vector3(0, 1.0f, 0), Vector3(), Vector3(0.85f, 0.7f, 1.0f), plate, 0.0f, 0.75f);
	for (int i = 0; i < 3; i++) {
		// Placas dorsales superpuestas y una espina sobre cada una.
		add_part(m, B_BOX, Vector3(0, 1.32f - i * 0.06f, -0.25f + i * 0.32f), Vector3(-18, 0, 0), Vector3(0.6f - i * 0.1f, 0.08f, 0.36f), dark, 0.0f, 0.8f);
		add_part(m, B_CONE, Vector3(0, 1.5f - i * 0.07f, -0.2f + i * 0.32f), Vector3(30, 0, 0), Vector3(0.12f, elite ? 0.55f : 0.34f, 0.12f),
				elite ? blade_a : plate, elite ? 2.5f : 0.0f, 0.8f);
	}
	for (int s = -1; s <= 1; s += 2) {
		add_part(m, B_SPHERE, Vector3(0.42f * s, 1.08f, -0.3f), Vector3(), Vector3(0.36f, 0.32f, 0.42f), plate, 0.0f, 0.8f); // hombrera
		add_part(m, B_BOX, Vector3(0.52f * s, 1.02f, -0.3f), Vector3(0, 0, -20.0f * s), Vector3(0.04f, 0.2f, 0.36f), teal, 1.4f, 0.0f); // canto turquesa
	}

	// --- Abdomen segmentado que se curva hacia abajo, con aguijon ---
	add_part(m, B_SPHERE, Vector3(0, 0.88f, 0.7f), Vector3(-20, 0, 0), Vector3(0.7f, 0.6f, 0.85f), dark, 0.0f, 0.7f);
	add_part(m, B_SPHERE, Vector3(0, 0.68f, 1.22f), Vector3(-35, 0, 0), Vector3(0.56f, 0.48f, 0.7f), plate, 0.0f, 0.7f);
	add_part(m, B_SPHERE, Vector3(0, 0.46f, 1.62f), Vector3(-50, 0, 0), Vector3(0.4f, 0.36f, 0.55f), dark, 0.0f, 0.7f);
	add_part(m, B_CONE, Vector3(0, 0.26f, 1.95f), Vector3(118, 0, 0), Vector3(0.2f, 0.55f, 0.2f), plate, 0.0f, 0.8f);
	add_part(m, B_BOX, Vector3(0, 0.8f, 0.98f), Vector3(-28, 0, 0), Vector3(0.5f, 0.36f, 0.04f), magenta, 2.2f, 0.0f); // juntas encendidas
	add_part(m, B_BOX, Vector3(0, 0.58f, 1.44f), Vector3(-42, 0, 0), Vector3(0.38f, 0.3f, 0.04f), magenta, 2.2f, 0.0f);

	// --- Cabeza: ceno fruncido, ojos rasgados, mandibulas y antenas ---
	add_part(m, B_SPHERE, Vector3(0, 1.12f, -0.68f), Vector3(), Vector3(0.62f, 0.52f, 0.6f), dark, 0.0f, 0.6f);
	add_part(m, B_BOX, Vector3(0, 1.32f, -0.76f), Vector3(15, 0, 0), Vector3(0.5f, 0.08f, 0.3f), plate, 0.0f, 0.8f);
	for (int s = -1; s <= 1; s += 2) {
		add_part(m, B_SPHERE, Vector3(0.15f * s, 1.17f, -0.93f), Vector3(0, 0, 24.0f * s), Vector3(0.24f, 0.1f, 0.13f), eye, elite ? 8.0f : 6.0f, 0.0f);
		add_part(m, B_BOX, Vector3(0.17f * s, 1.26f, -0.95f), Vector3(0, 0, 24.0f * s), Vector3(0.28f, 0.05f, 0.1f), dark, 0.0f, 0.6f); // ceja
		add_part(m, B_CONE, Vector3(0.12f * s, 0.9f, -0.95f), Vector3(180, 0, 12.0f * s), Vector3(0.09f, 0.3f, 0.09f), bone, 0.1f, 0.2f); // mandibula
		add_part(m, B_BOX, Vector3(0.14f * s, 1.55f, -0.85f), Vector3(-40, 0, -12.0f * s), Vector3(0.035f, 0.5f, 0.035f), dark, 0.0f, 0.6f); // antena
		add_part(m, B_SPHERE, Vector3(0.18f * s, 1.75f, -1.02f), Vector3(), Vector3(0.08f, 0.08f, 0.08f), eye, 3.0f, 0.0f);
	}

	// --- Patas ---
	add_legs(m, 3, 0.42f, 0.6f, -0.35f, 0.32f, Vector3(0.06f, 0.75f, 0.06f), 38.0f, dark);

	// --- Guadanas en media luna ---
	// Cada hoja es un arco de segmentos (mas ancho en el centro, afilado en las puntas)
	// inclinado hacia fuera para que se lea bien desde la camara cenital.
	const int SEGMENTS = 7;
	const float R = 0.52f;
	for (int s = -1; s <= 1; s += 2) {
		uint8_t anim = s < 0 ? A_BLADE_L : A_BLADE_R;
		Vector3 pivot(0.36f * s, 1.0f, -0.5f);
		add_anim(m, B_BOX, anim, 0, pivot, Vector3(0, -0.05f, -0.3f), Vector3(25, 0, 0), Vector3(0.11f, 0.11f, 0.6f), plate, 0.0f, 0.8f); // brazo
		add_anim(m, B_SPHERE, anim, 0, pivot, Vector3(0, -0.18f, -0.6f), Vector3(), Vector3(0.2f, 0.2f, 0.2f), dark, 0.0f, 0.7f); // codo
		Transform3D tilt(Basis(Vector3(0, 0, 1), -s * 0.95f), Vector3(0, -0.2f, -0.64f));
		for (int k = 0; k < SEGMENTS; k++) {
			float t = (k + 0.5f) / SEGMENTS;
			float theta_deg = lerpf(95.0f, -105.0f, t);
			float th = theta_deg * PI / 180.0f;
			Vector3 pos(0, -R + R * std::sin(th), -R * std::cos(th));
			float width = 0.04f + 0.17f * std::sin(PI * t);
			float seg_len = R * (200.0f / SEGMENTS) * (PI / 180.0f) * 1.25f;
			Color col = blade_a.lerp(blade_b, t);
			Part p;
			p.batch = B_BOX;
			p.anim = anim;
			p.pivot = pivot;
			p.local = tilt * make_xf(pos, Vector3(theta_deg - 90.0f, 0, 0), Vector3(0.045f, width, seg_len));
			p.color = col;
			p.emis = 3.4f;
			p.metal = 0.0f;
			m.push_back(p);
			if (k % 2 == 1) {
				// Halo aditivo alrededor del filo.
				Part h = p;
				h.batch = B_WING;
				h.local = tilt * make_xf(pos, Vector3(theta_deg - 90.0f, 0, 0), Vector3(0.02f, width * 2.6f, seg_len * 1.6f));
				h.color = Color(col.r, col.g, col.b, 0.16f);
				h.emis = 2.0f;
				m.push_back(h);
			}
		}
	}

	// --- Alas con venas: dos pares ---
	Color wing(0.55f, 0.75f, 0.85f, 0.09f);
	Color vein(0.7f, 0.95f, 1.0f, 0.3f);
	for (int pair = 0; pair < 2; pair++) {
		float len = pair == 0 ? 1.05f : 0.75f;
		float sweep = pair == 0 ? 28.0f : 52.0f;
		float phase = pair * 0.7f;
		for (int s = -1; s <= 1; s += 2) {
			uint8_t anim = s < 0 ? A_WING_L : A_WING_R;
			Vector3 pivot(0.18f * s, 1.36f, 0.0f + pair * 0.18f);
			Vector3 pos(len * 0.5f * s, 0.05f, len * 0.22f);
			add_anim(m, B_WING, anim, phase, pivot, pos, Vector3(0, -sweep * s, 0), Vector3(len, 0.012f, 0.3f), wing, 1.2f);
			add_anim(m, B_WING, anim, phase, pivot, pos, Vector3(0, -(sweep - 7.0f) * s, 0), Vector3(len * 0.95f, 0.014f, 0.022f), vein, 1.5f);
			add_anim(m, B_WING, anim, phase, pivot, pos, Vector3(0, -(sweep + 7.0f) * s, 0), Vector3(len * 0.85f, 0.014f, 0.022f), vein, 1.5f);
		}
	}
}

static void build_wasp(std::vector<Part> &m) {
	Color yellow(0.95f, 0.72f, 0.08f);
	Color black(0.1f, 0.09f, 0.08f);
	add_part(m, B_SPHERE, Vector3(0, 1.0f, 0), Vector3(), Vector3(0.6f, 0.55f, 0.8f), yellow, 0.15f, 0.2f);
	add_part(m, B_SPHERE, Vector3(0, 0.9f, 0.62f), Vector3(-20, 0, 0), Vector3(0.55f, 0.5f, 0.9f), black, 0.0f, 0.3f);
	add_part(m, B_SPHERE, Vector3(0, 0.78f, 1.15f), Vector3(-25, 0, 0), Vector3(0.42f, 0.4f, 0.7f), yellow, 0.15f, 0.2f);
	add_part(m, B_BOX, Vector3(0, 0.62f, 1.6f), Vector3(-25, 0, 0), Vector3(0.06f, 0.06f, 0.5f), Color(1.0f, 0.3f, 0.1f), 4.0f, 0.0f); // aguijon
	add_part(m, B_SPHERE, Vector3(0, 1.08f, -0.5f), Vector3(), Vector3(0.45f, 0.42f, 0.45f), black, 0.0f, 0.3f);
	add_part(m, B_SPHERE, Vector3(-0.15f, 1.14f, -0.68f), Vector3(), Vector3(0.2f, 0.2f, 0.2f), Color(0.4f, 1.0f, 0.2f), 5.0f, 0.0f);
	add_part(m, B_SPHERE, Vector3(0.15f, 1.14f, -0.68f), Vector3(), Vector3(0.2f, 0.2f, 0.2f), Color(0.4f, 1.0f, 0.2f), 5.0f, 0.0f);
	add_legs(m, 2, 0.3f, 0.6f, -0.1f, 0.35f, Vector3(0.04f, 0.5f, 0.04f), 30.0f, black);
	Color wing(1.0f, 0.9f, 0.5f, 0.1f);
	for (int i = 0; i < 2; i++) {
		float z = 0.05f + i * 0.3f;
		add_anim(m, B_WING, A_WING_L, i * 0.8f, Vector3(-0.12f, 1.3f, z), Vector3(-0.5f, 0, 0.12f), Vector3(0, 25, 0), Vector3(1.0f, 0.01f, 0.3f), wing, 1.2f);
		add_anim(m, B_WING, A_WING_R, i * 0.8f, Vector3(0.12f, 1.3f, z), Vector3(0.5f, 0, 0.12f), Vector3(0, -25, 0), Vector3(1.0f, 0.01f, 0.3f), wing, 1.2f);
	}
}

static void build_beetle(std::vector<Part> &m) {
	Color shell(0.08f, 0.28f, 0.2f);
	Color dark(0.1f, 0.12f, 0.12f);
	Color ridge(0.25f, 0.95f, 0.6f);
	add_part(m, B_SPHERE, Vector3(0, 0.85f, 0.15f), Vector3(), Vector3(1.5f, 0.95f, 1.8f), shell, 0.0f, 0.75f);
	add_part(m, B_BOX, Vector3(0, 1.3f, 0.15f), Vector3(), Vector3(0.07f, 0.12f, 1.4f), ridge, 1.6f, 0.0f); // union de los elitros
	add_part(m, B_BOX, Vector3(-0.42f, 1.12f, 0.2f), Vector3(0, 0, 25), Vector3(0.05f, 0.06f, 1.0f), ridge, 0.8f, 0.0f);
	add_part(m, B_BOX, Vector3(0.42f, 1.12f, 0.2f), Vector3(0, 0, -25), Vector3(0.05f, 0.06f, 1.0f), ridge, 0.8f, 0.0f);
	add_part(m, B_SPHERE, Vector3(0, 0.7f, -0.85f), Vector3(), Vector3(0.8f, 0.6f, 0.7f), dark, 0.0f, 0.6f);
	add_part(m, B_BOX, Vector3(0, 0.98f, -1.3f), Vector3(25, 0, 0), Vector3(0.12f, 0.12f, 0.8f), Color(0.55f, 0.57f, 0.6f), 0.0f, 0.8f); // cuerno
	add_part(m, B_SPHERE, Vector3(-0.22f, 0.8f, -1.14f), Vector3(), Vector3(0.16f, 0.16f, 0.16f), Color(1.0f, 0.1f, 0.05f), 5.0f, 0.0f);
	add_part(m, B_SPHERE, Vector3(0.22f, 0.8f, -1.14f), Vector3(), Vector3(0.16f, 0.16f, 0.16f), Color(1.0f, 0.1f, 0.05f), 5.0f, 0.0f);
	add_legs(m, 3, 0.75f, 0.4f, -0.45f, 0.5f, Vector3(0.1f, 0.65f, 0.1f), 40.0f, dark);
	for (int s = -1; s <= 1; s += 2) {
		add_anim(m, B_BOX, s < 0 ? A_BLADE_L : A_BLADE_R, 0, Vector3(0.25f * s, 0.6f, -1.1f), Vector3(0, 0, -0.2f), Vector3(0, -20.0f * s, 0),
				Vector3(0.08f, 0.08f, 0.45f), Color(1.0f, 0.55f, 0.1f), 2.5f, 0.0f); // mandibulas
	}
}

static void build_spitter(std::vector<Part> &m) {
	Color purple(0.4f, 0.18f, 0.55f);
	Color dark(0.16f, 0.1f, 0.22f);
	Color acid(0.4f, 1.0f, 0.25f);
	add_part(m, B_SPHERE, Vector3(0, 0.95f, 0), Vector3(), Vector3(0.8f, 0.7f, 0.9f), purple, 0.0f, 0.3f);
	add_part(m, B_SPHERE, Vector3(0, 1.05f, 0.75f), Vector3(), Vector3(1.0f, 0.95f, 1.1f), acid, 1.4f, 0.0f); // saco de acido
	add_part(m, B_SPHERE, Vector3(0, 1.05f, -0.55f), Vector3(), Vector3(0.5f, 0.48f, 0.5f), dark, 0.0f, 0.3f);
	add_part(m, B_BOX, Vector3(0, 1.0f, -0.9f), Vector3(), Vector3(0.16f, 0.16f, 0.5f), dark, 0.0f, 0.5f); // boquilla
	add_part(m, B_SPHERE, Vector3(0, 1.0f, -1.17f), Vector3(), Vector3(0.16f, 0.16f, 0.16f), acid, 4.0f, 0.0f);
	add_part(m, B_SPHERE, Vector3(-0.17f, 1.2f, -0.7f), Vector3(), Vector3(0.14f, 0.14f, 0.14f), acid, 5.0f, 0.0f);
	add_part(m, B_SPHERE, Vector3(0.17f, 1.2f, -0.7f), Vector3(), Vector3(0.14f, 0.14f, 0.14f), acid, 5.0f, 0.0f);
	add_legs(m, 3, 0.42f, 0.55f, -0.2f, 0.35f, Vector3(0.05f, 0.6f, 0.05f), 35.0f, dark);
	Color wing(0.8f, 0.5f, 1.0f, 0.1f);
	add_anim(m, B_WING, A_WING_L, 0, Vector3(-0.15f, 1.3f, 0.0f), Vector3(-0.3f, 0, 0.05f), Vector3(0, 20, 0), Vector3(0.55f, 0.01f, 0.22f), wing, 1.2f);
	add_anim(m, B_WING, A_WING_R, 0, Vector3(0.15f, 1.3f, 0.0f), Vector3(0.3f, 0, 0.05f), Vector3(0, -20, 0), Vector3(0.55f, 0.01f, 0.22f), wing, 1.2f);
}

static void ensure_models() {
	if (!g_models[E_INSECT].empty()) {
		return;
	}
	build_insect(g_models[E_INSECT], false);
	build_wasp(g_models[E_WASP]);
	build_beetle(g_models[E_BEETLE]);
	build_spitter(g_models[E_SPITTER]);
	build_insect(g_models[MODEL_ELITE], true);
}

Game::~Game() {
	Designar::MTreeNode<int>::destroy_tree(skill_tree_root);
	Designar::MTreeNode<int>::destroy_tree(passive_tree_root);
}

void Game::build_skill_tree() {
	skill_tree_root = new Designar::MTreeNode<int>(-10);
	auto *armament = new Designar::MTreeNode<int>(-1);
	auto *chassis = new Designar::MTreeNode<int>(-2);
	auto *systems = new Designar::MTreeNode<int>(-3);
	skill_tree_root->append_child(armament);
	skill_tree_root->append_child(chassis);
	skill_tree_root->append_child(systems);

	for (int id = 0; id < S_COUNT; id++) {
		const SkillDef &def = SKILLS[id];
		Designar::MTreeNode<int> *parent = def.parent < 0
				? (def.category == SK_ARMAMENT ? armament : def.category == SK_CHASSIS ? chassis : systems)
				: find_skill_node(def.parent);
		if (parent == nullptr) {
			UtilityFunctions::push_error(vformat("Nodo padre invalido en el arbol de mejoras: %d", id));
			continue;
		}
		parent->append_child(new Designar::MTreeNode<int>(id));
	}
}

void Game::build_passive_catalog() {
	passive_tree_root = new Designar::MTreeNode<int>(-1);
	Designar::MTreeNode<int> *categories[PC_COUNT] = {};
	for (int category = 0; category < PC_COUNT; category++) {
		categories[category] = new Designar::MTreeNode<int>(category);
		passive_tree_root->append_child(categories[category]);
	}

	for (int id = 0; id < int(std::size(PASSIVE_ITEMS)); id++) {
		const PassiveItemDef &def = PASSIVE_ITEMS[id];
		if (passive_catalog.insert(id, def) == nullptr) {
			UtilityFunctions::push_error(vformat("No se pudo registrar el objeto pasivo %d.", id));
			continue;
		}
		categories[def.category]->append_child(new Designar::MTreeNode<int>(id));
	}
}

void Game::rebuild_enemy_spawn_distribution() {
	const int time_tier = std::min(10, int(run_time / 30.0f));
	const int variant_count = int(unlocked_variants.size());
	if (time_tier == enemy_spawn_time_tier && variant_count == enemy_spawn_variant_count) {
		return;
	}
	enemy_spawn_time_tier = time_tier;
	enemy_spawn_variant_count = variant_count;
	enemy_spawn_tickets.clear();

	const float progress = float(time_tier) / 10.0f;
	for (int variant = EV_NORMAL; variant < EV_COUNT; variant++) {
		if (unlocked_variants.search(variant) == nullptr) {
			continue;
		}

		int weight = 100;
		switch (variant) {
			case EV_FAST:
				weight = 10 + int(std::lround(15.0f * progress));
				break;
			case EV_TANK:
				weight = 5 + int(std::lround(15.0f * progress));
				break;
			case EV_HEAVY:
				weight = 3 + int(std::lround(17.0f * progress));
				break;
			default:
				break;
		}
		for (int ticket = 0; ticket < weight; ticket++) {
			if (enemy_spawn_tickets.insert(variant * 100 + ticket) == nullptr) {
				UtilityFunctions::push_error("No se pudo insertar un boleto unico para el spawn de enemigos.");
			}
		}
	}
}

Designar::MTreeNode<int> *Game::find_skill_node(int id) const {
	if (skill_tree_root == nullptr) {
		return nullptr;
	}
	std::vector<Designar::MTreeNode<int> *> pending{ skill_tree_root };
	while (!pending.empty()) {
		Designar::MTreeNode<int> *node = pending.back();
		pending.pop_back();
		if (node->get_key() == id) {
			return node;
		}
		for (auto *child = node->get_first_child(); child != nullptr; child = child->get_right_sibling()) {
			pending.push_back(child);
		}
	}
	return nullptr;
}

void Game::collect_skill_options(const Designar::MTreeNode<int> *node) {
	for (auto *child = node->get_first_child(); child != nullptr; child = child->get_right_sibling()) {
		const int id = child->get_key();
		if (id < 0 || id >= S_COUNT) {
			collect_skill_options(child);
			continue;
		}
		const SkillDef &def = SKILLS[id];
		bool branch_taken = false;
		if (def.exclusive_group != 0) {
			for (int other = 0; other < S_COUNT; other++) {
				if (other != id && SKILLS[other].exclusive_group == def.exclusive_group && skill_levels[other] > 0) {
					branch_taken = true;
					break;
				}
			}
		}
		if (branch_taken) {
			continue;
		}
		if (skill_levels[id] < def.max) {
			skill_options.push_back(id);
		} else {
			collect_skill_options(child);
		}
	}
}

bool Game::skill_branch_closed(int id) const {
	if (id < 0 || id >= S_COUNT) {
		return false;
	}
	for (int ancestor = id; ancestor >= 0; ancestor = SKILLS[ancestor].parent) {
		const int group = SKILLS[ancestor].exclusive_group;
		if (group == 0) {
			continue;
		}
		for (int other = 0; other < S_COUNT; other++) {
			if (other != ancestor && SKILLS[other].exclusive_group == group && skill_levels[other] > 0) {
				return true;
			}
		}
	}
	return false;
}

bool Game::skill_unlocked(int id) const {
	if (id < 0 || id >= S_COUNT || skill_branch_closed(id)) {
		return false;
	}
	const int parent = SKILLS[id].parent;
	if (parent < 0) {
		return true;
	}
	return skill_unlocked(parent) && skill_levels[parent] >= SKILLS[parent].max;
}

bool Game::can_purchase_skill(int id) const {
	return id >= 0 && id < S_COUNT && skill_unlocked(id) &&
			skill_levels[id] < SKILLS[id].max && available_cores() >= SKILLS[id].cost;
}

void Game::purchase_skill(int id) {
	if (!can_purchase_skill(id)) {
		return;
	}
	run_cores -= SKILLS[id].cost;
	skill_levels[id]++;
	apply_skill(id);
}

void Game::apply_skill(int id) {
	switch (id) {
		case SK_RIFLE_BASE:
			player->damage *= 1.15f;
			player->max_hp *= 0.98f;
			player->hp = std::min(player->hp, player->max_hp);
			break;
		case SK_HEAVY_CALIBER:
			player->damage *= 1.65f;
			player->fire_interval *= 1.18f;
			break;
		case SK_BURST_FIRE:
			player->damage *= 0.88f;
			player->fire_interval *= 0.83f;
			player->projectiles += 2;
			break;
		case SK_PIERCING:
			taken[U_PIERCE]++;
			player->damage *= 0.97f;
			break;
		case SK_ORBITAL:
			taken[U_STRIKE] = 1;
			player->speed *= 0.98f;
			break;
		case SK_FRAME_BASE:
			{
				const float previous_max_hp = player->max_hp;
				player->max_hp *= 1.2f;
				player->heal(player->max_hp - previous_max_hp);
				player->speed *= 0.96f;
			}
			break;
		case SK_TANK_FRAME:
			player->max_hp *= 1.6f;
			player->speed *= 0.9f;
			player->hp = std::min(player->hp, player->max_hp);
			break;
		case SK_MOBILITY_FRAME:
			player->speed *= 1.35f;
			player->max_hp *= 0.92f;
			player->hp = std::min(player->hp, player->max_hp);
			break;
		case SK_ENERGY_SHIELD:
			taken[U_SHIELD] = 1;
			player->shield_max = 25.0f;
			player->shield = player->shield_max;
			player->fire_interval *= 1.05f;
			break;
		case SK_CORE_BASE:
			player->magnet_radius *= 1.2f;
			player->damage *= 0.98f;
			break;
		case SK_REGENERATOR:
			player->regen += 1.0f;
			player->max_hp = std::max(1.0f, player->max_hp * 0.97f);
			player->hp = std::min(player->hp, player->max_hp);
			break;
		case SK_EXTRACTOR:
			player->core_mult *= 1.5f;
			player->max_hp *= 0.95f;
			player->hp = std::min(player->hp, player->max_hp);
			break;
		case SK_SHOCKWAVE:
			taken[U_NOVA] = 1;
			player->speed *= 0.98f;
			break;
		case SK_DRONES:
			taken[U_DRONES] = 1;
			player->damage *= 0.98f;
			break;
		case SK_CHAIN_LIGHTNING:
			taken[U_CHAIN] = 1;
			player->max_hp = std::max(1.0f, player->max_hp * 0.98f);
			player->hp = std::min(player->hp, player->max_hp);
			break;
		case SK_PRECISION_AFFINITY:
			player->crit_chance += 0.15f;
			player->fire_interval *= 1.09f;
			break;
		case SK_PRECISION_AMMO:
			player->crit_chance += 0.08f;
			player->damage *= 0.98f;
			break;
		case SK_REACTIVE_ARMOR:
			player->damage_reduction = std::min(0.5f, player->damage_reduction + 0.10f);
			player->speed *= 0.95f;
			break;
		case SK_ABSORPTION_PLATES:
			player->damage_reduction = std::min(0.5f, player->damage_reduction + 0.05f);
			player->max_hp *= 0.98f;
			player->hp = std::min(player->hp, player->max_hp);
			break;
		case SK_MISSILE_NETWORK:
			taken[U_MISSILE] = 1;
			player->max_hp *= 0.97f;
			player->hp = std::min(player->hp, player->max_hp);
			break;
		case SK_MISSILE_PAYLOAD:
			taken[U_MISSILE]++;
			player->speed *= 0.98f;
			break;
		case S_COUNT:
			break;
	}
}

// ---------------------------------------------------------------- inicio
void Game::_ready() {
	if (Engine::get_singleton()->is_editor_hint()) {
		set_process(false);
		return;
	}
	GameData::setup_input();
	rng_seed(uint32_t(Time::get_singleton()->get_ticks_usec()) ^ 0xA53C9E11u);
	ensure_models();
	if (OS::get_singleton()->has_environment("CC_AUTOPLAY")) {
		autoplay = true;
		autoplay_god = OS::get_singleton()->get_environment("CC_AUTOPLAY") == "god";
	}
	// DeSiGNAR: activa el QuadTree por defecto; "grid" conserva el indice anterior.
	use_quadtree = OS::get_singleton()->get_environment("CC_SPATIAL_INDEX") != "grid";
	const bool demo_magnet = autoplay;
	build_skill_tree();
	build_passive_catalog();
	unlocked_variants.clear();
	unlocked_variants.insert(EV_NORMAL);
	rebuild_enemy_spawn_distribution();

	enemies.reserve(MAX_ENEMIES + 8);
	bullets.reserve(256);
	pickups.reserve(512);
	fxs.reserve(128);
	cell_head.assign(GRID_N * GRID_N, -1);

	build_world();
	build_batches();
	init_damage_labels();

	player = memnew(Player);
	player->set_name("Player");
	world->add_child(player);
	player->build();
	player->apply_meta();
	if (demo_magnet) {
		player->magnet_radius = 30.0f; // la demo recoge todo para subir de nivel rapido
	}

	// Luz que acompana al soldado: da volumen a los enemigos cercanos.
	OmniLight3D *lamp = memnew(OmniLight3D);
	lamp->set_position(Vector3(0, 3.5f, 0));
	lamp->set_color(Color(0.75f, 0.9f, 1.0f));
	lamp->set_param(Light3D::PARAM_ENERGY, 2.2f);
	lamp->set_param(Light3D::PARAM_RANGE, 13.0f);
	lamp->set_param(Light3D::PARAM_ATTENUATION, 1.4f);
	lamp->set_shadow(false);
	player->add_child(lamp);

	// Algunos jarrones ya a la vista al empezar.
	for (int i = 0; i < 5; i++) {
		spawn_jar(7.0f, 20.0f);
	}

	hud = memnew(Hud);
	hud->game = this;
	add_child(hud);

	state = autoplay ? PLAYING : TUTORIAL;
	get_tree()->set_pause(!autoplay);
	if (!autoplay) {
		if (OS::get_singleton()->get_environment("CC_PREVIEW_LEVELUP") == "1") {
			level = 2;
			run_cores = 2.0f;
			pending_levels = 1;
			open_levelup();
		} else {
			hud->show_tutorial();
		}
	}
	AudioManager::play_music(this, MUSIC_AMBIENT);
}

void Game::build_world() {
	Ref<Environment> env;
	env.instantiate();
	env->set_background(Environment::BG_COLOR);
	// Ambiente nocturno violeta-azulado con niebla.
	env->set_bg_color(Color(0.03f, 0.025f, 0.06f));
	env->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
	env->set_ambient_light_color(Color(0.42f, 0.42f, 0.62f));
	env->set_ambient_light_energy(0.6f);
	env->set_tonemapper(Environment::TONE_MAPPER_ACES);
	// El resplandor (bloom) hace brillar ojos, guadanas, balas y explosiones.
	env->set_glow_enabled(true);
	env->set_glow_intensity(0.9f);
	env->set_glow_strength(1.0f);
	env->set_glow_bloom(0.05f);
	env->set_glow_hdr_bleed_threshold(1.0f);
	env->set_glow_blend_mode(Environment::GLOW_BLEND_MODE_ADDITIVE);
	env->set_fog_enabled(true);
	env->set_fog_light_color(Color(0.09f, 0.06f, 0.16f));
	env->set_fog_density(0.016f);
	WorldEnvironment *we = memnew(WorldEnvironment);
	we->set_environment(env);
	add_child(we);

	DirectionalLight3D *sun = memnew(DirectionalLight3D);
	sun->set_rotation_degrees(Vector3(-55, -35, 0));
	sun->set_param(Light3D::PARAM_ENERGY, 1.1f);
	sun->set_color(Color(0.8f, 0.82f, 1.0f));
	sun->set_shadow(false);
	add_child(sun);

	world = memnew(Node3D);
	world->set_name("World");
	add_child(world);

	// Suelo infinito: un plano que sigue al jugador con un shader de cuadricula en coordenadas de mundo.
	Ref<PlaneMesh> plane;
	plane.instantiate();
	plane->set_size(Vector2(240, 240));
	ground = mu::part(this, plane, mu::shader_material(SHADER_GROUND));

	// Rocas/escombros decorativos con MultiMesh (muy barato de dibujar).
	Ref<MultiMesh> mm;
	mm.instantiate();
	mm->set_transform_format(MultiMesh::TRANSFORM_3D);
	mm->set_mesh(mu::box(Vector3(1, 1, 1)));
	mm->set_instance_count(260);
	for (int i = 0; i < 260; i++) {
		Vector3 p(frange(-120, 120), 0, frange(-120, 120));
		if (p.length() < 6.0f) {
			p += Vector3(10, 0, 10);
		}
		Vector3 s(frange(0.4f, 2.2f), frange(0.2f, 1.4f), frange(0.4f, 2.2f));
		Vector3 rot_deg(frange(-11, 11), frand() * 360.0f, frange(-11, 11));
		mm->set_instance_transform(i, make_xf(p + Vector3(0, s.y * 0.3f, 0), rot_deg, s));
	}
	MultiMeshInstance3D *mmi = memnew(MultiMeshInstance3D);
	mmi->set_multimesh(mm);
	mmi->set_material_override(mu::mat(Color(0.09f, 0.09f, 0.13f), 0.3f, 0.8f));
	add_child(mmi);

	camera = memnew(Camera3D);
	camera->set_fov(50);
	camera->set_far(200);
	add_child(camera);
	camera->set_position(CAM_OFFSET);
	camera->set_rotation_degrees(Vector3(-54.46f, 0, 0)); // mira a (0, 1, 0)
	camera->make_current();
}

void Game::build_batches() {
	Ref<ShaderMaterial> lit = mu::shader_material(SHADER_LIT);
	Ref<ShaderMaterial> add = mu::shader_material(SHADER_ADD);
	Ref<ShaderMaterial> mix = mu::shader_material(SHADER_MIX);

	// Primitivas unitarias (diametro/lado 1): el tamano real va en el transform de cada instancia.
	Ref<SphereMesh> sphere = mu::sphere(0.5f, 12, 6);
	Ref<BoxMesh> box = mu::box(Vector3(1, 1, 1));
	Ref<SphereMesh> gem = mu::sphere(0.5f, 4, 1);
	Ref<SphereMesh> fx_sphere = mu::sphere(0.5f, 16, 8);
	Ref<CylinderMesh> cyl = mu::cylinder(0.5f, 0.5f, 1.0f, 28);
	Ref<CylinderMesh> disc = mu::cylinder(0.5f, 0.5f, 1.0f, 14);

	// Las sombras van primero para que queden por debajo del resto de transparencias.
	mix_disc.init(world, disc, mix, MAX_ENEMIES + 16);
	Ref<CylinderMesh> cone = mu::cylinder(0.0f, 0.5f, 1.0f, 6); // punta hacia +Y
	lit_sphere.init(world, sphere, lit, MAX_ENEMIES * 13 + 400);
	lit_box.init(world, box, lit, MAX_ENEMIES * 36 + 512);
	lit_cone.init(world, cone, lit, MAX_ENEMIES * 8 + 64);
	lit_gem.init(world, gem, lit, 700);
	add_sphere.init(world, fx_sphere, add, MAX_ENEMIES * 4 + 500);
	add_box.init(world, box, add, MAX_ENEMIES * 22 + 800);
	add_cyl.init(world, cyl, add, 128);
}

void Game::init_damage_labels() {
	for (int i = 0; i < DAMAGE_LABELS; i++) {
		Label3D *label = memnew(Label3D);
		label->set_billboard_mode(BaseMaterial3D::BILLBOARD_ENABLED);
		label->set_draw_flag(Label3D::FLAG_DISABLE_DEPTH_TEST, true);
		label->set_font_size(36);
		label->set_outline_size(8);
		label->set_pixel_size(0.008f);
		label->set_modulate(Color(1, 0.9f, 0.85f));
		label->set_outline_modulate(Color(0.5f, 0.05f, 0.05f));
		label->set_visible(false);
		world->add_child(label);
		damage_labels[i] = label;
		damage_label_age[i] = -1.0f;
	}
}

// ---------------------------------------------------------------- bucle
void Game::_process(double p_delta) {
	float delta = std::min(float(p_delta), 0.05f); // evita saltos enormes tras un tiron
	damage_label_timer = std::max(0.0f, damage_label_timer - delta);

	if (state == PLAYING) {
		run_time += delta;
		// DeSiGNAR: reconstruye el indice QuadTree o el grid segun CC_SPATIAL_INDEX.
		rebuild_spatial_index();
		update_player(delta);
		if (state == PLAYING) {
			update_spawning(delta);
			update_breach(delta);
		}
		if (state == PLAYING) {
			update_weapons(delta);
			update_enemies(delta);
			update_bullets(delta);
			update_missiles(delta);
			update_shots(delta);
			update_strikes(delta);
			update_jars(delta);
			update_pickups(delta);
			remove_dead();
		}
	} else if (state == BOSS) {
		rebuild_spatial_index();
		update_player(delta);
		if (!boss_failed) {
			update_weapons(delta);
			update_enemies(delta);
			update_bullets(delta);
			update_missiles(delta);
			update_shots(delta);
			update_strikes(delta);
			update_boss_hazards(delta);
			remove_dead();
		}
		if (boss_defeated || boss_failed) {
			finish_boss(boss_defeated);
		}
	} else if (state == DEAD) {
		player->animate(Vector3(), false, Vector3(), delta);
		for (Enemy &e : enemies) {
			e.t += delta;
			e.age += delta;
		}
		dead_timer -= delta;
		if (dead_timer <= 0.0f) {
			set_process(false);
			get_tree()->change_scene_to_file("res://scenes/game_over.tscn");
			return;
		}
	}

	update_fx(delta);
	update_damage_labels(delta);
	if (state == PLAYING || state == BOSS) {
		update_music();
	}
	update_camera(delta);
	render();
}

void Game::update_music() {
	if (state == DEAD) {
		return;
	}
	bool threat_active = (state == BOSS) || boss_active;
	if (!threat_active) {
		for (const Enemy &e : enemies) {
			if (e.alive && (e.elite || e.boss)) {
				threat_active = true;
				break;
			}
		}
	}
	AudioManager::play_music(this, threat_active ? MUSIC_THREAT : MUSIC_AMBIENT);
}

void Game::update_camera(float delta) {
	Vector3 pp = player->get_position();
	// CC_ZOOM (solo pruebas) acerca la camara para inspeccionar los modelos.
	static const float zoom = OS::get_singleton()->has_environment("CC_ZOOM") ? float(OS::get_singleton()->get_environment("CC_ZOOM").to_float()) : 1.0f;
	Vector3 target = pp + Vector3(0, 1.0f, 0) * (1.0f - zoom) + CAM_OFFSET * zoom;
	Vector3 cp = camera->get_position();
	cp = cp.lerp(target, std::min(1.0f, 8.0f * delta));
	if (shake > 0.0f) {
		shake = std::max(0.0f, shake - delta * 2.5f);
		cp += Vector3(frange(-1, 1), frange(-1, 1), frange(-1, 1)) * shake * 0.5f;
	}
	camera->set_position(cp);
	ground->set_position(Vector3(std::round(pp.x / 4.0f) * 4.0f, 0, std::round(pp.z / 4.0f) * 4.0f));
}

void Game::update_player(float delta) {
	player->temporary_shield_time = std::max(0.0f, player->temporary_shield_time - delta);
	const float movement_multiplier = player_slow_time > 0.0f ? JAR_TRAP_SLOW_MULTIPLIER : 1.0f;
	player_slow_time = std::max(0.0f, player_slow_time - delta);
	Input *in = Input::get_singleton();
	Vector2 v = in->get_vector("move_left", "move_right", "move_up", "move_down");
	Vector3 dir(v.x, 0, v.y);
	Vector3 pos = player->get_position();
	Vector3 dash_trail_start;
	bool add_dash_trail = false;
	if (autoplay) {
		// Camina en circulos; pasado el primer minuto sin "god" se queda quieto para probar el final.
		dir = (autoplay_god || run_time < 60.0f) ? Vector3(std::cos(run_time * 0.5f), 0, std::sin(run_time * 0.5f)) : Vector3();
		if (autoplay_god) {
			player->hp = player->max_hp;
		}
	}

	player->dash_cd = std::max(0.0f, player->dash_cd - delta);
	if (in->is_action_just_pressed("dash") && player->try_dash(dir)) {
		add_fx(FX_RING, pos, pos, Color(0.4f, 0.9f, 1.0f, 0.5f), 0.3f, 0.3f, 2.2f, 2.5f);
		dash_trail_timer = 0.0f;
		AudioManager::play_sfx(this, SFX_DASH);
	}
	if (in->is_action_just_pressed("plasma_grenade")) {
		use_plasma_grenade();
	}

	if (player->dash_time > 0.0f) {
		player->dash_time -= delta;
		Vector3 before = pos;
		pos += player->dash_dir * (player->speed * movement_multiplier * 4.2f * delta);
		dash_trail_timer -= delta;
		if (dash_trail_timer <= 0.0f) {
			dash_trail_timer = 0.02f;
			dash_trail_start = before - player->dash_dir * 0.9f;
			add_dash_trail = true;
		}
	} else {
		pos += dir * (player->speed * movement_multiplier * delta);
	}
	if (state == BOSS) {
		const float limit = BOSS_ARENA_HALF_EXTENT - BOSS_ARENA_WALL_THICKNESS * 0.5f - 0.45f;
		const Vector3 relative = pos - boss_arena_pos;
		pos.x = boss_arena_pos.x + std::clamp(relative.x, -limit, limit);
		pos.z = boss_arena_pos.z + std::clamp(relative.z, -limit, limit);
	}
	if (add_dash_trail) {
		add_fx(FX_BEAM, dash_trail_start + Vector3(0, 1.1f, 0), pos + Vector3(0, 1.1f, 0),
				Color(0.3f, 0.85f, 1.0f, 0.7f), 0.25f, 0.5f, 0.0f, 2.5f);
	}
	player->set_position(pos);

	player->hp = std::min(player->max_hp, player->hp + player->regen * delta);
	if (player->shield_max > 0.0f) {
		player->shield_delay -= delta;
		if (player->shield_delay <= 0.0f && player->shield < player->shield_max) {
			player->shield = std::min(player->shield_max, player->shield + player->shield_max * 0.25f * delta);
		}
	}

	target_index = nearest_enemy(pos, 18.0f);
	bool has_target = target_index >= 0;
	player->animate(dir, has_target, has_target ? enemies[target_index].pos : Vector3(), delta);
}

void Game::use_plasma_grenade() {
	if (!player->alive) {
		return;
	}
	if (plasma_grenades <= 0) {
		hud->toast("No quedan granadas de plasma.");
		return;
	}

	plasma_grenades--;
	const Vector3 center = player->get_position();
	const float radius_squared = PLASMA_GRENADE_RADIUS * PLASMA_GRENADE_RADIUS;
	for (int i = 0; i < int(enemies.size()); i++) {
		Enemy &enemy = enemies[i];
		const float distance_squared = dist2_xz(enemy.pos, center);
		if (!enemy.alive || distance_squared > radius_squared) {
			continue;
		}

		const float damage = enemy.elite ? enemy.hp * 0.5f : enemy.hp;
		damage_enemy(i, damage, false, 0.25f, false);

		Vector3 away = enemy.pos - center;
		away.y = 0.0f;
		const float distance = std::sqrt(distance_squared);
		away = distance > 0.001f ? away / distance : Vector3(1, 0, 0);
		const float falloff = 1.0f - distance / PLASMA_GRENADE_RADIUS;
		enemy.knock += away * (14.0f * falloff);
	}

	add_fx(FX_RING, center, center, Color(0.2f, 0.8f, 1.0f, 0.9f),
			0.65f, 0.7f, PLASMA_GRENADE_RADIUS, 5.0f);
	add_fx(FX_SPHERE, center + Vector3(0, 0.8f, 0), center,
			Color(0.35f, 0.85f, 1.0f, 0.65f), 0.45f, 0.5f, 4.5f, 4.0f);
	shake = std::max(shake, 0.55f);
	hud->toast(vformat("Onda de plasma! Granadas restantes: %d", plasma_grenades));
}

// ---------------------------------------------------------------- armas / habilidades
int Game::rifle_level() const {
	return 1 + taken[U_DMG] + taken[U_RATE] + taken[U_MULTI] + taken[U_PIERCE] + taken[U_CRIT];
}

void Game::update_weapons(float delta) {
	Vector3 pos = player->get_position();
	float dmg = player->damage;

	// Rifle con auto-apuntado
	fire_timer -= delta;
	if (fire_timer <= 0.0f && target_index >= 0) {
		fire_timer = player->fire_interval;
		Vector3 base = enemies[target_index].pos - pos;
		base.y = 0;
		float len = base.length();
		if (len > 0.001f) {
			base /= len;
			float base_ang = std::atan2(base.x, base.z);
			Vector3 from = player->muzzle_position();
			for (int i = 0; i < player->projectiles; i++) {
				float off = (i - (player->projectiles - 1) * 0.5f) * 0.14f;
				float a = base_ang + off;
				Bullet b;
				b.pos = from;
				b.vel = Vector3(std::sin(a), 0, std::cos(a)) * 26.0f;
				b.crit = frand() < player->crit_chance;
				b.damage = dmg * (b.crit ? 2.0f : 1.0f);
				b.pierce_left = player->pierce;
				bullets.push_back(b);
			}
			add_fx(FX_SPHERE, from, from, Color(1.0f, 0.8f, 0.4f, 0.8f), 0.06f, 0.12f, 0.3f, 4.0f); // fogonazo
			AudioManager::play_sfx(this, SFX_LASER);
		}
	}

	// Bombardeo orbital
	int strike_lv = taken[U_STRIKE];
	if (strike_lv > 0) {
		strike_interval = std::max(1.5f, 6.0f - strike_lv * 0.5f);
		strike_timer -= delta;
		if (strike_timer <= 0.0f) {
			strike_timer = strike_interval;
			int bursts = 1 + strike_lv / 3;
			for (int i = 0; i < bursts; i++) {
				int t = random_enemy_near(pos, 16.0f);
				Strike s;
				s.pos = t >= 0 ? enemies[t].pos : pos + Vector3(frange(-8, 8), 0, frange(-8, 8));
				s.pos.y = 0;
				s.radius = 2.6f + strike_lv * 0.35f;
				s.damage = dmg * (2.5f + strike_lv * 0.6f);
				strikes.push_back(s);
			}
		}
	}

	// Drones de escolta
	int drone_lv = taken[U_DRONES];
	if (drone_lv > 0) {
		drone_angle += delta * (2.4f + drone_lv * 0.2f);
		float radius = 2.6f + drone_lv * 0.15f;
		float drone_dmg = dmg * (0.7f + drone_lv * 0.15f);
		for (int d = 0; d < drone_lv; d++) {
			float a = drone_angle + TAU * d / drone_lv;
			Vector3 dpos = pos + Vector3(std::cos(a) * radius, 1.2f, std::sin(a) * radius);
			query(dpos, 1.6f, [&](int i) {
				Enemy &e = enemies[i];
				float reach = 0.6f + e.radius;
				if (e.alive && e.drone_cd <= 0.0f && dist2_xz(e.pos, dpos) < reach * reach) {
					e.drone_cd = 0.45f;
					damage_enemy(i, drone_dmg);
				}
			});
		}
	}

	// Pulso de choque: onda que dana y empuja
	int nova_lv = taken[U_NOVA];
	if (nova_lv > 0) {
		nova_interval = std::max(2.0f, 5.0f - nova_lv * 0.4f);
		nova_timer -= delta;
		if (nova_timer <= 0.0f) {
			nova_timer = nova_interval;
			float radius = 4.0f + nova_lv * 0.6f;
			float nova_dmg = dmg * (1.2f + nova_lv * 0.3f);
			query(pos, radius + 1.0f, [&](int i) {
				Enemy &e = enemies[i];
				if (!e.alive) {
					return;
				}
				float d2 = dist2_xz(e.pos, pos);
				if (d2 < radius * radius) {
					float d = std::sqrt(d2);
					if (d > 0.01f) {
						Vector3 away((e.pos.x - pos.x) / d, 0, (e.pos.z - pos.z) / d);
						e.knock += away * (e.elite ? 4.0f : 11.0f);
					}
					damage_enemy(i, nova_dmg);
				}
			});
			add_fx(FX_RING, pos, pos, Color(0.35f, 0.75f, 1.0f, 0.55f), 0.4f, 0.6f, radius, 2.5f);
			add_fx(FX_SPHERE, pos + Vector3(0, 1, 0), pos, Color(0.4f, 0.8f, 1.0f, 0.35f), 0.25f, 0.5f, radius * 0.6f, 2.0f);
			shake = std::max(shake, 0.15f);
		}
	}

	// Rayo en cadena: salta entre enemigos cercanos
	int chain_lv = taken[U_CHAIN];
	if (chain_lv > 0) {
		chain_interval = std::max(0.8f, 2.6f - chain_lv * 0.25f);
		chain_timer -= delta;
		if (chain_timer <= 0.0f) {
			int hit_ids[12];
			int hit_n = 0;
			int jumps = std::min(12, 2 + chain_lv);
			float chain_dmg = dmg * (0.9f + chain_lv * 0.2f);
			Vector3 from = pos + Vector3(0, 1.4f, 0);
			Vector3 search = pos;
			float range = 12.0f;
			for (int j = 0; j < jumps; j++) {
				int t = nearest_enemy(search, range, hit_ids, hit_n);
				if (t < 0) {
					break;
				}
				Vector3 to = enemies[t].pos + Vector3(0, 0.9f * enemies[t].scale, 0);
				// Zigzag: dos tramos con el punto medio desplazado.
				Vector3 mid = (from + to) * 0.5f + Vector3(frange(-0.5f, 0.5f), frange(-0.2f, 0.4f), frange(-0.5f, 0.5f));
				Color c(0.55f, 0.8f, 1.0f, 0.95f);
				add_fx(FX_BEAM, from, mid, c, 0.18f, 0.14f, 0.0f, 5.0f);
				add_fx(FX_BEAM, mid, to, c, 0.18f, 0.14f, 0.0f, 5.0f);
				add_fx(FX_SPHERE, to, to, Color(0.7f, 0.9f, 1.0f, 0.8f), 0.15f, 0.15f, 0.5f, 4.0f);
				hit_ids[hit_n++] = enemies[t].id;
				search = enemies[t].pos;
				from = to;
				range = 6.5f;
				damage_enemy(t, chain_dmg);
			}
			// Sin objetivos: reintenta pronto en lugar de gastar el enfriamiento.
			chain_timer = hit_n > 0 ? chain_interval : 0.25f;
		}
	}

	// Misiles buscadores
	int missile_lv = taken[U_MISSILE];
	if (missile_lv > 0) {
		missile_interval = std::max(1.2f, 3.5f - missile_lv * 0.3f);
		missile_timer -= delta;
		if (missile_timer <= 0.0f) {
			if (target_index >= 0) {
				missile_timer = missile_interval;
				int n = 1 + missile_lv / 2;
				for (int i = 0; i < n; i++) {
					float a = frand() * TAU;
					Missile m;
					m.pos = pos + Vector3(0, 1.6f, 0);
					m.vel = Vector3(std::cos(a), 0, std::sin(a)) * 7.0f;
					m.damage = dmg * (1.8f + missile_lv * 0.3f);
					m.radius = 2.2f + missile_lv * 0.15f;
					missiles.push_back(m);
				}
			} else {
				missile_timer = 0.25f;
			}
		}
	}
}

void Game::explode(const Vector3 &pos, float radius, float dmg, const Color &color) {
	query(pos, radius + 1.5f, [&](int i) {
		Enemy &e = enemies[i];
		float reach = radius + e.radius * 0.5f;
		if (e.alive && dist2_xz(e.pos, pos) < reach * reach) {
			damage_enemy(i, dmg);
		}
	});
	Vector3 c(pos.x, 0.5f, pos.z);
	add_fx(FX_SPHERE, c, c, color, 0.35f, 0.3f, radius, 5.0f);
	add_fx(FX_RING, c, c, Color(color.r, color.g, color.b, 0.4f), 0.4f, 0.4f, radius * 1.25f, 2.0f);
	shake = std::max(shake, 0.35f);
}

void Game::add_fx(uint8_t kind, const Vector3 &a, const Vector3 &b, const Color &color, float life, float r0, float r1, float energy) {
	if (fxs.size() >= 300) {
		return;
	}
	Fx f;
	f.kind = kind;
	f.a = a;
	f.b = b;
	f.color = color;
	f.life = life;
	f.r0 = r0;
	f.r1 = r1;
	f.energy = energy;
	fxs.push_back(f);
}

// ---------------------------------------------------------------- oleadas
void Game::update_spawning(float delta) {
	unlock_enemy_variants();
	rebuild_enemy_spawn_distribution();
	float minutes = run_time / 60.0f;
	spawn_timer -= delta;
	if (spawn_timer <= 0.0f) {
		spawn_timer = std::max(0.22f, 1.0f - minutes * 0.15f);
		int count = 1 + int(minutes * 1.5f);
		for (int i = 0; i < count; i++) {
			if (int(enemies.size()) < MAX_ENEMIES) {
				spawn_enemy(false, minutes);
			}
		}
	}
	if (run_time >= next_elite) {
		next_elite += 60.0f;
		spawn_enemy(true, minutes);
		hud->toast("Se acerca un insecto elite!");
	}
}

void Game::unlock_enemy_variants() {
	static const int thresholds[] = { 250, 500, 750 };
	static const char *names[] = { "Veloz", "Blindado", "Demoledor" };
	const int current_score = score();
	for (int i = 0; i < 3; i++) {
		const int variant = i + 1;
		if (current_score >= thresholds[i] && unlocked_variants.search(variant) == nullptr) {
			unlocked_variants.insert(variant);
			hud->toast(vformat("Variante desbloqueada: %s!", names[i]));
		}
	}
}

int Game::choose_enemy_variant() {
	if (enemy_spawn_tickets.is_empty()) {
		return EV_NORMAL;
	}
	const int ticket = enemy_spawn_tickets.select(Designar::nat_t(irand(int(enemy_spawn_tickets.size()))));
	return std::clamp(ticket / 100, int(EV_NORMAL), int(EV_COUNT) - 1);
}

int Game::choose_passive_item() {
	if (passive_tree_root == nullptr) {
		return -1;
	}

	std::vector<int> eligible[PR_COUNT];
	std::vector<int> by_category[PR_COUNT][PC_COUNT];
	for (const Designar::MTreeNode<int> *category = passive_tree_root->get_first_child();
			category != nullptr; category = category->get_right_sibling()) {
		const int category_id = category->get_key();
		if (category_id < 0 || category_id >= PC_COUNT) {
			continue;
		}
		for (const Designar::MTreeNode<int> *item = category->get_first_child();
				item != nullptr; item = item->get_right_sibling()) {
			const int id = item->get_key();
			const PassiveItemDef *def = passive_catalog.search(id);
			if (def == nullptr || def->rarity < 0 || def->rarity >= PR_COUNT) {
				continue;
			}
			const size_t *stack_index = passive_inventory_index.search(id);
			if (stack_index != nullptr && passive_inventory[*stack_index].stacks >= def->max_stacks) {
				continue;
			}
			if ((def->effect == PE_DAMAGE_REDUCTION && player->damage_reduction >= 0.5f) ||
					(def->effect == PE_CRIT_CHANCE && player->crit_chance >= 0.75f)) {
				continue;
			}
			eligible[def->rarity].push_back(id);
			by_category[def->rarity][category_id].push_back(id);
		}
	}

	const float progress = clampf(run_time / 300.0f, 0.0f, 1.0f);
	int rarity_weight[PR_COUNT] = {
		70 - int(std::lround(20.0f * progress)),
		25 + int(std::lround(10.0f * progress)),
		5 + int(std::lround(10.0f * progress))
	};
	int total_weight = 0;
	for (int rarity = 0; rarity < PR_COUNT; rarity++) {
		if (!eligible[rarity].empty()) {
			total_weight += rarity_weight[rarity];
		}
	}
	if (total_weight <= 0) {
		return -1;
	}

	int roll = irand(total_weight);
	int selected_rarity = PR_COMMON;
	for (int rarity = 0; rarity < PR_COUNT; rarity++) {
		if (eligible[rarity].empty()) {
			continue;
		}
		if (roll < rarity_weight[rarity]) {
			selected_rarity = rarity;
			break;
		}
		roll -= rarity_weight[rarity];
	}

	std::vector<int> available_categories;
	for (int category = 0; category < PC_COUNT; category++) {
		if (!by_category[selected_rarity][category].empty()) {
			available_categories.push_back(category);
		}
	}
	if (available_categories.empty()) {
		return -1;
	}
	const int selected_category = available_categories[irand(int(available_categories.size()))];
	const std::vector<int> &items = by_category[selected_rarity][selected_category];
	return items[irand(int(items.size()))];
}

bool Game::equip_passive_item(int id) {
	const PassiveItemDef *def = passive_catalog.search(id);
	if (def == nullptr) {
		UtilityFunctions::push_error(vformat("Objeto pasivo invalido: %d", id));
		return false;
	}
	size_t *stack_index = passive_inventory_index.search(id);
	if (stack_index == nullptr) {
		if (passive_inventory.size() >= 3) {
			return false;
		}
		passive_inventory.push_back({ id, 0, 0.0f });
		const size_t index = passive_inventory.size() - 1;
		stack_index = passive_inventory_index.insert(id, index);
		if (stack_index == nullptr) {
			passive_inventory.pop_back();
			UtilityFunctions::push_error(vformat("No se pudo indexar el objeto pasivo %d.", id));
			return false;
		}
	}
	PassiveItemStack &stack = passive_inventory[*stack_index];
	if (stack.stacks >= def->max_stacks) {
		return false;
	}
	stack.applied_value += apply_passive_item(id);
	stack.stacks++;
	passive_inventory_revision++;
	return true;
}

float Game::apply_passive_item(int id) {
	const PassiveItemDef *def = passive_catalog.search(id);
	if (def == nullptr) {
		UtilityFunctions::push_error(vformat("Objeto pasivo invalido: %d", id));
		return 0.0f;
	}
	switch (def->effect) {
		case PE_DAMAGE:
			player->damage *= 1.0f + def->value;
			return def->value;
		case PE_CRIT_CHANCE:
		{
			const float previous = player->crit_chance;
			player->crit_chance = std::min(0.75f, player->crit_chance + def->value);
			return player->crit_chance - previous;
		}
		case PE_PROJECTILE:
			player->projectiles += int(def->value);
			return float(int(def->value));
		case PE_MAX_HP: {
			const float previous_max_hp = player->max_hp;
			player->max_hp *= 1.0f + def->value;
			player->heal(player->max_hp - previous_max_hp);
			return def->value;
		}
		case PE_DAMAGE_REDUCTION:
		{
			const float previous = player->damage_reduction;
			player->damage_reduction = std::min(0.5f, player->damage_reduction + def->value);
			return player->damage_reduction - previous;
		}
		case PE_SHIELD:
			player->shield_max += def->value;
			player->shield += def->value;
			return def->value;
		case PE_MAGNET:
			player->magnet_radius *= 1.0f + def->value;
			return def->value;
		case PE_CORE_MULT:
			player->core_mult *= 1.0f + def->value;
			return def->value;
		case PE_SPEED:
			player->speed *= 1.0f + def->value;
			return def->value;
	}
	return 0.0f;
}

void Game::remove_passive_item(const PassiveItemStack &stack) {
	const PassiveItemDef *def = passive_catalog.search(stack.item_id);
	if (def == nullptr) {
		UtilityFunctions::push_error(vformat("Objeto pasivo invalido al reemplazarlo: %d", stack.item_id));
		return;
	}
	switch (def->effect) {
		case PE_DAMAGE:
			for (int i = 0; i < stack.stacks; i++) {
				player->damage /= 1.0f + def->value;
			}
			break;
		case PE_CRIT_CHANCE:
			player->crit_chance = std::max(0.0f, player->crit_chance - stack.applied_value);
			break;
		case PE_PROJECTILE:
			player->projectiles = std::max(1, player->projectiles - int(stack.applied_value));
			break;
		case PE_MAX_HP:
			for (int i = 0; i < stack.stacks; i++) {
				player->max_hp /= 1.0f + def->value;
			}
			player->hp = std::min(player->hp, player->max_hp);
			break;
		case PE_DAMAGE_REDUCTION:
			player->damage_reduction = std::max(0.0f, player->damage_reduction - stack.applied_value);
			break;
		case PE_SHIELD:
			player->shield_max = std::max(0.0f, player->shield_max - stack.applied_value);
			player->shield = std::clamp(player->shield - stack.applied_value, 0.0f, player->shield_max);
			break;
		case PE_MAGNET:
			for (int i = 0; i < stack.stacks; i++) {
				player->magnet_radius /= 1.0f + def->value;
			}
			break;
		case PE_CORE_MULT:
			for (int i = 0; i < stack.stacks; i++) {
				player->core_mult /= 1.0f + def->value;
			}
			break;
		case PE_SPEED:
			for (int i = 0; i < stack.stacks; i++) {
				player->speed /= 1.0f + def->value;
			}
			break;
	}
}

void Game::update_breach(float delta) {
	if (!breach_open && !breach_resolved && score() >= 1000) {
		const Vector3 origin = player->get_position();
		bool found = false;
		for (int i = 0; i < 24 && !found; i++) {
			const float angle = float(i) * TAU / 8.0f;
			const float distance = 9.0f + float(i / 8) * 4.0f;
			Vector3 candidate = origin + Vector3(std::cos(angle) * distance, 0, std::sin(angle) * distance);
			bool occupied = false;
			query(candidate, 3.0f, [&](int enemy_index) {
				if (enemies[enemy_index].alive && dist2_xz(enemies[enemy_index].pos, candidate) < 9.0f) {
					occupied = true;
				}
			});
			if (!occupied) {
				breach_pos = candidate;
				found = true;
			}
		}
		if (!found) {
			breach_pos = origin + Vector3(12.0f, 0, 0);
		}
		breach_open = true;
		breach_time_remaining = 15.0f;
		hud->toast("Portal abierto! Encuentralo y entra en 15 segundos.");
		add_fx(FX_RING, breach_pos, breach_pos, Color(0.7f, 0.25f, 1.0f, 0.8f), 1.2f, 0.4f, 4.0f, 5.0f);
	}

	if (!breach_open) {
		return;
	}
	breach_time_remaining -= delta;
	if (breach_time_remaining <= 0.0f) {
		breach_time_remaining = 0.0f;
		breach_open = false;
		breach_resolved = true;
		hud->toast("El portal del guardian se ha cerrado.");
		return;
	}
	if (autoplay || dist2_xz(player->get_position(), breach_pos) < 2.5f * 2.5f) {
		enter_breach();
	}
}

void Game::enter_breach() {
	if (!breach_open || boss_active) {
		return;
	}
	boss_active = true;
	boss_defeated = false;
	boss_failed = false;
	state = BOSS;
	arena_return_pos = player->get_position();
	arena_enemies = std::move(enemies);
	enemies.clear();
	boss_arena_pos = arena_return_pos + Vector3(2500.0f, 0, 2500.0f);
	player->set_position(boss_arena_pos);
	camera->set_position(boss_arena_pos + CAM_OFFSET);
	bullets.clear();
	missiles.clear();
	shots.clear();
	strikes.clear();
	target_index = -1;
	spawn_enemy(true, run_time / 60.0f, true);
	hud->toast("Derrota al guardian de la brecha!");
}

void Game::finish_boss(bool won) {
	if (!boss_active) {
		return;
	}
	const int reward_item_id = won ? choose_passive_item() : -1;
	enemies.clear();
	if (won) {
		run_cores += 12.0f;
		plasma_grenades++;
		hud->toast("Jefe derrotado! +12 nucleos y +1 granada de plasma.");
	} else {
		run_cores = 0.0f;
		player->hp = player->max_hp * 0.5f;
		hud->toast("Has perdido los nucleos de esta partida. Regresas con 50% de vida.");
	}
	bullets.clear();
	missiles.clear();
	shots.clear();
	strikes.clear();
	breach_open = false;
	breach_time_remaining = 0.0f;
	breach_resolved = true;
	boss_active = false;
	boss_defeated = false;
	boss_failed = false;
	target_index = -1;
	if (reward_item_id >= 0) {
		pending_passive_item_id = reward_item_id;
		if (!autoplay) {
			state = PASSIVE_REWARD;
			get_tree()->set_pause(true);
			hud->show_passive_reward(reward_item_id);
			return;
		}
		equip_passive_item(reward_item_id);
	}
	return_from_boss(won);
	state = PLAYING;
}

void Game::return_from_boss(bool victory) {
	enemies.clear();
	enemies = std::move(arena_enemies);
	player->set_position(arena_return_pos);
	camera->set_position(arena_return_pos + CAM_OFFSET);
	player->alive = true;
	if (!victory) {
		return;
	}

	player->hp = player->max_hp;
	player->temporary_shield_time = 3.0f;
	constexpr float SWEEP_RADIUS = 14.0f;
	const float radius_squared = SWEEP_RADIUS * SWEEP_RADIUS;
	for (Enemy &enemy : enemies) {
		if (!enemy.alive) {
			continue;
		}
		Vector3 away(enemy.pos.x - arena_return_pos.x, 0, enemy.pos.z - arena_return_pos.z);
		const float distance_squared = away.length_squared();
		if (distance_squared >= radius_squared) {
			continue;
		}
		const float distance = std::sqrt(distance_squared);
		if (distance < 0.001f) {
			const float angle = frand() * TAU;
			away = Vector3(std::cos(angle), 0, std::sin(angle));
		} else {
			away = away / distance;
		}
		const float falloff = 1.0f - distance / SWEEP_RADIUS;
		enemy.knock = away * (70.0f * (0.45f + 0.55f * falloff));
	}
	add_fx(FX_RING, arena_return_pos, arena_return_pos, Color(0.25f, 0.75f, 1.0f, 0.8f),
			0.9f, 1.0f, SWEEP_RADIUS, 3.0f);
	hud->toast("Vida restaurada! Barrido y escudo por 3 segundos.");
}

void Game::spawn_enemy(bool elite, float minutes, bool boss) {
	Enemy e;
	e.id = next_enemy_id++;
	e.elite = elite;
	e.boss = boss;
	float hp_mult = 1.0f + minutes * 0.4f;
	float speed = std::min(5.6f, 2.8f + minutes * 0.25f) * frange(0.9f, 1.1f);

	uint8_t type = E_INSECT;
	if (!elite) {
		float r = frand();
		if (minutes >= 2.0f && r < 0.12f) {
			type = E_SPITTER;
		} else if (minutes >= 1.25f && r < 0.24f) {
			type = E_BEETLE;
		} else if (minutes >= 0.4f && r < 0.48f) {
			type = E_WASP;
		}
	}
	e.type = type;
	switch (type) {
		case E_WASP:
			e.max_hp = 12.0f * hp_mult;
			e.speed = std::min(7.6f, speed * 1.55f);
			e.radius = 0.38f;
			e.contact_dps = 7.0f;
			e.scale = 0.75f;
			e.xp = 1.0f;
			break;
		case E_BEETLE:
			e.max_hp = 110.0f * hp_mult;
			e.speed = speed * 0.55f;
			e.radius = 0.9f;
			e.contact_dps = 18.0f;
			e.scale = 1.45f;
			e.xp = 4.0f;
			break;
		case E_SPITTER:
			e.max_hp = 30.0f * hp_mult;
			e.speed = speed * 0.8f;
			e.radius = 0.5f;
			e.contact_dps = 6.0f;
			e.scale = 1.0f;
			e.xp = 2.0f;
			e.shoot_cd = frange(1.0f, 2.5f);
			break;
		default:
			e.max_hp = 25.0f * hp_mult;
			e.speed = speed;
			e.radius = 0.5f;
			e.contact_dps = 10.0f;
			e.scale = 1.0f;
			e.xp = 1.0f;
			break;
	}
	if (elite) {
		e.max_hp *= 14.0f;
		e.speed *= 0.8f;
		e.radius = 0.95f;
		e.contact_dps = 30.0f;
		e.scale = 1.9f;
		e.xp = 10.0f;
	}
	if (boss) {
		e.max_hp = 900.0f + score() * 0.4f;
		e.speed = 4.2f;
		e.radius = 1.45f;
		e.contact_dps = 26.0f;
		e.scale = 2.7f;
		e.xp = 0.0f;
		e.shoot_cd = 0.9f;
	}
	e.variant = uint8_t(choose_enemy_variant());
	switch (e.variant) {
		case EV_FAST:
			e.max_hp *= 0.55f;
			e.speed *= 1.65f;
			e.radius *= 0.9f;
			e.scale *= 0.82f;
			break;
		case EV_TANK:
			e.max_hp *= 2.2f;
			e.speed *= 0.62f;
			e.radius *= 1.2f;
			e.scale *= 1.25f;
			break;
		case EV_HEAVY:
			e.contact_dps *= 2.0f;
			e.damage_mult = 2.0f;
			break;
		default:
			break;
	}
	e.hp = e.max_hp;
	e.t = frand() * 10.0f;
	float a = frand() * TAU;
	float r = frange(22.0f, 27.0f);
	e.pos = player->get_position() + Vector3(std::cos(a) * r, 0, std::sin(a) * r);
	if (boss) {
		e.pos = player->get_position() + Vector3(0, 0, -9.0f);
	}
	e.pos.y = 0;
	e.yaw = std::atan2(std::cos(a), std::sin(a));
	enemies.push_back(e);
}

void Game::update_enemies(float delta) {
	Vector3 p = player->get_position();
	float minutes = run_time / 60.0f;
	int n = int(enemies.size());
	int grid_n = int(cell_next.size());
	for (int i = 0; i < n; i++) {
		Enemy &e = enemies[i];
		if (!e.alive) {
			continue;
		}
		e.t += delta;
		e.age += delta;
		e.drone_cd = std::max(0.0f, e.drone_cd - delta);
		e.flash = std::max(0.0f, e.flash - delta);

		float dx = p.x - e.pos.x, dz = p.z - e.pos.z;
		float dist = std::sqrt(dx * dx + dz * dz);

		// Si el jugador lo dejo muy atras, reaparece en el borde (como en los survivors).
		if (dist > 42.0f) {
			float a = frand() * TAU;
			e.pos = p + Vector3(std::cos(a) * 24.0f, 0, std::sin(a) * 24.0f);
			e.pos.y = 0;
			continue;
		}

		Vector3 dir = dist > 0.001f ? Vector3(dx / dist, 0, dz / dist) : Vector3();
		Vector3 move = dir;

		if (e.boss && state == BOSS) {
			if (dist < 5.0f) {
				move = dir * -0.55f;
			} else if (dist < 9.0f) {
				move = Vector3(-dir.z, 0, dir.x) * 0.65f;
			} else {
				move = dir * 0.9f;
			}

			e.shoot_cd -= delta;
			if (e.shoot_cd <= 0.0f && dist < 24.0f) {
				e.shoot_cd = 1.35f;
				const float aim_angle = std::atan2(dir.z, dir.x);
				for (int spread = -1; spread <= 1; spread++) {
					const float angle = aim_angle + float(spread) * 0.2f;
					const Vector3 shot_dir(std::cos(angle), 0, std::sin(angle));
					EnemyShot shot;
					shot.pos = e.pos + Vector3(0, 1.5f, 0) + shot_dir * 1.6f;
					shot.vel = shot_dir * 11.0f;
					shot.damage = 14.0f;
					shot.life = 4.0f;
					shot.boss_shot = true;
					shots.push_back(shot);
				}
			}
		} else if (e.type == E_SPITTER) {
			// Mantiene la distancia y escupe acido.
			if (dist < 7.0f) {
				move = dir * -0.7f;
			} else if (dist < 10.0f) {
				move = Vector3(-dir.z, 0, dir.x) * 0.5f;
			}
			e.shoot_cd -= delta;
			if (e.shoot_cd <= 0.0f && dist < 14.0f) {
				e.shoot_cd = 2.6f;
				EnemyShot s;
				s.pos = e.pos + Vector3(0, 0.9f, 0) + dir * 0.8f;
				s.vel = dir * 9.0f;
				s.damage = (8.0f + minutes * 1.5f) * e.damage_mult;
				shots.push_back(s);
			}
		}

		// Separacion ligera para que no se apilen todos en el mismo punto.
		Vector3 push;
		if (i < grid_n) {
			query(e.pos, e.radius + 1.0f, [&](int j) {
				if (j == i) {
					return;
				}
				const Enemy &o = enemies[j];
				if (!o.alive) {
					return;
				}
				float ox = e.pos.x - o.pos.x, oz = e.pos.z - o.pos.z;
				float l2 = ox * ox + oz * oz;
				float min_d = e.radius + o.radius;
				if (l2 < min_d * min_d && l2 > 0.000001f) {
					float l = std::sqrt(l2);
					float k = (min_d - l) / l;
					push.x += ox * k;
					push.z += oz * k;
				}
			});
		}

		e.pos += (move * e.speed + push * 4.0f + e.knock) * delta;
		if (state == BOSS && e.boss) {
			const float limit = BOSS_ARENA_HALF_EXTENT - BOSS_ARENA_WALL_THICKNESS * 0.5f - e.radius - 0.15f;
			e.pos.x = std::clamp(e.pos.x, boss_arena_pos.x - limit, boss_arena_pos.x + limit);
			e.pos.z = std::clamp(e.pos.z, boss_arena_pos.z - limit, boss_arena_pos.z + limit);
		}
		e.knock *= std::max(0.0f, 1.0f - 6.0f * delta);

		if (dist > 0.01f) {
			e.yaw = lerp_angle(e.yaw, std::atan2(-dir.x, -dir.z), std::min(1.0f, 10.0f * delta));
		}

		if (dist < e.radius + 0.45f && player->alive) {
			if (player->take_damage(e.contact_dps * delta)) {
				on_player_died();
			}
		}
	}
}

void Game::update_boss_hazards(float delta) {
	const Vector3 player_pos = player->get_position();
	const float reach = BOSS_HAZARD_RADIUS + 0.45f;
	const float reach_squared = reach * reach;
	for (const Vector2 &offset : BOSS_HAZARD_OFFSETS) {
		const Vector3 hazard_pos = boss_arena_pos + Vector3(offset.x, 0, offset.y);
		if (dist2_xz(player_pos, hazard_pos) >= reach_squared) {
			continue;
		}
		if (player->take_damage(18.0f * delta)) {
			on_player_died();
		}
	}
}

void Game::damage_enemy(int index, float amount, bool crit, float xp_multiplier, bool allow_core_drop) {
	Enemy &e = enemies[index];
	if (!e.alive) {
		return;
	}
	e.hp -= amount;
	e.flash = 0.08f;
	damage_number(e.pos + Vector3(0, 1.4f * e.scale, 0), amount, crit ? 1 : 0);
	if (e.hp > 0.0f) {
		return;
	}

	e.alive = false;
	kills++;
	Vector3 pos = e.pos;
	if (e.boss) {
		elite_kills++;
		boss_defeated = true;
		shake = 1.0f;
		add_fx(FX_RING, pos, pos, Color(0.7f, 0.3f, 1.0f, 0.8f), 0.8f, 0.5f, 9.0f, 5.0f);
		add_fx(FX_SPHERE, pos + Vector3(0, 1.0f, 0), pos, Color(0.85f, 0.45f, 1.0f, 0.75f), 0.8f, 0.5f, 5.0f, 5.0f);
		return;
	}
	if (e.elite) {
		elite_kills++;
		spawn_pickup(pos, PK_XP, 10.0f * xp_multiplier);
		if (allow_core_drop) {
			for (int i = 0; i < 8; i++) {
				spawn_pickup(pos + Vector3(frange(-1.5f, 1.5f), 0, frange(-1.5f, 1.5f)), PK_CORE, 1.0f);
			}
		}
		shake = 0.8f;
		add_fx(FX_RING, pos, pos, Color(1.0f, 0.3f, 0.3f, 0.6f), 0.5f, 0.5f, 6.0f, 3.0f);
	} else {
		spawn_pickup(pos, PK_XP, e.xp * xp_multiplier);
		if (allow_core_drop && frand() < (e.type == E_BEETLE ? 0.35f : 0.12f)) {
			spawn_pickup(pos + Vector3(0.4f, 0, 0.3f), PK_CORE, 1.0f);
		}
	}
	static const Color burst[E_TYPE_COUNT] = {
		Color(1.0f, 0.35f, 0.8f, 0.7f),
		Color(1.0f, 0.8f, 0.2f, 0.7f),
		Color(0.3f, 1.0f, 0.6f, 0.7f),
		Color(0.5f, 1.0f, 0.3f, 0.7f),
	};
	Vector3 c = pos + Vector3(0, 0.9f * e.scale, 0);
	add_fx(FX_SPHERE, c, c, burst[e.type], 0.22f, 0.25f * e.scale, 1.2f * e.scale, 3.0f);
}

// ---------------------------------------------------------------- proyectiles
void Game::update_bullets(float delta) {
	for (int b = int(bullets.size()) - 1; b >= 0; b--) {
		Bullet &bl = bullets[b];
		bl.pos += bl.vel * delta;
		bl.life -= delta;
		bool dead = bl.life <= 0.0f;
		if (!dead) {
			query(bl.pos, 2.0f, [&](int i) {
				if (dead) {
					return;
				}
				Enemy &e = enemies[i];
				if (!e.alive) {
					return;
				}
				float reach = e.radius + 0.2f;
				if (dist2_xz(e.pos, bl.pos) >= reach * reach) {
					return;
				}
				for (int h = 0; h < bl.hit_count; h++) {
					if (bl.hit_ids[h] == e.id) {
						return;
					}
				}
				if (bl.hit_count < 8) {
					bl.hit_ids[bl.hit_count++] = e.id;
				}
				damage_enemy(i, bl.damage, bl.crit);
				bl.pierce_left--;
				if (bl.pierce_left < 0) {
					dead = true;
				}
			});
		}
		if (dead) {
			bullets[b] = bullets.back();
			bullets.pop_back();
		}
	}
}

void Game::update_missiles(float delta) {
	for (int m = int(missiles.size()) - 1; m >= 0; m--) {
		Missile &ms = missiles[m];
		ms.life -= delta;
		bool boom = ms.life <= 0.0f;
		int t = nearest_enemy(ms.pos, 30.0f);
		if (t >= 0) {
			const Enemy &e = enemies[t];
			Vector3 to(e.pos.x - ms.pos.x, 0, e.pos.z - ms.pos.z);
			float d = to.length();
			if (d < e.radius + 0.45f) {
				boom = true;
			} else {
				Vector3 want = to / d * 17.0f;
				ms.vel = ms.vel.lerp(want, std::min(1.0f, 5.0f * delta));
			}
		}
		ms.pos += ms.vel * delta;
		ms.pos.y = lerpf(ms.pos.y, 1.1f, std::min(1.0f, 4.0f * delta));
		if (boom) {
			explode(ms.pos, ms.radius, ms.damage, Color(1.0f, 0.7f, 0.25f, 0.85f));
			missiles[m] = missiles.back();
			missiles.pop_back();
		}
	}
}

void Game::update_shots(float delta) {
	Vector3 p = player->get_position();
	for (int s = int(shots.size()) - 1; s >= 0; s--) {
		EnemyShot &sh = shots[s];
		sh.pos += sh.vel * delta;
		sh.life -= delta;
		bool dead = sh.life <= 0.0f;
		if (!dead && dist2_xz(sh.pos, p) < 0.65f * 0.65f) {
			dead = true;
			if (player->alive && player->dash_time <= 0.0f) {
				const Color hit_color = sh.boss_shot
						? Color(0.85f, 0.3f, 1.0f, 0.75f)
						: Color(0.5f, 1.0f, 0.3f, 0.7f);
				add_fx(FX_SPHERE, sh.pos, sh.pos, hit_color, 0.2f, 0.2f, 0.9f, 3.0f);
				if (player->take_damage(sh.damage)) {
					on_player_died();
				}
			}
		}
		if (dead) {
			shots[s] = shots.back();
			shots.pop_back();
		}
	}
}

void Game::update_strikes(float delta) {
	for (int s = int(strikes.size()) - 1; s >= 0; s--) {
		Strike &st = strikes[s];
		st.t += delta;
		if (st.t >= 0.7f) {
			Strike done = st;
			strikes[s] = strikes.back();
			strikes.pop_back();
			explode(done.pos, done.radius, done.damage, Color(1.0f, 0.6f, 0.15f, 0.85f));
		}
	}
}

// ---------------------------------------------------------------- jarrones de curacion
void Game::spawn_jar(float min_dist, float max_dist) {
	float a = frand() * TAU;
	float r = frange(min_dist, max_dist);
	Jar j;
	j.pos = player->get_position() + Vector3(std::cos(a) * r, 0, std::sin(a) * r);
	j.pos.y = 0;
	j.id = next_jar_id++;
	jars.push_back(j);
}

void Game::update_jars(float delta) {
	Vector3 p = player->get_position();
	const bool player_stationary = jar_player_position_initialized &&
			dist2_xz(p, jar_player_position) <= JAR_STATIONARY_STEP * JAR_STATIONARY_STEP;
	jar_player_position = p;
	jar_player_position_initialized = true;

	for (int i = int(jars.size()) - 1; i >= 0; i--) {
		Jar &j = jars[i];
		j.age += delta;
		// Los que quedaron muy lejos se retiran para que siempre haya alguno cerca.
		if (dist2_xz(j.pos, p) > 50.0f * 50.0f) {
			jars[i] = jars.back();
			jars.pop_back();
		}
	}

	int nearest_jar = -1;
	float nearest_distance_squared = JAR_INTERACTION_RADIUS * JAR_INTERACTION_RADIUS;
	for (int i = 0; i < int(jars.size()); i++) {
		const float distance_squared = dist2_xz(jars[i].pos, p);
		if (distance_squared < nearest_distance_squared) {
			nearest_distance_squared = distance_squared;
			nearest_jar = i;
		}
	}

	for (int i = 0; i < int(jars.size()); i++) {
		if (i == nearest_jar && player_stationary) {
			if (jars[i].open_progress <= 0.0f) {
				hud->toast("Quedate quieto 2 segundos junto al jarron para abrirlo.");
			}
			jars[i].open_progress = std::min(JAR_OPEN_SECONDS, jars[i].open_progress + delta);
		} else {
			jars[i].open_progress = 0.0f;
		}
	}
	if (nearest_jar >= 0 && player_stationary &&
			jars[nearest_jar].open_progress >= JAR_OPEN_SECONDS) {
		const bool trap_spawned = open_jar(nearest_jar);
		hud->toast(trap_spawned
				? "Jarron trampa! Evita el cristal luminoso que aparecio."
				: "Jarron abierto! Recoge su contenido.");
	}

	jar_timer -= delta;
	if (jar_timer <= 0.0f) {
		jar_timer = 2.5f;
		if (jars.size() < 9) {
			spawn_jar(14.0f, 26.0f);
		}
	}
}

bool Game::open_jar(int index) {
	const Vector3 pos = jars[index].pos;
	Vector3 c = pos + Vector3(0, 0.6f, 0);
	jars[index] = jars.back();
	jars.pop_back();

	// Se abre: siempre un botiquin, a veces dos, y algo de botin extra.
	spawn_pickup(pos, PK_HEAL, 15.0f);
	if (frand() < 0.3f) {
		spawn_pickup(pos + Vector3(frange(-0.8f, 0.8f), 0, frange(-0.8f, 0.8f)), PK_HEAL, 15.0f);
	}
	if (frand() < 0.4f) {
		spawn_pickup(pos + Vector3(frange(-0.8f, 0.8f), 0, frange(-0.8f, 0.8f)), PK_CORE, 1.0f);
	}
	spawn_pickup(pos + Vector3(frange(-0.8f, 0.8f), 0, frange(-0.8f, 0.8f)), PK_XP, 2.0f);
	const bool trap_spawned = frand() < JAR_TRAP_CHANCE;
	if (trap_spawned) {
		Vector3 away = pos - player->get_position();
		away.y = 0.0f;
		const float distance = std::sqrt(away.length_squared());
		if (distance > 0.001f) {
			away /= distance;
		} else {
			const float angle = frand() * TAU;
			away = Vector3(std::cos(angle), 0, std::sin(angle));
		}
		const PickupHazard hazard = static_cast<PickupHazard>(PH_DAMAGE + irand(3));
		spawn_pickup(pos + away * 1.6f, PK_HAZARD, 0.0f, -1, hazard);
	}
	add_fx(FX_SPHERE, c, c, Color(0.85f, 0.5f, 0.25f, 0.8f), 0.3f, 0.3f, 1.5f, 2.5f);
	add_fx(FX_RING, pos, pos, Color(0.2f, 1.0f, 0.45f, 0.5f), 0.4f, 0.3f, 2.2f, 2.5f);
	// Fragmentos que salen disparados.
	for (int i = 0; i < 6; i++) {
		float a = frand() * TAU;
		Vector3 out(std::cos(a) * frange(0.8f, 1.6f), frange(0.2f, 1.0f), std::sin(a) * frange(0.8f, 1.6f));
		add_fx(FX_BEAM, c, c + out, Color(0.8f, 0.45f, 0.22f, 0.9f), 0.3f, 0.12f, 0.0f, 1.5f);
	}
	return trap_spawned;
}

// ---------------------------------------------------------------- recolectables / niveles
void Game::spawn_pickup(const Vector3 &pos, int kind, float value, int item_id, PickupHazard hazard) {
	Pickup p;
	p.pos = Vector3(pos.x, 0, pos.z);
	p.core = kind == PK_CORE;
	p.heal = kind == PK_HEAL;
	p.item = kind == PK_ITEM;
	p.hazard = kind == PK_HAZARD ? hazard : PH_NONE;
	p.item_id = item_id;
	p.value = value;
	p.t = frand() * 6.0f;
	pickups.push_back(p);
	// Con demasiados cristales en el suelo, los mas viejos vuelan solos al jugador.
	if (pickups.size() > 450) {
		pickups[irand(64)].attracted = true;
	}
}

void Game::update_pickups(float delta) {
	if (!player->alive) {
		return;
	}
	Vector3 p = player->get_position();
	float magnet2 = player->magnet_radius * player->magnet_radius;
	for (int i = int(pickups.size()) - 1; i >= 0; i--) {
		Pickup &pk = pickups[i];
		pk.t += delta;
		float dx = p.x - pk.pos.x, dz = p.z - pk.pos.z;
		float d2 = dx * dx + dz * dz;
		if (pk.hazard == PH_NONE && !pk.attracted && d2 < magnet2) {
			pk.attracted = true;
		}
		if (pk.hazard == PH_NONE && pk.attracted && d2 > 0.0001f) {
			pk.vel = std::min(pk.vel + 40.0f * delta, 25.0f);
			float d = std::sqrt(d2);
			float step = std::min(d, pk.vel * delta);
			pk.pos.x += dx / d * step;
			pk.pos.z += dz / d * step;
		}
		if (d2 < 0.6f * 0.6f) {
			Pickup got = pk;
			pickups[i] = pickups.back();
			pickups.pop_back();
			collect(got);
			if (!player->alive) {
				return;
			}
		}
	}
}

void Game::collect(const Pickup &p) {
	if (p.hazard != PH_NONE) {
		switch (p.hazard) {
			case PH_DAMAGE: {
				const float previous_hp = player->hp;
				const float previous_shield = player->shield;
				const bool died = player->take_damage(JAR_TRAP_DAMAGE);
				const float hp_lost = previous_hp - player->hp;
				if (hp_lost > 0.0f) {
					hud->toast(vformat("La trampa te hizo perder %s de vida.", String::num_real(hp_lost, false)));
					damage_number(player->get_position() + Vector3(0, 2.6f, 0), hp_lost, 0);
				} else if (previous_shield > player->shield) {
					hud->toast("La trampa te golpeo, pero el escudo absorbio el dano.");
				} else {
					hud->toast("La trampa intento danarte, pero tu proteccion te salvo.");
				}
				if (died) {
					on_player_died();
				}
				break;
			}
			case PH_SLOW:
				player_slow_time = std::max(player_slow_time, JAR_TRAP_SLOW_SECONDS);
				hud->toast("La trampa te ralentizo: -30% de velocidad durante 4 segundos.");
				break;
			case PH_CORE_LOSS: {
				const float cores_lost = std::min(run_cores, JAR_TRAP_CORE_LOSS);
				run_cores -= cores_lost;
				if (cores_lost > 0.0f) {
					const String lost_text = std::floor(cores_lost) == cores_lost
							? String::num_int64(int(cores_lost))
							: String::num_real(cores_lost, false);
					hud->toast(vformat("La trampa te quito %s nucleos.", lost_text));
				} else {
					hud->toast("La trampa se activo, pero no tenias nucleos que perder.");
				}
				break;
			}
			case PH_NONE:
				break;
		}
		return;
	}
	if (p.item) {
		const PassiveItemDef *def = passive_catalog.search(p.item_id);
		if (def == nullptr) {
			UtilityFunctions::push_error(vformat("Pickup contiene un objeto pasivo invalido: %d", p.item_id));
			return;
		}
		if (!equip_passive_item(p.item_id)) {
			return;
		}
		const size_t *stack_index = passive_inventory_index.search(p.item_id);
		if (stack_index == nullptr) {
			UtilityFunctions::push_error(vformat("No se encontro el objeto pasivo equipado: %d.", p.item_id));
			return;
		}
		const PassiveItemStack &stack = passive_inventory[*stack_index];
		static const char *category_names[] = { "ATAQUE", "DEFENSA", "UTILIDAD" };
		static const char *rarity_names[] = { "COMUN", "RARO", "EPICO" };
		hud->toast(vformat("%s %s: %s x%d", rarity_names[def->rarity], category_names[def->category],
				String::utf8(def->name), stack.stacks));
		return;
	}
	if (p.heal) {
		// Cura una cantidad fija mas un 5% de la vida maxima.
		float amount = p.value + player->max_hp * 0.05f;
		player->heal(amount);
		Vector3 pp = player->get_position();
		add_fx(FX_RING, pp, pp, Color(0.2f, 1.0f, 0.45f, 0.5f), 0.4f, 0.3f, 1.8f, 2.5f);
		damage_number(pp + Vector3(0, 2.6f, 0), amount, 2);
		return;
	}
	if (p.core) {
		const float core_gain = p.value * player->core_mult;
		run_cores += core_gain;
		const String gain_text = std::floor(core_gain) == core_gain
				? String::num_int64(int(core_gain))
				: String::num_real(core_gain, false);
		hud->toast(vformat("+%s NUCLEOS", gain_text));
		return;
	}
	xp += p.value;
	bool leveled_up = false;
	while (xp >= xp_next) {
		xp -= xp_next;
		level++;
		xp_next = 4.0f + (level - 1) * 5.0f;
		pending_levels++;
		leveled_up = true;
	}
	if (leveled_up) {
		AudioManager::play_sfx(this, SFX_LEVEL_UP);
	}
	if (pending_levels > 0 && state == PLAYING) {
		open_levelup();
	}
}

int Game::available_cores() const {
	return int(std::floor(run_cores));
}

void Game::open_levelup() {
	skill_options.clear();
	collect_skill_options(skill_tree_root);
	state = LEVELUP;
	if (autoplay) {
		for (int i = 0; i < int(skill_options.size()); i++) {
			if (can_purchase_skill(skill_options[i])) {
				choose_skill(i);
				return;
			}
		}
		skip_levelup();
		return;
	}
	get_tree()->set_pause(true);
	hud->show_levelup();
}

void Game::choose_skill(int option_index) {
	if (state != LEVELUP || option_index < 0 || option_index >= int(skill_options.size())) {
		return;
	}
	const int id = skill_options[option_index];
	if (!can_purchase_skill(id)) {
		return;
	}
	purchase_skill(id);
	if (!autoplay) {
		open_levelup();
		return;
	}
	pending_levels--;
	hud->hide_levelup();
	get_tree()->set_pause(false);
	state = PLAYING;
	if (pending_levels > 0) {
		open_levelup();
	}
}

void Game::skip_levelup() {
	if (state != LEVELUP || pending_levels <= 0) {
		return;
	}
	pending_levels--;
	hud->hide_levelup();
	get_tree()->set_pause(false);
	state = PLAYING;
	if (pending_levels > 0) {
		open_levelup();
	}
}

void Game::accept_passive_reward() {
	if (state != PASSIVE_REWARD || pending_passive_item_id < 0) {
		return;
	}
	if (equip_passive_item(pending_passive_item_id)) {
		finish_passive_reward();
		return;
	}
	if (passive_inventory.size() >= 3) {
		hud->show_passive_replacements(pending_passive_item_id);
	}
}

void Game::decline_passive_reward() {
	if (state == PASSIVE_REWARD) {
		finish_passive_reward();
	}
}

void Game::replace_passive_reward(int item_id) {
	if (state != PASSIVE_REWARD || pending_passive_item_id < 0 || item_id == pending_passive_item_id) {
		return;
	}
	size_t *old_index = passive_inventory_index.search(item_id);
	const PassiveItemDef *new_def = passive_catalog.search(pending_passive_item_id);
	if (old_index == nullptr || new_def == nullptr) {
		UtilityFunctions::push_error("No se pudo reemplazar el objeto pasivo seleccionado.");
		return;
	}
	const size_t index = *old_index;
	const PassiveItemStack old_stack = passive_inventory[index];
	if (!passive_inventory_index.remove(item_id)) {
		UtilityFunctions::push_error(vformat("No se pudo retirar el objeto pasivo %d.", item_id));
		return;
	}
	size_t *new_index = passive_inventory_index.insert(pending_passive_item_id, index);
	if (new_index == nullptr) {
		if (passive_inventory_index.insert(item_id, index) == nullptr) {
			UtilityFunctions::push_error(vformat("No se pudo restaurar el objeto pasivo %d.", item_id));
		}
		UtilityFunctions::push_error(vformat("No se pudo equipar el objeto pasivo %d.", pending_passive_item_id));
		return;
	}

	remove_passive_item(old_stack);
	passive_inventory[index] = { pending_passive_item_id, 0, 0.0f };
	PassiveItemStack &new_stack = passive_inventory[index];
	new_stack.applied_value = apply_passive_item(pending_passive_item_id);
	new_stack.stacks = 1;
	passive_inventory_revision++;
	finish_passive_reward();
}

void Game::finish_passive_reward() {
	pending_passive_item_id = -1;
	hud->hide_passive_reward();
	return_from_boss(true);
	state = PLAYING;
	get_tree()->set_pause(false);
}

// ---------------------------------------------------------------- fin de partida / pausa
int Game::score() const {
	return kills * 10 + elite_kills * 150 + int(run_time) * 2 + (level - 1) * 25;
}

void Game::on_player_died() {
	if (state == BOSS) {
		boss_failed = true;
		return;
	}
	if (state == DEAD) {
		return;
	}
	state = DEAD;
	AudioManager::play_music(this, MUSIC_DEATH);
	AudioManager::play_sfx(this, SFX_DEATH);
	const int unspent_cores = int(std::floor(run_cores));
	// Aqui se empareja el nombre registrado con el puntaje final.
	GameData::get().add_run_result(score(), unspent_cores, run_time, kills, level);
	run_cores = 0.0f;
	shake = 1.0f;
	dead_timer = 1.6f;
	Vector3 c = player->get_position() + Vector3(0, 1, 0);
	add_fx(FX_SPHERE, c, c, Color(1.0f, 0.3f, 0.2f, 0.8f), 0.6f, 0.4f, 3.5f, 4.0f);
	add_fx(FX_RING, c, c, Color(1.0f, 0.3f, 0.2f, 0.6f), 0.7f, 0.5f, 7.0f, 3.0f);
}

void Game::toggle_pause() {
	if (state == PLAYING || state == BOSS) {
		paused_state = state;
		state = PAUSED;
		get_tree()->set_pause(true);
		hud->show_pause(true);
	} else if (state == PAUSED) {
		state = paused_state;
		get_tree()->set_pause(false);
		hud->show_pause(false);
	}
}

void Game::dismiss_tutorial() {
	if (state != TUTORIAL) {
		return;
	}
	hud->hide_tutorial();
	state = PLAYING;
	get_tree()->set_pause(false);
}

void Game::quit_to_menu() {
	get_tree()->set_pause(false);
	set_process(false);
	get_tree()->change_scene_to_file("res://scenes/main_menu.tscn");
}

// ---------------------------------------------------------------- efectos
void Game::update_fx(float delta) {
	for (int i = int(fxs.size()) - 1; i >= 0; i--) {
		fxs[i].age += delta;
		if (fxs[i].age >= fxs[i].life) {
			fxs[i] = fxs.back();
			fxs.pop_back();
		}
	}
}

void Game::update_damage_labels(float delta) {
	for (int i = 0; i < DAMAGE_LABELS; i++) {
		if (damage_label_age[i] < 0.0f) {
			continue;
		}
		damage_label_age[i] += delta;
		float age = damage_label_age[i];
		Label3D *label = damage_labels[i];
		Vector3 p = label->get_position();
		p.y += delta * 2.0f;
		label->set_position(p);
		Color c = label->get_modulate();
		c.a = 1.0f - clampf(age / 0.45f, 0.0f, 1.0f);
		label->set_modulate(c);
		if (age >= 0.45f) {
			label->set_visible(false);
			damage_label_age[i] = -1.0f;
		}
	}
}

void Game::damage_number(const Vector3 &pos, float amount, int style) {
	bool crit = style == 1;
	if (damage_label_timer > 0.0f && style == 0) {
		return;
	}
	for (int i = 0; i < DAMAGE_LABELS; i++) {
		if (damage_label_age[i] >= 0.0f) {
			continue;
		}
		Label3D *label = damage_labels[i];
		int value = int(std::round(amount));
		if (style == 2) {
			label->set_text(String("+") + String::num_int64(value));
			label->set_modulate(Color(0.3f, 1.0f, 0.45f));
			label->set_outline_modulate(Color(0.02f, 0.25f, 0.08f));
			label->set_font_size(52);
		} else {
			label->set_text(crit ? String::num_int64(value) + "!" : String::num_int64(value));
			label->set_modulate(crit ? Color(1.0f, 0.9f, 0.2f) : Color(1, 0.9f, 0.85f));
			label->set_outline_modulate(Color(0.5f, 0.05f, 0.05f));
			label->set_font_size(crit ? 52 : 36);
		}
		label->set_position(pos + Vector3(frange(-0.3f, 0.3f), 0, frange(-0.3f, 0.3f)));
		label->set_visible(true);
		damage_label_age[i] = 0.0f;
		damage_label_timer = 0.08f;
		return;
	}
}

void Game::remove_dead() {
	// Compacta el vector: los indices solo cambian aqui, al final del frame.
	size_t w = 0;
	for (size_t r = 0; r < enemies.size(); r++) {
		if (enemies[r].alive) {
			if (w != r) {
				enemies[w] = enemies[r];
			}
			w++;
		}
	}
	enemies.resize(w);
	target_index = -1;
}

// ---------------------------------------------------------------- consultas espaciales
void Game::rebuild_spatial_index() {
	if (use_quadtree) {
		enemy_tree.reset();
		if (enemies.empty()) {
			return;
		}

		float min_x = 0.0f, max_x = 0.0f, min_z = 0.0f, max_z = 0.0f;
		bool found_enemy = false;
		for (const Enemy &e : enemies) {
			if (!e.alive) {
				continue;
			}
			if (!found_enemy) {
				min_x = max_x = e.pos.x;
				min_z = max_z = e.pos.z;
				found_enemy = true;
			} else {
				min_x = std::min(min_x, e.pos.x);
				max_x = std::max(max_x, e.pos.x);
				min_z = std::min(min_z, e.pos.z);
				max_z = std::max(max_z, e.pos.z);
			}
		}
		if (!found_enemy) {
			return;
		}

		const float center_x = (min_x + max_x) * 0.5f;
		const float center_z = (min_z + max_z) * 0.5f;
		const float half_dimension = std::max({ (max_x - min_x) * 0.5f,
				(max_z - min_z) * 0.5f, 0.5f }) + 0.01f;
		// DeSiGNAR: crea el QuadTree y registra cada enemigo vivo como punto espacial.
		using EnemyTree = Designar::QuadTree<EnemySpatialPoint>;
		EnemyTree::Boundary boundary(EnemySpatialPoint(center_x, center_z), half_dimension);
		enemy_tree = std::make_unique<EnemyTree>(boundary);
		for (int i = 0; i < int(enemies.size()); i++) {
			const Enemy &e = enemies[i];
			if (e.alive) {
				enemy_tree->insert(EnemySpatialPoint(e.pos.x, e.pos.z, i));
			}
		}
		return;
	}

	enemy_tree.reset();
	Vector3 p = player->get_position();
	float half = GRID_N * CELL * 0.5f;
	grid_x0 = std::floor(p.x / CELL) * CELL - half;
	grid_z0 = std::floor(p.z / CELL) * CELL - half;
	std::fill(cell_head.begin(), cell_head.end(), -1);
	int n = int(enemies.size());
	cell_next.resize(n);
	for (int i = 0; i < n; i++) {
		const Enemy &e = enemies[i];
		if (!e.alive) {
			continue;
		}
		int cx = std::clamp(int(std::floor((e.pos.x - grid_x0) / CELL)), 0, GRID_N - 1);
		int cz = std::clamp(int(std::floor((e.pos.z - grid_z0) / CELL)), 0, GRID_N - 1);
		int c = cz * GRID_N + cx;
		cell_next[i] = cell_head[c];
		cell_head[c] = i;
	}
}

int Game::nearest_enemy(const Vector3 &pos, float max_dist, const int *exclude_ids, int exclude_count) const {
	int best = -1;
	float best_d = max_dist * max_dist;
	query(pos, max_dist, [&](int i) {
		const Enemy &e = enemies[i];
		if (!e.alive) {
			return;
		}
		float d = dist2_xz(e.pos, pos);
		if (d >= best_d) {
			return;
		}
		bool skip = false;
		for (int k = 0; k < exclude_count; k++) {
			if (exclude_ids[k] == e.id) {
				skip = true;
				break;
			}
		}
		if (!skip) {
			best_d = d;
			best = i;
		}
	});
	return best;
}

int Game::random_enemy_near(const Vector3 &pos, float max_dist) const {
	// Reservoir sampling picks a nearby enemy without allocating a temporary list.
	int chosen = -1;
	int seen = 0;
	float md2 = max_dist * max_dist;
	query(pos, max_dist, [&](int i) {
		const Enemy &e = enemies[i];
		if (e.alive && dist2_xz(e.pos, pos) < md2) {
			seen++;
			if (irand(seen) == 0) {
				chosen = i;
			}
		}
	});
	return chosen;
}

// ---------------------------------------------------------------- render por lotes
void Game::render_enemy(const Enemy &e) {
	const std::vector<Part> &model = g_models[e.elite ? MODEL_ELITE : e.type];
	float grow = std::min(1.0f, e.age / 0.3f); // aparece creciendo
	float s = e.scale * 0.7f * grow;
	Color tint(1.0f, 1.0f, 1.0f);
	Color variant_accent;
	int marker_count = 0;
	float marker_speed = 0.0f;
	switch (e.variant) {
		case EV_FAST:
			tint = Color(0.3f, 0.9f, 1.0f);
			variant_accent = Color(0.08f, 0.95f, 1.0f);
			marker_count = 2;
			marker_speed = 5.0f;
			break;
		case EV_TANK:
			tint = Color(1.0f, 0.82f, 0.18f);
			variant_accent = Color(1.0f, 0.78f, 0.04f);
			marker_count = 3;
			marker_speed = 1.0f;
			break;
		case EV_HEAVY:
			tint = Color(1.0f, 0.18f, 0.82f);
			variant_accent = Color(1.0f, 0.04f, 0.72f);
			marker_count = 4;
			marker_speed = 2.2f;
			break;
		default:
			break;
	}

	Basis rb(Vector3(0, 1, 0), e.yaw);
	rb.rows[0] *= s;
	rb.rows[1] *= s;
	rb.rows[2] *= s;
	float bob = (0.25f + std::sin(e.t * 5.0f) * 0.1f) * e.scale;
	Transform3D M(rb, Vector3(e.pos.x, bob, e.pos.z));

	float flap_speed = e.type == E_WASP ? 55.0f : 40.0f;
	float slash = std::sin(e.t * 7.0f) * 0.5f;
	float flash = e.flash > 0.0f ? 1.0f : 0.0f;

	for (const Part &p : model) {
		const Color part_color = p.color * tint;
		Transform3D w;
		switch (p.anim) {
			case A_NONE:
				w = M * p.local;
				break;
			case A_WING_L:
				w = M * Transform3D(Basis(Vector3(0, 0, 1), std::sin(e.t * flap_speed + p.phase) * 0.6f), p.pivot) * p.local;
				break;
			case A_WING_R:
				w = M * Transform3D(Basis(Vector3(0, 0, 1), -std::sin(e.t * flap_speed + p.phase) * 0.6f), p.pivot) * p.local;
				break;
			case A_BLADE_L:
				w = M * Transform3D(Basis(Vector3(1, 0, 0), slash), p.pivot) * p.local;
				break;
			case A_BLADE_R:
				w = M * Transform3D(Basis(Vector3(1, 0, 0), -slash), p.pivot) * p.local;
				break;
			default: // A_LEG
				w = M * Transform3D(Basis(Vector3(1, 0, 0), std::sin(e.t * 14.0f + p.phase) * 0.4f), p.pivot) * p.local;
				break;
		}
		switch (p.batch) {
			case B_SPHERE:
				lit_sphere.add(w, part_color, flash, p.emis, p.metal, 1.0f);
				break;
			case B_BOX:
				lit_box.add(w, part_color, flash, p.emis, p.metal, 1.0f);
				break;
			case B_CONE:
				lit_cone.add(w, part_color, flash, p.emis, p.metal, 1.0f);
				break;
			default:
				add_box.add(w, part_color, 0.0f, p.emis);
				break;
		}
	}

	if (marker_count > 0) {
		const float marker_radius = std::max(0.32f, e.radius * 0.58f);
		const float marker_size = std::max(0.08f, e.scale * 0.085f);
		const float marker_y = bob + e.scale * 1.55f;
		for (int marker = 0; marker < marker_count; marker++) {
			const float angle = e.t * marker_speed + TAU * float(marker) / float(marker_count);
			const Vector3 marker_pos(e.pos.x + std::cos(angle) * marker_radius,
					marker_y + std::sin(angle * 1.7f) * 0.06f,
					e.pos.z + std::sin(angle) * marker_radius);
			add_sphere.add(make_xf(marker_pos, Vector3(), Vector3(marker_size, marker_size, marker_size)),
					variant_accent, 0.0f, 5.0f);
		}
	}

	float sr = e.radius * 2.6f * grow;
	mix_disc.add(Transform3D(Basis(Vector3(sr, 0, 0), Vector3(0, 0.01f, 0), Vector3(0, 0, sr)), Vector3(e.pos.x, 0.03f, e.pos.z)), Color(0, 0, 0, 0.42f));

	if (e.elite) {
		// Barra de vida flotante, inclinada hacia la camara.
		float frac = clampf(e.hp / e.max_hp, 0.0f, 1.0f);
		Vector3 bp(e.pos.x, 2.9f * e.scale * 0.7f + 1.1f, e.pos.z);
		add_box.add(make_xf(bp, Vector3(-54, 0, 0), Vector3(2.0f, 0.2f, 0.02f)), Color(0.4f, 0.05f, 0.05f, 0.5f), 0.0f, 1.0f);
		add_box.add(make_xf(bp - Vector3((1.0f - frac) * 0.95f, 0, 0), Vector3(-54, 0, 0), Vector3(1.9f * frac, 0.12f, 0.03f)), Color(1.0f, 0.15f, 0.15f, 0.9f), 0.0f, 3.0f);
	}
}

void Game::render_breach() {
	if (!breach_open || state == BOSS || state == PASSIVE_REWARD) {
		return;
	}
	const float pulse = 1.0f + std::sin(run_time * 4.0f) * 0.08f;
	for (int i = 0; i < 16; i++) {
		const float angle = float(i) * TAU / 16.0f;
		Vector3 pos = breach_pos + Vector3(std::cos(angle) * 0.9f, 1.3f + std::sin(angle) * 1.4f, 0);
		const float size = (i % 2 == 0 ? 0.22f : 0.14f) * pulse;
		add_sphere.add(make_xf(pos, Vector3(), Vector3(size, size, size)), Color(0.58f, 0.25f, 1.0f, 0.95f), 0.0f, 5.0f);
	}
	const float radius = 2.2f * pulse;
	mix_disc.add(Transform3D(Basis(Vector3(radius, 0, 0), Vector3(0, 0.02f, 0), Vector3(0, 0, radius)),
			Vector3(breach_pos.x, 0.04f, breach_pos.z)), Color(0.35f, 0.08f, 0.7f, 0.45f));
}

void Game::render_boss_arena() {
	if (state != BOSS && state != PASSIVE_REWARD) {
		return;
	}

	const float half = BOSS_ARENA_HALF_EXTENT;
	const float wall_y = BOSS_ARENA_WALL_HEIGHT * 0.5f;
	const float side_length = half * 2.0f;
	const float wall_inner_edge = half - BOSS_ARENA_WALL_THICKNESS * 0.5f;
	const Color wall_color(0.12f, 0.08f, 0.2f);
	const Color edge_color(0.25f, 0.75f, 1.0f, 0.85f);

	for (int i = 0; i < int(sizeof(BOSS_HAZARD_OFFSETS) / sizeof(BOSS_HAZARD_OFFSETS[0])); i++) {
		const Vector2 offset = BOSS_HAZARD_OFFSETS[i];
		const Vector3 center = boss_arena_pos + Vector3(offset.x, 0, offset.y);
		const float pulse = 0.94f + 0.06f * std::sin(run_time * 5.0f + float(i));
		const float radius = BOSS_HAZARD_RADIUS * pulse;
		mix_disc.add(Transform3D(Basis(Vector3(radius, 0, 0), Vector3(0, 0.025f, 0), Vector3(0, 0, radius)),
				Vector3(center.x, 0.035f, center.z)), Color(0.4f, 0.035f, 0.005f, 0.78f));
		const float core_radius = radius * 0.55f;
		mix_disc.add(Transform3D(Basis(Vector3(core_radius, 0, 0), Vector3(0, 0.03f, 0), Vector3(0, 0, core_radius)),
				Vector3(center.x, 0.04f, center.z)), Color(0.95f, 0.12f, 0.01f, 0.52f));
		for (int ember = 0; ember < 8; ember++) {
			const float angle = float(ember) * TAU / 8.0f + run_time * 0.35f;
			const Vector3 pos = center + Vector3(std::cos(angle) * radius * 0.72f, 0.18f, std::sin(angle) * radius * 0.72f);
			const float size = 0.22f + 0.06f * std::sin(run_time * 8.0f + float(ember + i));
			add_sphere.add(make_xf(pos, Vector3(), Vector3(size, size * 0.45f, size)),
					Color(1.0f, 0.22f, 0.025f, 0.9f), 0.0f, 4.0f);
		}
	}

	lit_box.add(make_xf(boss_arena_pos + Vector3(0, wall_y, -half), Vector3(),
			Vector3(side_length, BOSS_ARENA_WALL_HEIGHT, BOSS_ARENA_WALL_THICKNESS)),
			wall_color, 0.0f, 0.3f, 0.45f, 0.35f);
	lit_box.add(make_xf(boss_arena_pos + Vector3(0, wall_y, half), Vector3(),
			Vector3(side_length, BOSS_ARENA_WALL_HEIGHT, BOSS_ARENA_WALL_THICKNESS)),
			wall_color, 0.0f, 0.3f, 0.45f, 0.35f);
	lit_box.add(make_xf(boss_arena_pos + Vector3(-half, wall_y, 0), Vector3(),
			Vector3(BOSS_ARENA_WALL_THICKNESS, BOSS_ARENA_WALL_HEIGHT, side_length)),
			wall_color, 0.0f, 0.3f, 0.45f, 0.35f);
	lit_box.add(make_xf(boss_arena_pos + Vector3(half, wall_y, 0), Vector3(),
			Vector3(BOSS_ARENA_WALL_THICKNESS, BOSS_ARENA_WALL_HEIGHT, side_length)),
			wall_color, 0.0f, 0.3f, 0.45f, 0.35f);

	const float rail_y = BOSS_ARENA_WALL_HEIGHT - 0.12f;
	const float rail_width = 0.16f;
	add_box.add(make_xf(boss_arena_pos + Vector3(0, rail_y, -wall_inner_edge), Vector3(),
			Vector3(side_length - BOSS_ARENA_WALL_THICKNESS, rail_width, rail_width)),
			edge_color, 0.0f, 2.5f);
	add_box.add(make_xf(boss_arena_pos + Vector3(0, rail_y, wall_inner_edge), Vector3(),
			Vector3(side_length - BOSS_ARENA_WALL_THICKNESS, rail_width, rail_width)),
			edge_color, 0.0f, 2.5f);
	add_box.add(make_xf(boss_arena_pos + Vector3(-wall_inner_edge, rail_y, 0), Vector3(),
			Vector3(rail_width, rail_width, side_length - BOSS_ARENA_WALL_THICKNESS)),
			edge_color, 0.0f, 2.5f);
	add_box.add(make_xf(boss_arena_pos + Vector3(wall_inner_edge, rail_y, 0), Vector3(),
			Vector3(rail_width, rail_width, side_length - BOSS_ARENA_WALL_THICKNESS)),
			edge_color, 0.0f, 2.5f);

	const float floor_y = 0.06f;
	const float floor_width = 0.12f;
	add_box.add(make_xf(boss_arena_pos + Vector3(0, floor_y, -wall_inner_edge), Vector3(),
			Vector3(side_length - BOSS_ARENA_WALL_THICKNESS, floor_width, floor_width)),
			edge_color, 0.0f, 1.6f);
	add_box.add(make_xf(boss_arena_pos + Vector3(0, floor_y, wall_inner_edge), Vector3(),
			Vector3(side_length - BOSS_ARENA_WALL_THICKNESS, floor_width, floor_width)),
			edge_color, 0.0f, 1.6f);
	add_box.add(make_xf(boss_arena_pos + Vector3(-wall_inner_edge, floor_y, 0), Vector3(),
			Vector3(floor_width, floor_width, side_length - BOSS_ARENA_WALL_THICKNESS)),
			edge_color, 0.0f, 1.6f);
	add_box.add(make_xf(boss_arena_pos + Vector3(wall_inner_edge, floor_y, 0), Vector3(),
			Vector3(floor_width, floor_width, side_length - BOSS_ARENA_WALL_THICKNESS)),
			edge_color, 0.0f, 1.6f);
}

void Game::render() {
	lit_sphere.begin();
	lit_box.begin();
	lit_gem.begin();
	lit_cone.begin();
	add_sphere.begin();
	add_box.begin();
	add_cyl.begin();
	mix_disc.begin();

	render_boss_arena();
	for (const Enemy &e : enemies) {
		if (e.alive) {
			render_enemy(e);
		}
	}
	render_breach();

	// Balas
	for (const Bullet &b : bullets) {
		float yaw = std::atan2(-b.vel.x, -b.vel.z);
		float k = b.crit ? 1.7f : 1.0f;
		Transform3D t = make_xf(b.pos, Vector3(0, yaw * 180.0f / PI, 0), Vector3(0.1f * k, 0.1f * k, 0.75f * k));
		add_box.add(t, b.crit ? Color(1.0f, 0.95f, 0.6f, 1.0f) : Color(1.0f, 0.7f, 0.22f, 1.0f), 0.0f, b.crit ? 6.0f : 4.0f);
	}

	// Misiles
	for (const Missile &m : missiles) {
		float yaw = std::atan2(-m.vel.x, -m.vel.z) * 180.0f / PI;
		lit_box.add(make_xf(m.pos, Vector3(0, yaw, 0), Vector3(0.16f, 0.16f, 0.55f)), Color(0.85f, 0.87f, 0.9f), 0.0f, 0.3f, 0.6f);
		Vector3 back = m.pos - m.vel.normalized() * 0.4f;
		float fl = 0.3f + frand() * 0.15f;
		add_sphere.add(make_xf(back, Vector3(), Vector3(fl, fl, fl)), Color(1.0f, 0.6f, 0.2f, 0.9f), 0.0f, 5.0f);
	}

	// Acido enemigo
	for (const EnemyShot &s : shots) {
		const float r = (s.boss_shot ? 0.5f : 0.42f) + std::sin(s.life * 20.0f) * 0.05f;
		const Color shot_color = s.boss_shot
				? Color(0.88f, 0.25f, 1.0f, 0.95f)
				: Color(0.45f, 1.0f, 0.25f, 0.95f);
		add_sphere.add(make_xf(s.pos, Vector3(), Vector3(r, r, r)), shot_color, 0.0f, 4.0f);
		const Color shadow_color = s.boss_shot ? Color(0.22f, 0.03f, 0.3f, 0.4f) : Color(0, 0, 0, 0.3f);
		mix_disc.add(Transform3D(Basis(Vector3(0.5f, 0, 0), Vector3(0, 0.01f, 0), Vector3(0, 0, 0.5f)),
				Vector3(s.pos.x, 0.03f, s.pos.z)), shadow_color);
	}

	// Cristales de experiencia y nucleos
	for (const Pickup &p : pickups) {
		float y = 0.45f + std::sin(p.t * 4.0f) * 0.08f;
		float yaw = p.t * 172.0f;
		if (p.hazard != PH_NONE) {
			Color hazard_color(1.0f, 0.08f, 0.08f);
			if (p.hazard == PH_SLOW) {
				hazard_color = Color(0.72f, 0.16f, 1.0f);
			} else if (p.hazard == PH_CORE_LOSS) {
				hazard_color = Color(1.0f, 0.42f, 0.04f);
			}
			Vector3 c(p.pos.x, y + 0.1f, p.pos.z);
			lit_gem.add(make_xf(c, Vector3(0, yaw, 0), Vector3(0.62f, 0.8f, 0.62f)),
					hazard_color, 0.0f, 4.5f, 0.0f);
			add_sphere.add(make_xf(c, Vector3(), Vector3(0.95f, 0.95f, 0.95f)),
					Color(hazard_color.r, hazard_color.g, hazard_color.b, 0.2f), 0.0f, 3.5f);
		} else if (p.item) {
			const PassiveItemDef *def = passive_catalog.search(p.item_id);
			if (def != nullptr) {
				const float size = def->rarity == PR_EPIC ? 0.72f : def->rarity == PR_RARE ? 0.62f : 0.52f;
				Vector3 item_pos(p.pos.x, y + 0.1f, p.pos.z);
				lit_gem.add(make_xf(item_pos, Vector3(0, yaw, 0), Vector3(size, size * 1.3f, size)), def->color, 0.0f, 4.0f, 0.0f);
				add_sphere.add(make_xf(item_pos, Vector3(), Vector3(size * 1.8f, size * 1.8f, size * 1.8f)),
						Color(def->color.r, def->color.g, def->color.b, 0.15f), 0.0f, 2.5f);
			}
		} else if (p.heal) {
			// Botiquin: cruz verde que gira, con halo.
			Vector3 c(p.pos.x, y + 0.2f, p.pos.z);
			Color green(0.2f, 1.0f, 0.4f);
			lit_box.add(make_xf(c, Vector3(0, yaw, 0), Vector3(0.6f, 0.2f, 0.2f)), green, 0.0f, 3.5f, 0.0f);
			lit_box.add(make_xf(c, Vector3(0, yaw, 0), Vector3(0.2f, 0.6f, 0.2f)), green, 0.0f, 3.5f, 0.0f);
			float halo = 1.0f + std::sin(p.t * 5.0f) * 0.12f;
			add_sphere.add(make_xf(c, Vector3(), Vector3(halo, halo, halo)), Color(0.2f, 1.0f, 0.4f, 0.12f), 0.0f, 2.0f);
		} else if (p.core) {
			lit_sphere.add(make_xf(Vector3(p.pos.x, y, p.pos.z), Vector3(), Vector3(0.44f, 0.44f, 0.44f)), Color(1.0f, 0.85f, 0.15f), 0.0f, 4.0f, 0.0f);
		} else if (p.value >= 4.0f) {
			lit_gem.add(make_xf(Vector3(p.pos.x, y + 0.1f, p.pos.z), Vector3(0, yaw, 0), Vector3(0.6f, 0.96f, 0.6f)), Color(0.9f, 0.3f, 1.0f), 0.0f, 3.0f, 0.0f);
		} else {
			lit_gem.add(make_xf(Vector3(p.pos.x, y, p.pos.z), Vector3(0, yaw, 0), Vector3(0.36f, 0.58f, 0.36f)), Color(0.25f, 0.7f, 1.0f), 0.0f, 2.5f, 0.0f);
		}
	}

	// Jarrones de curacion
	for (const Jar &j : jars) {
		float grow = std::min(1.0f, j.age / 0.35f);
		float sx = grow, sy = grow;
		float fl = 0.0f;
		Color clay(0.62f, 0.34f, 0.18f);
		Color dark(0.26f, 0.13f, 0.08f);
		Color glow(0.2f, 1.0f, 0.45f);
		Vector3 b(j.pos.x, 0, j.pos.z);
		lit_sphere.add(make_xf(b + Vector3(0, 0.08f * sy, 0), Vector3(), Vector3(0.5f * sx, 0.14f * sy, 0.5f * sx)), dark, fl, 0.0f, 0.1f);
		lit_sphere.add(make_xf(b + Vector3(0, 0.5f * sy, 0), Vector3(), Vector3(0.82f * sx, 0.86f * sy, 0.82f * sx)), clay, fl, 0.0f, 0.1f);
		lit_sphere.add(make_xf(b + Vector3(0, 0.55f * sy, 0), Vector3(), Vector3(0.86f * sx, 0.12f * sy, 0.86f * sx)), glow, fl, 2.6f, 0.0f); // franja que indica curacion
		lit_sphere.add(make_xf(b + Vector3(0, 0.88f * sy, 0), Vector3(), Vector3(0.56f * sx, 0.4f * sy, 0.56f * sx)), clay, fl, 0.0f, 0.1f);
		lit_sphere.add(make_xf(b + Vector3(0, 1.08f * sy, 0), Vector3(), Vector3(0.34f * sx, 0.3f * sy, 0.34f * sx)), dark, fl, 0.0f, 0.1f);
		lit_sphere.add(make_xf(b + Vector3(0, 1.22f * sy, 0), Vector3(), Vector3(0.5f * sx, 0.1f * sy, 0.5f * sx)), clay, fl, 0.0f, 0.1f);
		float halo = 1.7f + std::sin(run_time * 3.0f + j.id) * 0.15f;
		add_sphere.add(make_xf(b + Vector3(0, 0.6f, 0), Vector3(), Vector3(halo, halo, halo) * grow), Color(0.2f, 1.0f, 0.45f, 0.05f), 0.0f, 1.5f);
		mix_disc.add(Transform3D(Basis(Vector3(1.2f * grow, 0, 0), Vector3(0, 0.01f, 0), Vector3(0, 0, 1.2f * grow)), Vector3(j.pos.x, 0.03f, j.pos.z)), Color(0, 0, 0, 0.42f));
		if (j.open_progress > 0.0f) {
			const float progress = clampf(j.open_progress / JAR_OPEN_SECONDS, 0.0f, 1.0f);
			const Vector3 bar_pos = b + Vector3(0, 1.65f, 0);
			add_box.add(make_xf(bar_pos, Vector3(), Vector3(1.0f, 0.08f, 0.08f)),
					Color(0.035f, 0.07f, 0.08f), 0.0f, 0.2f);
			add_box.add(make_xf(bar_pos - Vector3((1.0f - progress) * 0.46f, 0, 0), Vector3(),
							Vector3(std::max(0.02f, progress * 0.92f), 0.09f, 0.1f)),
					Color(0.3f, 1.0f, 0.52f), 0.0f, 3.2f);
		}
	}

	// Esporas luminosas flotando: posiciones fijas en el mundo calculadas con un hash.
	{
		Vector3 c = player->get_position();
		const float CELL_M = 5.0f;
		int cx0 = int(std::floor(c.x / CELL_M)), cz0 = int(std::floor(c.z / CELL_M));
		for (int dz = -5; dz <= 5; dz++) {
			for (int dx = -6; dx <= 6; dx++) {
				int cx = cx0 + dx, cz = cz0 + dz;
				uint32_t h = uint32_t(cx) * 73856093u ^ uint32_t(cz) * 19349663u;
				h ^= h >> 13;
				h *= 0x5bd1e995u;
				h ^= h >> 15;
				if ((h & 3u) != 0u) {
					continue;
				}
				float fx = ((h >> 8) & 255u) / 255.0f, fz = ((h >> 16) & 255u) / 255.0f, fy = ((h >> 24) & 255u) / 255.0f;
				float ph = fy * 40.0f;
				Vector3 mp((cx + fx) * CELL_M + std::sin(run_time * 0.4f + ph) * 0.5f, 0.5f + fy * 2.6f + std::sin(run_time * 0.7f + ph) * 0.3f, (cz + fz) * CELL_M);
				float sz = 0.07f + fx * 0.07f;
				bool violet = (h & 4u) != 0u;
				add_sphere.add(make_xf(mp, Vector3(), Vector3(sz, sz, sz)), violet ? Color(0.8f, 0.4f, 1.0f, 0.7f) : Color(0.35f, 0.85f, 1.0f, 0.7f), 0.0f, 2.5f);
			}
		}
	}

	// Bombardeos en camino: marca en el suelo + haz que se ensancha
	for (const Strike &s : strikes) {
		float k = s.t / 0.7f;
		float d = s.radius * 2.0f;
		add_cyl.add(make_xf(Vector3(s.pos.x, 0.05f, s.pos.z), Vector3(), Vector3(d, 0.02f, d)), Color(1.0f, 0.2f, 0.1f, 0.2f + 0.15f * k), 0.0f, 1.0f);
		float g = 0.24f * (1.0f + 3.0f * k);
		add_cyl.add(make_xf(Vector3(s.pos.x, 15.0f, s.pos.z), Vector3(), Vector3(g, 30.0f, g)), Color(1.0f, 0.25f, 0.1f, 0.6f), 0.0f, 4.0f);
	}

	// Efectos temporales
	for (const Fx &f : fxs) {
		float k = f.age / f.life;
		float ease = 1.0f - (1.0f - k) * (1.0f - k);
		Color c = f.color;
		c.a *= (1.0f - k);
		switch (f.kind) {
			case FX_SPHERE: {
				float d = lerpf(f.r0, f.r1, ease) * 2.0f;
				add_sphere.add(make_xf(f.a, Vector3(), Vector3(d, d * 0.8f, d)), c, 0.0f, f.energy);
			} break;
			case FX_RING: {
				float d = lerpf(f.r0, f.r1, ease) * 2.0f;
				add_cyl.add(make_xf(Vector3(f.a.x, 0.08f, f.a.z), Vector3(), Vector3(d, 0.03f, d)), c, 0.0f, f.energy);
			} break;
			default: { // FX_BEAM
				Vector3 dvec = f.b - f.a;
				float len = dvec.length();
				if (len < 0.001f) {
					break;
				}
				Vector3 z = dvec / len;
				Vector3 up = std::fabs(z.y) > 0.99f ? Vector3(1, 0, 0) : Vector3(0, 1, 0);
				Vector3 x = up.cross(z).normalized();
				Vector3 y = z.cross(x);
				float th = f.r0 * (1.0f - k);
				add_box.add(Transform3D(Basis(x * th, y * th, z * len), (f.a + f.b) * 0.5f), c, 0.0f, f.energy);
			} break;
		}
	}

	// Habilidades visibles alrededor del jugador
	Vector3 pp = player->get_position();
	if (player->alive) {
		int drone_lv = taken[U_DRONES];
		if (drone_lv > 0) {
			float radius = 2.6f + drone_lv * 0.15f;
			for (int d = 0; d < drone_lv; d++) {
				float a = drone_angle + TAU * d / drone_lv;
				Vector3 dp = pp + Vector3(std::cos(a) * radius, 1.2f, std::sin(a) * radius);
				float spin = run_time * 460.0f;
				lit_sphere.add(make_xf(dp, Vector3(), Vector3(0.44f, 0.44f, 0.44f)), Color(0.2f, 0.22f, 0.25f), 0.0f, 0.0f, 0.8f);
				add_box.add(make_xf(dp, Vector3(0, spin, 0), Vector3(0.75f, 0.04f, 0.12f)), Color(0.3f, 0.9f, 1.0f, 1.0f), 0.0f, 3.0f);
				add_box.add(make_xf(dp, Vector3(0, spin + 90.0f, 0), Vector3(0.75f, 0.04f, 0.12f)), Color(0.3f, 0.9f, 1.0f, 1.0f), 0.0f, 3.0f);
				mix_disc.add(Transform3D(Basis(Vector3(0.5f, 0, 0), Vector3(0, 0.01f, 0), Vector3(0, 0, 0.5f)), Vector3(dp.x, 0.03f, dp.z)), Color(0, 0, 0, 0.3f));
			}
		}
		if (player->temporary_shield_time > 0.0f ||
				(player->shield_max > 0.0f && player->shield > 0.5f)) {
			float frac = player->temporary_shield_time > 0.0f
					? player->temporary_shield_time / 3.0f
					: player->shield / player->shield_max;
			float d = 2.5f + std::sin(run_time * 3.0f) * 0.06f;
			add_sphere.add(make_xf(pp + Vector3(0, 1.1f, 0), Vector3(), Vector3(d, d * 1.1f, d)),
					Color(0.3f, 0.65f, 1.0f, 0.02f + 0.08f * frac), 0.0f, 1.2f);
		}
		// Anillo que indica el impulso disponible.
		if (player->dash_cd <= 0.0f) {
			add_cyl.add(make_xf(Vector3(pp.x, 0.04f, pp.z), Vector3(), Vector3(1.5f, 0.01f, 1.5f)), Color(0.3f, 0.85f, 1.0f, 0.12f), 0.0f, 1.5f);
		}
	}

	mix_disc.flush();
	lit_sphere.flush();
	lit_box.flush();
	lit_gem.flush();
	lit_cone.flush();
	add_sphere.flush();
	add_box.flush();
	add_cyl.flush();
}

} // namespace cc

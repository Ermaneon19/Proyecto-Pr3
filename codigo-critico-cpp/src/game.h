// Orquestador de la partida: mundo, camara, oleadas, colisiones espaciales,
// armas/habilidades, experiencia/niveles y fin de partida.
//
// Enemigos, balas, recolectables y efectos NO son nodos: son structs en vectores
// contiguos que se simulan en C++ y se dibujan con MultiMesh (ver batch.h).
#pragma once

#include "batch.h"

// DeSiGNAR: punto 2D y estructura espacial QuadTree para buscar enemigos cercanos.
#include <point2D.hpp>
#include <quadtree.hpp>
#include <mtreenode.hpp>
#include <map.hpp>
#include <randomizedtree.hpp>

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/label3d.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>

#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace cc {

class Player;
class Hud;

// Mejoras que se eligen al subir de nivel.
enum Upgrade {
	U_DMG,
	U_RATE,
	U_MULTI,
	U_PIERCE,
	U_CRIT,
	U_SPEED,
	U_HP,
	U_MAGNET,
	U_STRIKE,
	U_DRONES,
	U_NOVA,
	U_CHAIN,
	U_MISSILE,
	U_SHIELD,
	U_HEAL, // solo aparece cuando todo lo demas esta al maximo
	U_COUNT
};

struct UpgradeDef {
	const char *title;
	const char *desc;
	int max;
	bool ability; // true = habilidad/arma nueva (se etiqueta "NUEVO" al nivel 0)
};

enum EnemyType {
	E_INSECT, // basico
	E_WASP, // rapido y fragil
	E_BEETLE, // lento y blindado
	E_SPITTER, // dispara acido a distancia
	E_TYPE_COUNT
};

enum EnemyVariant {
	EV_NORMAL,
	EV_FAST,
	EV_TANK,
	EV_HEAVY,
	EV_COUNT
};

struct Enemy {
	godot::Vector3 pos;
	godot::Vector3 knock;
	float yaw = 0.0f;
	float hp = 25.0f;
	float max_hp = 25.0f;
	float speed = 3.0f;
	float radius = 0.5f;
	float contact_dps = 10.0f;
	float damage_mult = 1.0f;
	float scale = 1.0f;
	float t = 0.0f;
	float age = 0.0f;
	float flash = 0.0f;
	float drone_cd = 0.0f;
	float shoot_cd = 0.0f;
	float xp = 1.0f;
	int id = 0;
	uint8_t type = E_INSECT;
	uint8_t variant = EV_NORMAL;
	bool elite = false;
	bool boss = false;
	bool alive = true;
};

enum SkillCategory {
	SK_ARMAMENT,
	SK_CHASSIS,
	SK_SYSTEMS
};

enum SkillId {
	SK_RIFLE_BASE,
	SK_HEAVY_CALIBER,
	SK_BURST_FIRE,
	SK_PIERCING,
	SK_ORBITAL,
	SK_FRAME_BASE,
	SK_TANK_FRAME,
	SK_MOBILITY_FRAME,
	SK_ENERGY_SHIELD,
	SK_CORE_BASE,
	SK_REGENERATOR,
	SK_EXTRACTOR,
	SK_SHOCKWAVE,
	SK_DRONES,
	SK_CHAIN_LIGHTNING,
	SK_PRECISION_AFFINITY,
	SK_PRECISION_AMMO,
	SK_REACTIVE_ARMOR,
	SK_ABSORPTION_PLATES,
	SK_MISSILE_NETWORK,
	SK_MISSILE_PAYLOAD,
	S_COUNT
};

struct SkillDef {
	const char *title;
	const char *desc;
	SkillCategory category;
	int parent;
	int cost;
	int max;
	int exclusive_group;
};

struct EnemySpatialPoint : Designar::GenPoint2D<Designar::real_t> {
	// DeSiGNAR: adapta la posicion del enemigo al punto usado por QuadTree.
	using Base = Designar::GenPoint2D<Designar::real_t>;
	int enemy_index = -1;

	EnemySpatialPoint(Designar::real_t x = 0.0, Designar::real_t z = 0.0, int index = -1)
			: Base(x, z), enemy_index(index) {}
};

struct Bullet {
	godot::Vector3 pos;
	godot::Vector3 vel;
	float damage = 10.0f;
	float life = 1.1f;
	int pierce_left = 0;
	bool crit = false;
	int hit_ids[8];
	int hit_count = 0;
};

struct Missile {
	godot::Vector3 pos;
	godot::Vector3 vel;
	float damage = 10.0f;
	float radius = 2.2f;
	float life = 3.0f;
};

struct EnemyShot {
	godot::Vector3 pos;
	godot::Vector3 vel;
	float damage = 8.0f;
	float life = 4.0f;
	bool boss_shot = false;
};

enum PickupHazard {
	PH_NONE,
	PH_DAMAGE,
	PH_SLOW,
	PH_CORE_LOSS,
};

struct Pickup {
	godot::Vector3 pos;
	float value = 1.0f;
	float vel = 0.0f;
	float t = 0.0f;
	bool core = false;
	bool heal = false;
	bool item = false;
	bool attracted = false;
	PickupHazard hazard = PH_NONE;
	int item_id = -1;
};

enum PickupKind {
	PK_XP,
	PK_CORE,
	PK_HEAL,
	PK_ITEM,
	PK_HAZARD,
};

enum PassiveCategory {
	PC_ATTACK,
	PC_DEFENSE,
	PC_UTILITY,
	PC_COUNT
};

enum PassiveRarity {
	PR_COMMON,
	PR_RARE,
	PR_EPIC,
	PR_COUNT
};

enum PassiveEffect {
	PE_DAMAGE,
	PE_CRIT_CHANCE,
	PE_PROJECTILE,
	PE_MAX_HP,
	PE_DAMAGE_REDUCTION,
	PE_SHIELD,
	PE_MAGNET,
	PE_CORE_MULT,
	PE_SPEED
};

struct PassiveItemDef {
	const char *name = "";
	const char *description = "";
	PassiveCategory category = PC_ATTACK;
	PassiveRarity rarity = PR_COMMON;
	PassiveEffect effect = PE_DAMAGE;
	int max_stacks = 1;
	float value = 0.0f;
	godot::Color color;
};

struct PassiveItemStack {
	int item_id = -1;
	int stacks = 0;
	float applied_value = 0.0f;
};

// Jarron de curacion que se abre al interactuar junto a el.
struct Jar {
	godot::Vector3 pos;
	float open_progress = 0.0f;
	float age = 0.0f;
	int id = 0;
};

struct Strike {
	godot::Vector3 pos;
	float radius = 2.6f;
	float damage = 10.0f;
	float t = 0.0f;
};

enum FxKind {
	FX_SPHERE, // esfera que crece y se desvanece (explosiones, muertes)
	FX_RING, // disco plano que se expande (pulso de choque)
	FX_BEAM, // segmento entre dos puntos (rayo en cadena, estela)
};

struct Fx {
	godot::Vector3 a;
	godot::Vector3 b;
	godot::Color color;
	float age = 0.0f;
	float life = 0.3f;
	float r0 = 0.3f;
	float r1 = 1.0f;
	float energy = 3.0f;
	uint8_t kind = FX_SPHERE;
};

class Game : public godot::Node3D {
	GDCLASS(Game, godot::Node3D)

public:
	enum State {
		PLAYING,
		LEVELUP,
		PAUSED,
		BOSS,
		PASSIVE_REWARD,
		DEAD,
		TUTORIAL,
	};

	static const UpgradeDef UPGRADES[U_COUNT];
	static const SkillDef SKILLS[S_COUNT];
	static const int MAX_ENEMIES = 320;

	void _ready() override;
	void _process(double delta) override;
	~Game();

	// --- Estado que lee el HUD ---
	Player *player = nullptr;
	godot::Camera3D *camera = nullptr;
	State state = PLAYING;
	State paused_state = PLAYING;
	float run_time = 0.0f;
	int kills = 0;
	int elite_kills = 0;
	int level = 1;
	float xp = 0.0f;
	float xp_next = 4.0f;
	float run_cores = 0.0f;
	int plasma_grenades = 3;
	float player_slow_time = 0.0f;
	int taken[U_COUNT] = {};
	int skill_levels[S_COUNT] = {};
	std::vector<int> skill_options;
	float strike_timer = 2.0f, strike_interval = 6.0f;
	float nova_timer = 2.0f, nova_interval = 5.0f;
	float chain_timer = 1.5f, chain_interval = 2.6f;
	float missile_timer = 2.5f, missile_interval = 3.5f;

	int score() const;
	int enemy_count() const { return int(enemies.size()); }
	int rifle_level() const;
	int available_cores() const;
	bool is_breach_marker_active() const {
		return breach_open && state != BOSS && state != PASSIVE_REWARD && state != DEAD;
	}
	godot::Vector3 get_breach_position() const { return breach_pos; }
	bool skill_unlocked(int id) const;
	bool skill_branch_closed(int id) const;
	const Designar::MTreeNode<int> *get_skill_tree() const { return skill_tree_root; }
	const std::vector<PassiveItemStack> &get_passive_inventory() const { return passive_inventory; }
	const PassiveItemDef *get_passive_item(int id) const { return passive_catalog.search(id); }
	int passive_inventory_revision = 0;

	// --- Acciones desde el HUD ---
	void choose_skill(int option_index);
	void skip_levelup();
	void toggle_pause();
	void quit_to_menu();
	void accept_passive_reward();
	void decline_passive_reward();
	void replace_passive_reward(int item_id);
	void dismiss_tutorial();

protected:
	static void _bind_methods() {}

private:
	// mundo
	godot::Node3D *world = nullptr;
	godot::MeshInstance3D *ground = nullptr;
	Hud *hud = nullptr;
	float shake = 0.0f;

	// entidades
	std::vector<Enemy> enemies;
	std::vector<Enemy> arena_enemies;
	std::vector<Bullet> bullets;
	std::vector<Missile> missiles;
	std::vector<EnemyShot> shots;
	std::vector<Pickup> pickups;
	std::vector<Strike> strikes;
	std::vector<Fx> fxs;
	std::vector<Jar> jars;
	int next_enemy_id = 1;
	int next_jar_id = 1;
	float jar_timer = 0.0f;
	godot::Vector3 jar_player_position;
	bool jar_player_position_initialized = false;

	// Modo demo para pruebas (variable de entorno CC_AUTOPLAY): el soldado camina
	// solo y elige mejoras automaticamente. Con CC_AUTOPLAY=god ademas no recibe dano.
	bool autoplay = false;
	bool autoplay_god = false;

	// oleadas
	float spawn_timer = 1.0f;
	float next_elite = 60.0f;
	int pending_levels = 0;
	float dead_timer = 0.0f;
	Designar::MTreeNode<int> *skill_tree_root = nullptr;
	Designar::MTreeNode<int> *passive_tree_root = nullptr;
	Designar::HashMap<int, PassiveItemDef> passive_catalog;
	Designar::HashMap<int, size_t> passive_inventory_index;
	std::vector<PassiveItemStack> passive_inventory;
	int pending_passive_item_id = -1;

	static constexpr float BOSS_ARENA_HALF_EXTENT = 20.0f;
	static constexpr float BOSS_ARENA_WALL_HEIGHT = 4.0f;
	static constexpr float BOSS_ARENA_WALL_THICKNESS = 1.0f;

	// DeSiGNAR RandTree registra las variantes desbloqueadas; el sorteo ponderado es explícito.
	Designar::RandomizedTree<int> unlocked_variants;
	Designar::RandomizedTree<int> enemy_spawn_tickets;
	int enemy_spawn_time_tier = -1;
	int enemy_spawn_variant_count = -1;
	bool breach_open = false;
	bool breach_resolved = false;
	bool boss_active = false;
	bool boss_defeated = false;
	bool boss_failed = false;
	godot::Vector3 breach_pos;
	float breach_time_remaining = 0.0f;
	godot::Vector3 arena_return_pos;
	godot::Vector3 boss_arena_pos;

	// armas
	float fire_timer = 0.0f;
	float drone_angle = 0.0f;
	float dash_trail_timer = 0.0f;
	int target_index = -1;

	// Indices espaciales para las consultas de enemigos.
	static const int GRID_N = 64;
	static constexpr float CELL = 2.0f;
	std::vector<int> cell_head;
	std::vector<int> cell_next;
	// DeSiGNAR: indice espacial alternativo al grid; reemplaza el recorrido completo de enemigos.
	std::unique_ptr<Designar::QuadTree<EnemySpatialPoint>> enemy_tree;
	bool use_quadtree = true;
	float grid_x0 = 0.0f, grid_z0 = 0.0f;

	// render por lotes
	Batch lit_sphere, lit_box, lit_gem, lit_cone;
	Batch add_sphere, add_box, add_cyl;
	Batch mix_disc;

	// numeros de dano
	static const int DAMAGE_LABELS = 14;
	godot::Label3D *damage_labels[DAMAGE_LABELS] = {};
	float damage_label_age[DAMAGE_LABELS];
	float damage_label_timer = 0.0f;

	void build_world();
	void build_batches();
	void init_damage_labels();
	void build_skill_tree();
	void build_passive_catalog();
	void rebuild_enemy_spawn_distribution();
	Designar::MTreeNode<int> *find_skill_node(int id) const;
	void collect_skill_options(const Designar::MTreeNode<int> *node);
	bool can_purchase_skill(int id) const;
	void purchase_skill(int id);
	void apply_skill(int id);
	void unlock_enemy_variants();
	int choose_enemy_variant();
	int choose_passive_item();
	bool equip_passive_item(int id);
	float apply_passive_item(int id);
	void remove_passive_item(const PassiveItemStack &stack);
	void finish_passive_reward();
	void return_from_boss(bool victory);
	void update_breach(float delta);
	void enter_breach();
	void finish_boss(bool won);
	void use_plasma_grenade();
	void update_boss_hazards(float delta);
	void render_boss_arena();
	void render_breach();

	void update_camera(float delta);
	void update_player(float delta);
	void update_weapons(float delta);
	void update_spawning(float delta);
	void update_enemies(float delta);
	void update_bullets(float delta);
	void update_missiles(float delta);
	void update_shots(float delta);
	void update_pickups(float delta);
	void update_strikes(float delta);
	void update_jars(float delta);
	void spawn_jar(float min_dist, float max_dist);
	bool open_jar(int index);
	void update_fx(float delta);
	void update_damage_labels(float delta);
	void update_music();
	void remove_dead();
	void render();
	void render_enemy(const Enemy &e);

	void spawn_enemy(bool elite, float minutes, bool boss = false);
	void damage_enemy(int index, float amount, bool crit = false, float xp_multiplier = 1.0f, bool allow_core_drop = true);
	void spawn_pickup(const godot::Vector3 &pos, int kind, float value, int item_id = -1, PickupHazard hazard = PH_NONE);
	void collect(const Pickup &p);
	void open_levelup();
	void on_player_died();
	void explode(const godot::Vector3 &pos, float radius, float dmg, const godot::Color &color);
	void add_fx(uint8_t kind, const godot::Vector3 &a, const godot::Vector3 &b, const godot::Color &color, float life, float r0, float r1, float energy = 3.0f);
	// style: 0 = normal, 1 = critico, 2 = curacion
	void damage_number(const godot::Vector3 &pos, float amount, int style);

	void rebuild_spatial_index();
	int nearest_enemy(const godot::Vector3 &pos, float max_dist, const int *exclude_ids = nullptr, int exclude_count = 0) const;
	int random_enemy_near(const godot::Vector3 &pos, float max_dist) const;

	template <typename F>
	inline void query(const godot::Vector3 &pos, float r, F &&fn) const {
		if (use_quadtree) {
			if (!enemy_tree) {
				return;
			}
			// DeSiGNAR: consulta circular del QuadTree y resultado en DynArray.
			using EnemyTree = Designar::QuadTree<EnemySpatialPoint>;
			EnemyTree::Boundary range(EnemySpatialPoint(pos.x, pos.z), r);
			Designar::DynArray<EnemySpatialPoint> found = enemy_tree->query_range(range);
			for (const EnemySpatialPoint &point : found) {
				if (point.enemy_index >= 0 && point.enemy_index < int(enemies.size())) {
					fn(point.enemy_index);
				}
			}
			return;
		}

		int x0 = int(std::floor((pos.x - r - grid_x0) / CELL));
		int x1 = int(std::floor((pos.x + r - grid_x0) / CELL));
		int z0 = int(std::floor((pos.z - r - grid_z0) / CELL));
		int z1 = int(std::floor((pos.z + r - grid_z0) / CELL));
		if (x0 < 0) x0 = 0;
		if (z0 < 0) z0 = 0;
		if (x1 >= GRID_N) x1 = GRID_N - 1;
		if (z1 >= GRID_N) z1 = GRID_N - 1;
		for (int z = z0; z <= z1; z++) {
			for (int x = x0; x <= x1; x++) {
				for (int i = cell_head[z * GRID_N + x]; i >= 0; i = cell_next[i]) {
					fn(i);
				}
			}
		}
	}
};

} // namespace cc

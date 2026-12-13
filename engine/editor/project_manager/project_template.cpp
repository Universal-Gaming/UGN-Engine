/**************************************************************************/
/*  project_template.cpp                                                  */

#include "project_template.h"

#include "core/io/config_file.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_saver.h"
#include "core/object/class_registry.h"
#include "editor/project_manager/lantern_cove.h"
#include "editor/project_manager/ugn_starter_templates.gen.h"
#include "scene/planar/camera_planar.h"
#include "scene/planar/entity_planar.h"
#include "scene/resources/environment.h"
#include "scene/resources/prefab.h"
#include "scene/resources/sky.h"
#include "scene/resources/spatial/box_shape_spatial.h"
#include "scene/resources/spatial/capsule_shape_spatial.h"
#include "scene/resources/spatial/primitive_meshes.h"
#include "scene/resources/spatial/sky_material.h"
#include "scene/spatial/camera_spatial.h"
#include "scene/spatial/entity_spatial.h"
#include "scene/spatial/light_spatial.h"
#include "scene/spatial/mesh_instance_spatial.h"
#include "scene/spatial/physics/character_body_spatial.h"
#include "scene/spatial/physics/collision_shape_spatial.h"
#include "scene/spatial/physics/static_body_spatial.h"
#include "scene/spatial/world_environment.h"
#include "scene/ui/box_container.h"
#include "scene/ui/button.h"
#include "scene/ui/center_container.h"
#include "scene/ui/label.h"
#include "scene/ui/line_edit.h"

namespace {

struct Recipe {
	ProjectTemplates::Entry entry;
	Entity *(*build)();
	// Null when the template reads no input actions.
	void (*add_settings)(ProjectSettings::CustomMap &r_settings);
	const UgnStarterTemplates::Entry *starter = nullptr;
};

struct Action {
	const char *name;
	Key key;
	Key alternate;
};

// A module's node, made by name so a build without that module still saves a scene.
Entity *make_from_module(const char *p_class, const String &p_name) {
	Entity *node = Object::cast_to<Entity>(ClassRegistry::instantiate(p_class));
	if (node == nullptr) {
		ERR_PRINT(vformat("The class %s is not in this build.", p_class));
		node = memnew(Entity);
	}
	node->set_name(p_name);
	return node;
}

Ref<StandardMaterial3D> matte(const Color &p_albedo) {
	Ref<StandardMaterial3D> material;
	material.instantiate();
	material->set_albedo(p_albedo);
	material->set_roughness(0.9f);
	return material;
}

// A box that blocks the body: a static body with a mesh and a matching shape.
StaticBody3D *add_block(Entity3D *p_root, const String &p_name, const Vector3 &p_size, const Vector3 &p_position) {
	StaticBody3D *block = memnew(StaticBody3D);
	block->set_name(p_name);
	p_root->add_child(block);
	block->set_position(p_position);

	Ref<BoxMesh> mesh;
	mesh.instantiate();
	mesh->set_size(p_size);
	MeshInstance3D *look = memnew(MeshInstance3D);
	look->set_name("Mesh");
	look->set_mesh(mesh);
	look->set_material_override(matte(Color(0.55f, 0.58f, 0.62f)));
	block->add_child(look);

	Ref<BoxShape3D> shape;
	shape.instantiate();
	shape->set_size(p_size);
	CollisionShape3D *hull = memnew(CollisionShape3D);
	hull->set_name("Shape");
	hull->set_shape(shape);
	block->add_child(hull);
	return block;
}

void add_daylight(Entity3D *p_root) {
	Ref<ProceduralSkyMaterial> material;
	material.instantiate();
	Ref<Sky> sky;
	sky.instantiate();
	sky->set_material(material);
	Ref<Environment> environment;
	environment.instantiate();
	environment->set_background(Environment::BG_SKY);
	environment->set_sky(sky);
	environment->set_ambient_source(Environment::AMBIENT_SOURCE_SKY);

	WorldEnvironment *world = memnew(WorldEnvironment);
	world->set_name("Sky");
	world->set_environment(environment);
	p_root->add_child(world);

	DirectionalLight3D *sun = memnew(DirectionalLight3D);
	sun->set_name("Sun");
	sun->set_shadow(true);
	p_root->add_child(sun);
	sun->set_rotation_degrees(Vector3(-50, -30, 0));
}

Entity *build_empty_3d() {
	Entity3D *root = memnew(Entity3D);
	root->set_name("Main");
	Camera3D *camera = memnew(Camera3D);
	camera->set_name("Camera");
	root->add_child(camera);
	camera->set_position(Vector3(0, 1.5f, 5));
	return root;
}

Entity *build_empty_2d() {
	Entity2D *root = memnew(Entity2D);
	root->set_name("Main");
	Camera2D *camera = memnew(Camera2D);
	camera->set_name("Camera");
	root->add_child(camera);
	return root;
}

// The sky, a ground, two steps and a wall, so a body has something to walk on.
void add_level(Entity3D *p_root) {
	add_daylight(p_root);
	add_block(p_root, "Ground", Vector3(60, 1, 60), Vector3(0, -0.5f, 0));
	add_block(p_root, "Step low", Vector3(4, 0.5f, 4), Vector3(6, 0.25f, -4));
	add_block(p_root, "Step high", Vector3(4, 1.0f, 4), Vector3(10, 0.5f, -4));
	add_block(p_root, "Wall", Vector3(12, 3, 1), Vector3(-6, 1.5f, -10));
}

CharacterBody3D *add_player(Entity3D *p_root) {
	CharacterBody3D *player = memnew(CharacterBody3D);
	player->set_name("Player");
	p_root->add_child(player);
	player->set_position(Vector3(0, 1, 0));

	Ref<CapsuleShape3D> shape;
	shape.instantiate();
	CollisionShape3D *hull = memnew(CollisionShape3D);
	hull->set_name("Shape");
	hull->set_shape(shape);
	player->add_child(hull);
	return player;
}

// The sampler reads the keys and the mouse and hands them to the controller.
Entity *add_controller(CharacterBody3D *p_player, const char *p_class) {
	Entity *controller = make_from_module(p_class, "Controller");
	p_player->add_child(controller);
	Entity *sampler = make_from_module("DeviceSampler", "Input");
	sampler->set("controller", EntityPath("../Controller"));
	p_player->add_child(sampler);
	return controller;
}

Entity *build_third_person() {
	Entity3D *root = memnew(Entity3D);
	root->set_name("Main");
	add_level(root);
	CharacterBody3D *player = add_player(root);

	Ref<CapsuleMesh> capsule;
	capsule.instantiate();
	MeshInstance3D *look = memnew(MeshInstance3D);
	look->set_name("Mesh");
	look->set_mesh(capsule);
	look->set_material_override(matte(Color(0.9f, 0.5f, 0.2f)));
	player->add_child(look);

	Entity *boom = make_from_module("CameraBoom3D", "Boom");
	player->add_child(boom);
	Camera3D *eye = memnew(Camera3D);
	eye->set_name("Camera");
	boom->add_child(eye);

	add_controller(player, "ThirdPersonController3D")->set("boom", EntityPath("../Boom"));
	return root;
}

// No body mesh: the camera sits inside the capsule at eye height.
Entity *build_first_person() {
	Entity3D *root = memnew(Entity3D);
	root->set_name("Main");
	add_level(root);
	CharacterBody3D *player = add_player(root);

	Camera3D *eye = memnew(Camera3D);
	eye->set_name("Camera");
	player->add_child(eye);

	add_controller(player, "FirstPersonController3D")->set("camera", EntityPath("../Camera"));
	return root;
}

Entity *build_interface_app() {
	Control *root = memnew(Control);
	root->set_name("Main");
	root->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);

	CenterContainer *center = memnew(CenterContainer);
	center->set_name("Center");
	root->add_child(center);
	center->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);

	VBoxContainer *column = memnew(VBoxContainer);
	column->set_name("Column");
	column->set_custom_minimum_size(Size2(320, 0));
	center->add_child(column);

	Label *title = memnew(Label);
	title->set_name("Title");
	title->set_text("Hello, UGN Engine");
	title->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	column->add_child(title);

	LineEdit *field = memnew(LineEdit);
	field->set_name("Name");
	field->set_placeholder("Your name");
	column->add_child(field);

	Button *go = memnew(Button);
	go->set_name("Continue");
	go->set_text("Continue");
	column->add_child(go);
	return root;
}

void add_movement_actions(ProjectSettings::CustomMap &r_settings) {
	static const Action actions[] = {
		{ "move_forward", Key::W, Key::UP },
		{ "move_back", Key::S, Key::DOWN },
		{ "move_left", Key::A, Key::LEFT },
		{ "move_right", Key::D, Key::RIGHT },
		{ "jump", Key::SPACE, Key::NONE },
		{ "sprint", Key::SHIFT, Key::NONE },
		{ "crouch", Key::C, Key::NONE },
	};
	for (const Action &action : actions) {
		Array events;
		for (const Key key : { action.key, action.alternate }) {
			if (key == Key::NONE) {
				continue;
			}
			Ref<InputEventKey> event;
			event.instantiate();
			event->set_physical_keycode(key);
			events.push_back(event);
		}
		Dictionary binding;
		binding["deadzone"] = 0.2f;
		binding["events"] = events;
		r_settings[String("input/") + action.name] = binding;
	}
}

Error apply_starter(const UgnStarterTemplates::Entry &p_starter, const String &p_dir, ProjectSettings::CustomMap &r_settings) {
	Ref<ConfigFile> config;
	config.instantiate();
	Error err = config->parse(String::utf8(reinterpret_cast<const char *>(p_starter.project), p_starter.project_size));
	ERR_FAIL_COND_V_MSG(err != OK, err, "The embedded starter project settings could not be read.");

	Ref<DirAccess> directory = DirAccess::open(p_dir, &err);
	ERR_FAIL_COND_V_MSG(directory.is_null(), err, vformat("Cannot open the new project folder: %s", p_dir));
	// ProjectForm saves project.orblit after this succeeds. Protect it as well
	// as every copied resource, including files other than the main scene.
	// Windows link checks require an absolute path, unlike file_exists.
	const String destination = directory->get_current_dir();
	ERR_FAIL_COND_V_MSG(directory->file_exists("project.orblit") || directory->dir_exists("project.orblit") || directory->is_link(destination.path_join("project.orblit")), ERR_ALREADY_EXISTS, "The destination already contains project.orblit.");
	for (int i = 0; i < p_starter.file_count; i++) {
		const String name = p_starter.files[i].name;
		// Nested assets must never traverse an existing directory link. This is
		// checked for the entire inventory before creating any file or folder.
		const PackedStringArray parts = name.split("/");
		String parent;
		for (int part = 0; part + 1 < parts.size(); part++) {
			parent = parent.path_join(parts[part]);
			ERR_FAIL_COND_V_MSG(directory->file_exists(parent) || directory->is_link(destination.path_join(parent)), ERR_ALREADY_EXISTS, vformat("The starter project cannot use an existing file or linked directory: %s", parent));
		}
		ERR_FAIL_COND_V_MSG(directory->file_exists(name) || directory->dir_exists(name) || directory->is_link(destination.path_join(name)), ERR_ALREADY_EXISTS, vformat("The starter project would replace an existing file: %s", name));
	}

	Vector<String> created_files;
	Vector<String> created_directories;
	for (int i = 0; i < p_starter.file_count; i++) {
		const UgnStarterTemplates::File &resource = p_starter.files[i];
		const String path = p_dir.path_join(resource.name);
		String parent = p_dir;
		const PackedStringArray parts = String(resource.name).split("/");
		for (int part = 0; part + 1 < parts.size(); part++) {
			parent = parent.path_join(parts[part]);
			if (!DirAccess::dir_exists_absolute(parent)) {
				err = DirAccess::make_dir_absolute(parent);
				if (err != OK) {
					break;
				}
				created_directories.push_back(parent);
			}
		}
		Ref<FileAccess> file;
		if (err == OK) {
			file = FileAccess::open(path, FileAccess::WRITE, &err);
		}
		if (file.is_valid()) {
			created_files.push_back(path);
			const bool stored = file->store_buffer(resource.data, resource.size);
			file->flush();
			err = file->get_error();
			if (!stored && err == OK) {
				err = ERR_FILE_CANT_WRITE;
			}
			file.unref();
			// Some backends cannot report a buffered flush failure. Confirm
			// the closed file has the complete payload before accepting it.
			if (err == OK) {
				Ref<FileAccess> written = FileAccess::open(path, FileAccess::READ, &err);
				if (written.is_valid() && written->get_length() != uint64_t(resource.size)) {
					err = ERR_FILE_CANT_WRITE;
				}
			}
		}
		if (err != OK) {
			// Remove only files this attempt created. Leave unrelated contents
			// and the project folder intact so the user can correct permissions.
			for (const String &created : created_files) {
				const Error cleanup_error = DirAccess::remove_absolute(created);
				if (cleanup_error != OK) {
					ERR_PRINT(vformat("Could not remove an incomplete starter file: %s", created));
				}
			}
			for (int dir = created_directories.size() - 1; dir >= 0; dir--) {
				const Error cleanup_error = DirAccess::remove_absolute(created_directories[dir]);
				if (cleanup_error != OK) {
					ERR_PRINT(vformat("Could not remove an incomplete starter directory: %s", created_directories[dir]));
				}
			}
			ERR_FAIL_V_MSG(err, vformat("Could not write starter project file: %s", path));
		}
	}

	// The wizard owns the project name and renderer. Copy other starter
	// defaults only when the caller has not already chosen a value.
	for (const String &section : config->get_sections()) {
		if (section.is_empty()) {
			continue;
		}
		for (const String &key : config->get_section_keys(section)) {
			const String setting = section + "/" + key;
			if (!setting.begins_with("rendering/renderer/") && !r_settings.has(setting)) {
				r_settings[setting] = config->get_value(section, key);
			}
		}
	}
	return OK;
}

const Recipe *get_recipes(int &r_count) {
	static const Recipe recipes[] = {
		{ { "empty_3d", TTRC("Empty 3D"), TTRC("An Entity3D root and a camera."), "3D", ProjectTemplates::TONE_ACCENT }, build_empty_3d, nullptr },
		{ { "empty_2d", TTRC("Empty 2D"), TTRC("An Entity2D root and a camera."), "2D", ProjectTemplates::TONE_INFO }, build_empty_2d, nullptr },
		{ { "third_person", TTRC("Third person"), TTRC("A character, a camera and a small level."), "BoneMapHumanBody", ProjectTemplates::TONE_SUCCESS }, build_third_person, add_movement_actions },
		{ { "first_person", TTRC("First person"), TTRC("Walk and look around a small level."), "GuiVisibilityVisible", ProjectTemplates::TONE_INFO }, build_first_person, add_movement_actions },
		{ { "interface_app", TTRC("Interface app"), TTRC("Menus and forms, no game."), "CanvasLayer", ProjectTemplates::TONE_SUCCESS }, build_interface_app, nullptr },
		{ { ProjectTemplates::SAMPLE_ID, TTRC("Lantern Cove"), TTRC("A harbour at dusk to look around."), "Camera", ProjectTemplates::TONE_WARNING }, LanternCove::build, nullptr },
		{ { ProjectTemplates::COSMIC_COLLECTOR_ID, TTRC("Cosmic Collector — Simple 2D"), TTRC("Simple 2D learning project: movement, collectibles, scoring, and restart."), "2D", ProjectTemplates::TONE_INFO }, nullptr, nullptr, &UgnStarterTemplates::cosmic_collector },
		{ { ProjectTemplates::ORBITAL_COURSE_ID, TTRC("Orbital Course — Simple 3D"), TTRC("Simple 3D learning project: camera, movement, jumping, and beacons."), "3D", ProjectTemplates::TONE_ACCENT }, nullptr, nullptr, &UgnStarterTemplates::orbital_course },
		{ { ProjectTemplates::NEON_DISTRICT_ID, TTRC("Neon District — Advanced 2D (Preview)"), TTRC("Editable neon-city 2D showcase with playable objectives; art in progress."), "2D", ProjectTemplates::TONE_INFO }, nullptr, nullptr, &UgnStarterTemplates::neon_district },
		{ { ProjectTemplates::AFTERLIGHT_DISTRICT_ID, TTRC("Afterlight District — Advanced 3D (Preview)"), TTRC("Editable city-block 3D showcase with playable objectives; art in progress."), "3D", ProjectTemplates::TONE_ACCENT }, nullptr, nullptr, &UgnStarterTemplates::afterlight_district },
		{ { ProjectTemplates::EXPLORE_CITY_ID, TTRC("Explore City — Free Roam (High-End 3D)"), TTRC("Editable native city with walking, driving, cycling, flight and an interactive map. Visual acceptance pending."), "3D", ProjectTemplates::TONE_ACCENT }, nullptr, nullptr, &UgnStarterTemplates::explore_city },
	};
	r_count = sizeof(recipes) / sizeof(recipes[0]);
	return recipes;
}

void adopt(Entity *p_root, Entity *p_node) {
	for (int i = 0; i < p_node->get_child_count(); i++) {
		Entity *child = p_node->get_child(i);
		child->set_owner(p_root);
		adopt(p_root, child);
	}
}

} //namespace

int ProjectTemplates::get_count() {
	int count = 0;
	get_recipes(count);
	return count;
}

const ProjectTemplates::Entry &ProjectTemplates::get_entry(int p_index) {
	int count = 0;
	const Recipe *recipes = get_recipes(count);
	ERR_FAIL_INDEX_V(p_index, count, recipes[0].entry);
	return recipes[p_index].entry;
}

int ProjectTemplates::find_index(const String &p_id) {
	int count = 0;
	const Recipe *recipes = get_recipes(count);
	for (int i = 0; i < count; i++) {
		if (p_id == recipes[i].entry.id) {
			return i;
		}
	}
	return -1;
}

Error ProjectTemplates::apply(const String &p_id, const String &p_dir, ProjectSettings::CustomMap &r_settings) {
	const int index = find_index(p_id);
	ERR_FAIL_COND_V_MSG(index < 0, ERR_DOES_NOT_EXIST, vformat("No project template has the id \"%s\".", p_id));
	int count = 0;
	const Recipe &recipe = get_recipes(count)[index];
	if (recipe.starter != nullptr) {
		return apply_starter(*recipe.starter, p_dir, r_settings);
	}

	Entity *scene = recipe.build();
	adopt(scene, scene);
	Ref<Prefab> prefab;
	prefab.instantiate();
	Error err = prefab->pack(scene);
	memdelete(scene);
	ERR_FAIL_COND_V(err != OK, err);

	err = ResourceSaver::save(prefab, p_dir.path_join("main.oscn"));
	ERR_FAIL_COND_V(err != OK, err);

	r_settings["application/run/main_scene"] = "res://main.oscn";
	if (recipe.add_settings != nullptr) {
		recipe.add_settings(r_settings);
	}
	return OK;
}

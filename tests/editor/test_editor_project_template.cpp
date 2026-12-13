/**************************************************************************/
/*  test_editor_project_template.cpp                                      */

#include "tests/test_macros.h"

TEST_FORCE_LINK(test_editor_project_template)

#ifdef TOOLS_ENABLED

#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/object/class_registry.h"
#include "core/os/os.h"
#include "editor/project_manager/project_template.h"
#include "scene/resources/prefab.h"
#include "scene/spatial/entity_spatial.h"
#include "scene/stage/entity.h"
#include "tests/test_utils.h"

namespace TestEditorProjectTemplate {

static int count_class(const Entity *p_node, const StringName &p_class) {
	int total = p_node->is_class(p_class) ? 1 : 0;
	for (int i = 0; i < p_node->get_child_count(); i++) {
		total += count_class(p_node->get_child(i), p_class);
	}
	return total;
}

// A scene written by a template, loaded back from its folder.
struct ResourcePathScope {
	String old_resource_path = TestProjectSettingsInternalsAccessor::resource_path();

	explicit ResourcePathScope(const String &p_path) {
		TestProjectSettingsInternalsAccessor::resource_path() = p_path;
	}

	~ResourcePathScope() {
		TestProjectSettingsInternalsAccessor::resource_path() = old_resource_path;
	}
};

struct Written {
	String dir;
	ResourcePathScope resource_path_scope;
	ProjectSettings::CustomMap settings;
	Entity *scene = nullptr;

	explicit Written(const String &p_id) :
			dir(TestUtils::get_temp_path("project_template_" + p_id)),
			resource_path_scope(dir) {
		REQUIRE(DirAccess::make_dir_recursive_absolute(dir) == OK);
		REQUIRE(ProjectTemplates::apply(p_id, dir, settings) == OK);
		Ref<Prefab> prefab = ResourceLoader::load(dir.path_join("main.oscn"), "", ResourceFormatLoader::CACHE_MODE_IGNORE_DEEP);
		REQUIRE(prefab.is_valid());
		scene = prefab->instantiate(Prefab::GEN_EDIT_STATE_DISABLED);
		REQUIRE(scene != nullptr);
	}

	~Written() {
		memdelete(scene);
		Ref<DirAccess> folder = DirAccess::open(dir);
		if (folder.is_valid()) {
			folder->erase_contents_recursive();
			DirAccess::remove_absolute(dir);
		}
	}
};

TEST_CASE("[Editor][ProjectTemplate] The picker lists each template once, with a title and a blurb") {
	CHECK(ProjectTemplates::get_count() >= 5);
	for (int i = 0; i < ProjectTemplates::get_count(); i++) {
		const ProjectTemplates::Entry &entry = ProjectTemplates::get_entry(i);
		CHECK(String(entry.title).length() > 0);
		CHECK(String(entry.blurb).length() > 0);
		CHECK(ProjectTemplates::find_index(entry.id) == i);
	}
	CHECK(ProjectTemplates::find_index("nothing") == -1);
}

TEST_CASE("[Editor][ProjectTemplate] Every template saves a scene that loads, and names it the main scene") {
	for (int i = 0; i < ProjectTemplates::get_count(); i++) {
		const String id = ProjectTemplates::get_entry(i).id;
		if (id == ProjectTemplates::EXPLORE_CITY_ID) {
			// OBJ meshes and SVG textures require EditorFileSystem import first.
			// The New Project tests check the copied native scene/resource text;
			// the preview smoke check imports before loading the city in a renderer.
			MESSAGE("Explore City scene loading is checked after importing its bundled meshes and textures.");
			continue;
		}
		if ((id == ProjectTemplates::COSMIC_COLLECTOR_ID || id == ProjectTemplates::ORBITAL_COURSE_ID || id == ProjectTemplates::NEON_DISTRICT_ID || id == ProjectTemplates::AFTERLIGHT_DISTRICT_ID) && !ClassRegistry::can_instantiate("GraphScript")) {
			MESSAGE("Loading the complete starter games requires the graph script module.");
			continue;
		}
		Written written(id);
		CHECK(written.scene->get_child_count() > 0);
		CHECK(String(written.settings["application/run/main_scene"]) == "res://main.oscn");
	}
}

TEST_CASE("[Editor][ProjectTemplate] Empty 3D and Empty 2D hold a root and a camera") {
	{
		Written flat("empty_2d");
		CHECK(flat.scene->is_class("Entity2D"));
		CHECK(count_class(flat.scene, "Camera2D") == 1);
	}
	{
		Written deep("empty_3d");
		CHECK(deep.scene->is_class("Entity3D"));
		CHECK(count_class(deep.scene, "Camera3D") == 1);
	}
}

TEST_CASE("[Editor][ProjectTemplate] Third person holds a body, a boom, a camera and a controller, and reads the movement actions") {
	Written written("third_person");
	CHECK(count_class(written.scene, "CharacterBody3D") == 1);
	CHECK(count_class(written.scene, "CameraBoom3D") == 1);
	CHECK(count_class(written.scene, "ThirdPersonController3D") == 1);
	CHECK(count_class(written.scene, "DeviceSampler") == 1);
	CHECK(count_class(written.scene, "StaticBody3D") >= 2);

	for (const char *action : { "move_forward", "move_back", "move_left", "move_right", "jump", "sprint", "crouch" }) {
		CHECK(written.settings.has(String("input/") + action));
	}
}

TEST_CASE("[Editor][ProjectTemplate] First person holds a body, a camera on it and a controller aimed at that camera") {
	Written written("first_person");
	CHECK(count_class(written.scene, "CharacterBody3D") == 1);
	CHECK(count_class(written.scene, "FirstPersonController3D") == 1);
	CHECK(count_class(written.scene, "DeviceSampler") == 1);
	CHECK(count_class(written.scene, "Camera3D") == 1);
	CHECK(written.settings.has("input/move_forward"));
}

TEST_CASE("[Editor][ProjectTemplate] An unknown id writes nothing") {
	ProjectSettings::CustomMap settings;
	ERR_PRINT_OFF;
	CHECK(ProjectTemplates::apply("nothing", TestUtils::get_temp_path("none"), settings) == ERR_DOES_NOT_EXIST);
	ERR_PRINT_ON;
	CHECK(settings.is_empty());
}

TEST_CASE("[Editor][ExploreCity][ImportedProject] City edits survive native scene save and reopen") {
	const String project = OS::get_singleton()->get_environment("UGN_CITY_IMPORTED_PROJECT");
	if (project.is_empty()) {
		MESSAGE("Requires UGN_CITY_IMPORTED_PROJECT pointing to an imported disposable city project; not exercised in this run.");
		return;
	}
	ResourcePathScope scope(project);
	const String output = project.path_join("native_save_review.oscn");
	REQUIRE_FALSE(FileAccess::exists(output));
	Ref<Prefab> source = ResourceLoader::load("res://main.oscn", "", ResourceFormatLoader::CACHE_MODE_IGNORE_DEEP);
	REQUIRE(source.is_valid());
	Entity *root = source->instantiate(Prefab::GEN_EDIT_STATE_DISABLED);
	REQUIRE(root != nullptr);
	Entity3D *player = Object::cast_to<Entity3D>(root->get_entity_or_null(EntityPath("Player")));
	REQUIRE(player != nullptr);
	const Vector3 edited(3, 0.1f, -21);
	player->set_position(edited);
	Ref<Prefab> saved;
	saved.instantiate();
	REQUIRE(saved->pack(root) == OK);
	memdelete(root);
	REQUIRE(ResourceSaver::save(saved, output) == OK);
	saved.unref();
	source.unref();
	Ref<Prefab> reopened = ResourceLoader::load(output, "", ResourceFormatLoader::CACHE_MODE_IGNORE_DEEP);
	REQUIRE(reopened.is_valid());
	root = reopened->instantiate(Prefab::GEN_EDIT_STATE_DISABLED);
	REQUIRE(root != nullptr);
	player = Object::cast_to<Entity3D>(root->get_entity_or_null(EntityPath("Player")));
	REQUIRE(player != nullptr);
	CHECK(player->get_position().is_equal_approx(edited));
	CHECK(root->get_entity_or_null(EntityPath("City")) != nullptr);
	CHECK(root->get_entity_or_null(EntityPath("HUD/Map")) != nullptr);
	memdelete(root);
	CHECK(DirAccess::remove_absolute(output) == OK);
}

} // namespace TestEditorProjectTemplate

#endif // TOOLS_ENABLED

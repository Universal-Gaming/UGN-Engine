/**************************************************************************/
/*  test_editor_new_project.cpp                                           */

#include "tests/test_macros.h"

TEST_FORCE_LINK(test_editor_new_project)

#ifdef TOOLS_ENABLED

#include "core/io/config_file.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/object/class_registry.h"
#include "core/object/script_language.h"
#include "core/os/os.h"
#include "core/string/print_string.h"
#include "editor/editor_string_names.h"
#include "editor/project_manager/new_project_page.h"
#include "editor/project_manager/project_form.h"
#include "editor/project_manager/project_stepper.h"
#include "editor/project_manager/project_template.h"
#include "editor/project_manager/project_template_card.h"
#include "editor/settings/editor_settings.h"
#include "editor/themes/editor_palette.h"
#include "editor/themes/editor_scale.h"
#include "editor/themes/editor_theme_manager.h"
#include "scene/resources/prefab.h"
#include "scene/resources/style_box_flat.h"
#include "scene/stage/entity.h"
#include "scene/stage/stage.h"
#include "scene/ui/button.h"
#include "scene/ui/check_button.h"
#include "scene/ui/label.h"
#include "scene/ui/line_edit.h"
#include "scene/ui/margin_container.h"
#include "scene/ui/panel_container.h"
#include "scene/ui/scroll_container.h"
#include "tests/signal_watcher.h"
#include "tests/test_utils.h"

class TestProjectFormAccessor {
public:
	static void show_step(ProjectForm *p_form, int p_step) { p_form->_show_step(p_step); }
	static void set_path_invalid(ProjectForm *p_form, bool p_invalid) { _set(p_form, ProjectForm::INVALID_STATE_FLAG_PATH_INPUT, p_invalid); }
	static void set_renderer_invalid(ProjectForm *p_form, bool p_invalid) { _set(p_form, ProjectForm::INVALID_STATE_FLAG_RENDERER_SELECT, p_invalid); }
	static bool is_template_visible(ProjectForm *p_form) { return p_form->template_container->is_visible(); }
	static bool is_renderer_visible(ProjectForm *p_form) { return p_form->renderer_container->is_visible(); }
	static void choose_template(ProjectForm *p_form, int p_index) { p_form->template_cards[p_index]->get_button()->set_pressed(true); }
	static bool is_summary_visible(ProjectForm *p_form) { return p_form->summary_container->is_visible(); }
	static bool is_path_visible(ProjectForm *p_form) { return p_form->project_path_container->is_visible(); }
	static String summary_value(ProjectForm *p_form, int p_row) { return p_form->summary_values[p_row]->get_text(); }
	static void set_name(ProjectForm *p_form, const String &p_name) { p_form->project_name->set_text(p_name); }
	static void set_path(ProjectForm *p_form, const String &p_path) { p_form->project_path->set_text(p_path); }
	static bool is_message_visible(ProjectForm *p_form) { return p_form->msg->is_visible(); }
	static void validate(ProjectForm *p_form) { p_form->_validate_path(); }
	static void disable_git(ProjectForm *p_form) { p_form->start_git->set_pressed(false); }
	static bool choose_renderer(ProjectForm *p_form, const String &p_method) {
		List<BaseButton *> buttons;
		p_form->renderer_button_group->get_buttons(&buttons);
		for (BaseButton *button : buttons) {
			if (String(button->get_meta(SNAME("rendering_method"))) == p_method) {
				button->set_pressed(true);
				return true;
			}
		}
		return false;
	}

private:
	static void _set(ProjectForm *p_form, ProjectForm::InvalidStateFlag p_flag, bool p_on) {
		if (p_on) {
			p_form->invalid_state_flags.set_flag(p_flag);
		} else {
			p_form->invalid_state_flags.clear_flag(p_flag);
		}
		p_form->emit_signal(SNAME("changed"));
	}
};

class TestNewProjectPageAccessor {
public:
	static Button *left_button(NewProjectPage *p_page) { return p_page->left_button; }
	static Button *next_button(NewProjectPage *p_page) { return p_page->next_button; }
	static Label *heading(NewProjectPage *p_page) { return p_page->heading; }
	static PanelContainer *form_card(NewProjectPage *p_page) { return p_page->form_card; }
	static ProjectStepper *stepper(NewProjectPage *p_page) { return p_page->stepper; }
	static ScrollContainer *scroll(NewProjectPage *p_page) { return p_page->scroll; }
	static MarginContainer *content(NewProjectPage *p_page) { return p_page->content; }
	static MarginContainer *footer_bar(NewProjectPage *p_page) { return p_page->footer_bar; }
	static void press_left(NewProjectPage *p_page) { p_page->_left_pressed(); }
	static void press_next(NewProjectPage *p_page) { p_page->_next_pressed(); }
};

namespace TestEditorNewProject {

static const char *const palette_names[] = { "Ember", "Graphite", "Orchid", "Tide" };

TEST_CASE("[Editor][NewProject] A step is done before the current one, current at it and todo after it") {
	CHECK(ProjectStepper::get_state_of(0, 1) == ProjectStepper::STATE_DONE);
	CHECK(ProjectStepper::get_state_of(1, 1) == ProjectStepper::STATE_CURRENT);
	CHECK(ProjectStepper::get_state_of(2, 1) == ProjectStepper::STATE_TODO);
}

TEST_CASE("[Editor][NewProject] The stepper keeps its current step inside the steps") {
	PackedStringArray names;
	names.push_back("Details");
	names.push_back("Renderer");
	names.push_back("Create");
	ProjectStepper *stepper = memnew(ProjectStepper(names));

	CHECK(stepper->get_current() == 0);
	stepper->set_current(2);
	CHECK(stepper->get_state(1) == ProjectStepper::STATE_DONE);
	CHECK(stepper->get_state(2) == ProjectStepper::STATE_CURRENT);
	stepper->set_current(9);
	CHECK(stepper->get_current() == 2);
	stepper->set_current(-4);
	CHECK(stepper->get_current() == 0);

	memdelete(stepper);
}

// The form stays out of the stage here, because entering it needs the editor's theme.
TEST_CASE("[Editor][NewProject] A new project goes through template, details, renderer and create") {
	ProjectForm *form = memnew(ProjectForm);
	form->set_mode(ProjectForm::MODE_NEW);
	TestProjectFormAccessor::show_step(form, ProjectForm::STEP_TEMPLATE);

	CHECK(form->get_step() == ProjectForm::STEP_TEMPLATE);
	CHECK(TestProjectFormAccessor::is_template_visible(form));
	CHECK_FALSE(TestProjectFormAccessor::is_path_visible(form));

	form->next();
	CHECK(form->get_step() == ProjectForm::STEP_DETAILS);
	CHECK_FALSE(TestProjectFormAccessor::is_template_visible(form));
	CHECK(TestProjectFormAccessor::is_path_visible(form));
	CHECK_FALSE(TestProjectFormAccessor::is_renderer_visible(form));
	CHECK_FALSE(TestProjectFormAccessor::is_summary_visible(form));

	form->next();
	CHECK(form->get_step() == ProjectForm::STEP_RENDERER);
	CHECK(TestProjectFormAccessor::is_renderer_visible(form));
	CHECK_FALSE(TestProjectFormAccessor::is_path_visible(form));

	TestProjectFormAccessor::set_name(form, "Harbour Lights");
	form->next();
	CHECK(form->get_step() == ProjectForm::STEP_CREATE);
	CHECK(TestProjectFormAccessor::is_summary_visible(form));
	CHECK_FALSE(TestProjectFormAccessor::is_renderer_visible(form));
	CHECK(TestProjectFormAccessor::summary_value(form, 1) == "Harbour Lights");

	form->back();
	CHECK(form->get_step() == ProjectForm::STEP_RENDERER);
	form->back();
	form->back();
	CHECK(form->get_step() == ProjectForm::STEP_TEMPLATE);
	form->back();
	CHECK(form->get_step() == ProjectForm::STEP_TEMPLATE);

	memdelete(form);
}

TEST_CASE("[Editor][NewProject] The chosen template is the one the summary and the project use") {
	ProjectForm *form = memnew(ProjectForm);
	form->set_mode(ProjectForm::MODE_NEW);
	CHECK_MESSAGE(form->get_template_id() == ProjectTemplates::get_entry(0).id, "The first card is chosen before anything is clicked.");

	const int last = ProjectTemplates::get_count() - 1;
	TestProjectFormAccessor::choose_template(form, last);
	CHECK(form->get_template_id() == ProjectTemplates::get_entry(last).id);
	CHECK_MESSAGE(String(ProjectTemplates::get_entry(0).id) != form->get_template_id(), "Choosing one card lets go of the other.");

	TestProjectFormAccessor::show_step(form, ProjectForm::STEP_CREATE);
	CHECK(TestProjectFormAccessor::summary_value(form, 0) == String(ProjectTemplates::get_entry(last).title));

	form->prepare();
	CHECK_MESSAGE(form->get_template_id() == ProjectTemplates::get_entry(0).id, "A new page starts on the first card again.");
	CHECK(form->get_step() == ProjectForm::STEP_TEMPLATE);

	memdelete(form);
}

TEST_CASE("[Editor][NewProject] A template can be chosen by its id") {
	ProjectForm *form = memnew(ProjectForm);
	form->set_mode(ProjectForm::MODE_NEW);
	const String first = ProjectTemplates::get_entry(0).id;

	form->choose_template(ProjectTemplates::SAMPLE_ID);
	CHECK(form->get_template_id() == ProjectTemplates::SAMPLE_ID);

	form->choose_template("no_such_template");
	CHECK_MESSAGE(form->get_template_id() == ProjectTemplates::SAMPLE_ID, "An id that names no card leaves the choice as it was.");
	CHECK(form->get_template_id() != first);

	memdelete(form);
}

TEST_CASE("[Editor][NewProject] The page opens on the template it is given") {
	NewProjectPage *page = memnew(NewProjectPage);

	page->open();
	CHECK_MESSAGE(page->get_form()->get_template_id() == ProjectTemplates::get_entry(0).id, "With no id the first card is chosen.");

	page->open(ProjectTemplates::SAMPLE_ID);
	CHECK(page->get_form()->get_template_id() == ProjectTemplates::SAMPLE_ID);
	CHECK(page->get_form()->get_step() == ProjectForm::STEP_TEMPLATE);

	page->open();
	CHECK_MESSAGE(page->get_form()->get_template_id() == ProjectTemplates::get_entry(0).id, "The next visit does not keep the last choice.");

	memdelete(page);
}

TEST_CASE("[Editor][NewProject] A step is held up only by its own checks") {
	ProjectForm *form = memnew(ProjectForm);
	form->set_mode(ProjectForm::MODE_NEW);
	TestProjectFormAccessor::show_step(form, ProjectForm::STEP_TEMPLATE);

	TestProjectFormAccessor::set_path_invalid(form, true);
	TestProjectFormAccessor::set_renderer_invalid(form, true);
	CHECK_MESSAGE(form->is_ready(), "Neither check stops the template step.");
	form->next();
	CHECK(form->get_step() == ProjectForm::STEP_DETAILS);
	CHECK_MESSAGE(!form->is_ready(), "A bad path stops the details step.");
	form->next();
	CHECK(form->get_step() == ProjectForm::STEP_DETAILS);

	TestProjectFormAccessor::set_path_invalid(form, false);
	CHECK_MESSAGE(form->is_ready(), "A bad renderer does not stop the details step.");
	form->next();
	CHECK(form->get_step() == ProjectForm::STEP_RENDERER);
	CHECK_MESSAGE(!form->is_ready(), "A bad renderer stops the renderer step.");
	form->next();
	CHECK(form->get_step() == ProjectForm::STEP_RENDERER);

	form->back();
	CHECK(form->get_step() == ProjectForm::STEP_DETAILS);

	memdelete(form);
}

TEST_CASE("[Editor][NewProject] A project that cannot be written goes back to the page that shows why") {
	// A folder cannot be made below a file, so the last step fails on any machine.
	const String blocker = TestUtils::get_temp_path("new_project_blocker");
	Ref<FileAccess> file = FileAccess::open(blocker, FileAccess::WRITE);
	REQUIRE(file.is_valid());
	file.unref();

	ProjectForm *form = memnew(ProjectForm);
	form->set_mode(ProjectForm::MODE_NEW);
	TestProjectFormAccessor::set_path(form, blocker.path_join("project"));
	TestProjectFormAccessor::show_step(form, ProjectForm::STEP_CREATE);
	CHECK_FALSE(TestProjectFormAccessor::is_message_visible(form));

	form->next();
	CHECK(form->get_step() == ProjectForm::STEP_DETAILS);
	CHECK(TestProjectFormAccessor::is_message_visible(form));
	CHECK_FALSE(form->is_ready());

	memdelete(form);
	DirAccess::remove_file_or_error(blocker);
}

TEST_CASE("[Editor][NewProject] Enter does nothing while a check of the page fails") {
	const String blocker = TestUtils::get_temp_path("new_project_enter");
	Ref<FileAccess> file = FileAccess::open(blocker, FileAccess::WRITE);
	REQUIRE(file.is_valid());
	file.unref();

	ProjectForm *form = memnew(ProjectForm);
	form->set_mode(ProjectForm::MODE_NEW);
	TestProjectFormAccessor::set_path(form, blocker.path_join("project"));
	TestProjectFormAccessor::show_step(form, ProjectForm::STEP_CREATE);
	TestProjectFormAccessor::set_path_invalid(form, true);

	form->next();
	CHECK_MESSAGE(form->get_step() == ProjectForm::STEP_CREATE, "A create that was tried would have failed and gone back.");

	memdelete(form);
	DirAccess::remove_file_or_error(blocker);
}

TEST_CASE("[Editor][NewProject] A folder that already holds a main.oscn is refused") {
	const String dir = TestUtils::get_temp_path("new_project_clash");
	REQUIRE(DirAccess::make_dir_recursive_absolute(dir) == OK);
	const String scene = dir.path_join("main.oscn");
	Ref<FileAccess> file = FileAccess::open(scene, FileAccess::WRITE);
	REQUIRE(file.is_valid());
	file.unref();

	ProjectForm *form = memnew(ProjectForm);
	form->set_mode(ProjectForm::MODE_NEW);
	TestProjectFormAccessor::show_step(form, ProjectForm::STEP_DETAILS);
	TestProjectFormAccessor::set_name(form, "Clash");
	TestProjectFormAccessor::set_path(form, dir);

	TestProjectFormAccessor::validate(form);
	CHECK_FALSE(form->is_ready());

	DirAccess::remove_file_or_error(scene);
	TestProjectFormAccessor::validate(form);
	CHECK(form->is_ready());

	memdelete(form);
	DirAccess::remove_absolute(dir);
}

TEST_CASE("[Editor][NewProject] A project made from a template holds the template's scene") {
	const String folder = TestUtils::get_temp_path("new_project_template");
	DirAccess::make_dir_recursive_absolute(folder);

	ProjectForm *form = memnew(ProjectForm);
	form->set_mode(ProjectForm::MODE_NEW);
	TestProjectFormAccessor::choose_template(form, ProjectTemplates::find_index("third_person"));
	TestProjectFormAccessor::set_name(form, "Harbour Lights");
	TestProjectFormAccessor::set_path(form, folder);
	TestProjectFormAccessor::show_step(form, ProjectForm::STEP_CREATE);

	form->next();
	CHECK(FileAccess::exists(folder.path_join("project.orblit")));
	CHECK(FileAccess::exists(folder.path_join("main.oscn")));

	Ref<ConfigFile> config;
	config.instantiate();
	REQUIRE(config->load(folder.path_join("project.orblit")) == OK);
	CHECK(String(config->get_value("application", "run/main_scene")) == "res://main.oscn");
	CHECK(config->has_section_key("input", "jump"));

	memdelete(form);
	for (const char *file : { "project.orblit", "main.oscn", "icon.svg", ".editorconfig" }) {
		DirAccess::remove_file_or_error(folder.path_join(file));
	}
	DirAccess::remove_absolute(folder);
}

// CI can retain the actual wizard output, then import, play and export it with the
// packaged editor. An existing output directory is never erased or reused.
struct StarterProjectFolder {
	String path;
	String old_resource_path = TestProjectSettingsInternalsAccessor::resource_path();
	bool retain = false;
	ProjectForm *form = nullptr;

	explicit StarterProjectFolder(const String &p_suffix, bool p_allow_retention = false) {
		const String output = OS::get_singleton()->get_environment("UGN_STARTER_TEST_OUTPUT_DIR");
		retain = p_allow_retention && !output.is_empty();
		path = retain ? output.path_join(p_suffix) : TestUtils::get_temp_path("ugn_starter_" + p_suffix);
		REQUIRE(path.is_absolute_path());
		REQUIRE_FALSE(DirAccess::dir_exists_absolute(path));
		REQUIRE(DirAccess::make_dir_recursive_absolute(path) == OK);
		TestProjectSettingsInternalsAccessor::resource_path() = path;
	}

	~StarterProjectFolder() {
		if (form) {
			memdelete(form);
		}
		TestProjectSettingsInternalsAccessor::resource_path() = old_resource_path;
		if (!retain) {
			Ref<DirAccess> dir = DirAccess::open(path);
			if (dir.is_valid()) {
				dir->erase_contents_recursive();
				DirAccess::remove_absolute(path);
			}
		}
	}
};

TEST_CASE("[Editor][NewProject][UGNStarter] Every bundled starter can be chosen from the template cards") {
	ProjectForm *form = memnew(ProjectForm);
	form->set_mode(ProjectForm::MODE_NEW);
	for (const char *id : { ProjectTemplates::COSMIC_COLLECTOR_ID, ProjectTemplates::ORBITAL_COURSE_ID, ProjectTemplates::NEON_DISTRICT_ID, ProjectTemplates::AFTERLIGHT_DISTRICT_ID, ProjectTemplates::EXPLORE_CITY_ID }) {
		const int index = ProjectTemplates::find_index(id);
		REQUIRE(index >= 0);
		form->choose_template(id);
		CHECK(form->get_template_id() == id);
		TestProjectFormAccessor::show_step(form, ProjectForm::STEP_TEMPLATE);
		CHECK(TestProjectFormAccessor::is_template_visible(form));
		TestProjectFormAccessor::show_step(form, ProjectForm::STEP_CREATE);
		CHECK(TestProjectFormAccessor::summary_value(form, 0) == String(ProjectTemplates::get_entry(index).title));
	}
	memdelete(form);
}

static void check_starter_project_creation(const char *p_id, bool p_is_3d) {
	StarterProjectFolder folder(String(p_id).replace("_", "-"), true);
	folder.form = memnew(ProjectForm);
	ProjectForm *form = folder.form;
	form->set_mode(ProjectForm::MODE_NEW);
	form->choose_template(p_id);
	TestProjectFormAccessor::disable_git(form);
	TestProjectFormAccessor::set_name(form, "Staff Training Game");
	TestProjectFormAccessor::set_path(form, folder.path);
	// Choose a renderer different from the sample's Compatibility setting. The
	// mock display does not render; this checks that the user's choice survives.
	REQUIRE(TestProjectFormAccessor::choose_renderer(form, "mobile"));
	for (int step = ProjectForm::STEP_TEMPLATE; step <= ProjectForm::STEP_CREATE; step++) {
		REQUIRE(form->get_step() == step);
		REQUIRE(form->is_ready());
		form->next();
	}

	for (const char *file : { "project.orblit", "main.oscn", "game.ograph", "signal.ograph", "export_presets.cfg", "README.md", "validation.oscn", "validation.ograph", "icon.svg", ".editorconfig" }) {
		REQUIRE_MESSAGE(FileAccess::exists(folder.path.path_join(file)), file);
	}
	if (!p_is_3d) {
		REQUIRE(FileAccess::exists(folder.path.path_join("player.ograph")));
	}
	Ref<ConfigFile> config;
	config.instantiate();
	REQUIRE(config->load(folder.path.path_join("project.orblit")) == OK);
	CHECK(String(config->get_value("application", "config/name")) == "Staff Training Game");
	CHECK(String(config->get_value("application", "run/main_scene")) == "res://main.oscn");
	CHECK(String(config->get_value("rendering", "renderer/rendering_method")) == "mobile");
	if (config->has_section_key("rendering", "renderer/rendering_method.mobile")) {
		CHECK(String(config->get_value("rendering", "renderer/rendering_method.mobile")) == "mobile");
	}
	CHECK(int(config->get_value("display", "window/size/viewport_width")) == 960);
	CHECK(int(config->get_value("display", "window/size/viewport_height")) == 640);
	for (const char *action : { "move_left", "move_right", "move_forward", "move_back", "restart", "quit_game" }) {
		REQUIRE(config->has_section_key("input", action));
		const Dictionary mapping = config->get_value("input", action);
		CHECK_FALSE(Array(mapping["events"]).is_empty());
	}
	if (p_is_3d) {
		for (const char *action : { "jump", "sprint", "crouch", "toggle_capture" }) {
			CHECK(config->has_section_key("input", action));
		}
	}
	REQUIRE(config->load(folder.path.path_join("export_presets.cfg")) == OK);
	CHECK(String(config->get_value("preset.0", "name")) == "Windows Desktop");
	CHECK(String(config->get_value("preset.0", "platform")) == "Windows Desktop");
	CHECK(String(config->get_value("preset.0.options", "binary_format/architecture")) == "x86_64");
	CHECK(bool(config->get_value("preset.0.options", "binary_format/embed_pck")));
	CHECK(String(config->get_value("preset.0.options", "custom_template/debug")).is_empty());
	CHECK(String(config->get_value("preset.0.options", "custom_template/release")).is_empty());

	if (!ClassRegistry::can_instantiate("GraphScript")) {
		MESSAGE("Scene loading requires the graph script module; the wizard's complete file output was checked.");
		return;
	}
	for (const char *file : { "game.ograph", "signal.ograph", "validation.ograph" }) {
		Ref<Script> script = ResourceLoader::load(folder.path.path_join(file), "", ResourceFormatLoader::CACHE_MODE_IGNORE_DEEP);
		REQUIRE_MESSAGE(script.is_valid(), file);
		CHECK(script->is_class("GraphScript"));
	}
	Ref<Prefab> prefab = ResourceLoader::load(folder.path.path_join("main.oscn"), "", ResourceFormatLoader::CACHE_MODE_IGNORE_DEEP);
	REQUIRE(prefab.is_valid());
	Entity *scene = prefab->instantiate(Prefab::GEN_EDIT_STATE_DISABLED);
	REQUIRE(scene != nullptr);
	CHECK(scene->is_class(p_is_3d ? "Entity3D" : "Entity2D"));
	Entity *player = scene->get_entity_or_null(EntityPath("Player"));
	CHECK(player != nullptr);
	if (player) {
		CHECK(player->is_class(p_is_3d ? "CharacterBody3D" : "CharacterBody2D"));
	}
	CHECK(scene->get_entity_or_null(EntityPath("HUD/WinPanel")) != nullptr);
	CHECK(scene->get_entity_or_null(EntityPath(p_is_3d ? "Signal3" : "Signal5")) != nullptr);
	memdelete(scene);
	if (folder.retain) {
		print_line("UGN_WIZARD_PROJECT_CREATED:" + String(p_id).replace("_", "-"));
	}
}

TEST_CASE("[Editor][NewProject][UGNStarter] New Project creates a complete 2D game with the chosen name and renderer") {
	check_starter_project_creation(ProjectTemplates::COSMIC_COLLECTOR_ID, false);
}

TEST_CASE("[Editor][NewProject][UGNStarter] New Project creates a complete 3D game with the chosen name and renderer") {
	check_starter_project_creation(ProjectTemplates::ORBITAL_COURSE_ID, true);
}

TEST_CASE("[Editor][NewProject][UGNStarter] New Project creates the advanced 2D game with a real scene") {
	check_starter_project_creation(ProjectTemplates::NEON_DISTRICT_ID, false);
}

TEST_CASE("[Editor][NewProject][UGNStarter] New Project creates the advanced 3D game with a real scene") {
	check_starter_project_creation(ProjectTemplates::AFTERLIGHT_DISTRICT_ID, true);
}

static void collect_project_files(const String &p_root, const String &p_relative, PackedStringArray &r_files) {
	const String path = p_root.path_join(p_relative);
	for (const String &name : DirAccess::get_files_at(path)) {
		r_files.push_back(p_relative.path_join(name));
	}
	for (const String &name : DirAccess::get_directories_at(path)) {
		collect_project_files(p_root, p_relative.path_join(name), r_files);
	}
}

TEST_CASE("[Editor][NewProject][UGNStarter][ExploreCity] The wizard copies an editable city with the chosen name and renderer") {
	REQUIRE(ClassRegistry::can_instantiate("ExploreCityController3D"));
	REQUIRE(ClassRegistry::can_instantiate("ExploreCityLayout"));
	REQUIRE(ClassRegistry::can_instantiate("ExploreCityMap"));
	StarterProjectFolder folder("explore-city", true);
	folder.form = memnew(ProjectForm);
	ProjectForm *form = folder.form;
	form->set_mode(ProjectForm::MODE_NEW);
	form->choose_template(ProjectTemplates::EXPLORE_CITY_ID);
	REQUIRE(form->get_template_id() == ProjectTemplates::EXPLORE_CITY_ID);
	TestProjectFormAccessor::disable_git(form);
	TestProjectFormAccessor::set_name(form, "Harbour City Studio");
	TestProjectFormAccessor::set_path(form, folder.path);
	REQUIRE(TestProjectFormAccessor::choose_renderer(form, "mobile"));
	for (int step = ProjectForm::STEP_TEMPLATE; step <= ProjectForm::STEP_CREATE; step++) {
		REQUIRE(form->get_step() == step);
		REQUIRE(form->is_ready());
		form->next();
	}

	Ref<ConfigFile> config;
	config.instantiate();
	REQUIRE(config->load(folder.path.path_join("project.orblit")) == OK);
	CHECK(String(config->get_value("application", "config/name")) == "Harbour City Studio");
	CHECK(String(config->get_value("application", "run/main_scene")) == "res://main.oscn");
	CHECK(String(config->get_value("rendering", "renderer/rendering_method")) == "mobile");
	for (const char *action : { "move_forward", "move_back", "move_left", "move_right", "jump", "sprint", "city_map", "city_walk", "city_car", "city_bicycle", "city_fly", "brake", "descend" }) {
		REQUIRE(config->has_section_key("input", action));
		const Dictionary mapping = config->get_value("input", action);
		CHECK_FALSE(Array(mapping["events"]).is_empty());
	}
	REQUIRE(config->load(folder.path.path_join("export_presets.cfg")) == OK);
	CHECK(String(config->get_value("preset.0", "platform")) == "Windows Desktop");

	PackedStringArray files;
	collect_project_files(folder.path, "", files);
	int mesh_count = 0;
	int texture_count = 0;
	int scene_count = 0;
	String native_resources;
	for (const String &file : files) {
		mesh_count += file.ends_with(".obj");
		texture_count += file.ends_with(".svg");
		scene_count += file.ends_with(".oscn");
		if (!file.ends_with(".oscn") && !file.ends_with(".ores")) {
			continue;
		}
		const String source = FileAccess::get_file_as_string(folder.path.path_join(file));
		native_resources += source;
		// Verify references in the copied project, without asking the resource
		// loader to resolve OBJ/SVG files before the editor has imported them.
		int offset = 0;
		while ((offset = source.find("res://", offset)) >= 0) {
			const int end = source.find("\"", offset);
			REQUIRE_MESSAGE(end > offset, file);
			const String referenced = source.substr(offset + 6, end - offset - 6);
			CHECK_MESSAGE(FileAccess::exists(folder.path.path_join(referenced)), file, ": ", referenced);
			offset = end + 1;
		}
	}
	CHECK(mesh_count > 0);
	CHECK(texture_count > 1);
	CHECK(scene_count > 1);
	CHECK(native_resources.contains("ExploreCityController3D"));
	CHECK(native_resources.contains("ExploreCityMap"));
	CHECK(native_resources.contains("ExploreCityLayout"));
	CHECK(FileAccess::exists(folder.path.path_join("README.md")));
	CHECK(FileAccess::exists(folder.path.path_join("tools/generate_city.py")));
	CHECK(FileAccess::exists(folder.path.path_join("tools/generate_starters.py")));
	CHECK(FileAccess::exists(folder.path.path_join("icon.svg")));
	if (folder.retain) {
		print_line("UGN_WIZARD_PROJECT_CREATED:explore-city");
	}
}

TEST_CASE("[Editor][NewProject][UGNStarter][ExploreCity] Nested asset conflicts preserve existing work without partial output") {
	StarterProjectFolder source("explore_city_inventory");
	ProjectSettings::CustomMap source_settings;
	REQUIRE(ProjectTemplates::apply(ProjectTemplates::EXPLORE_CITY_ID, source.path, source_settings) == OK);
	PackedStringArray files;
	collect_project_files(source.path, "", files);
	String nested_asset;
	for (const String &file : files) {
		if (file.contains("/") && file.ends_with(".obj")) {
			nested_asset = file;
			break;
		}
	}
	REQUIRE_FALSE(nested_asset.is_empty());
	for (const String &name : { String("main.oscn"), nested_asset, nested_asset.get_slice("/", 0) }) {
		StarterProjectFolder folder("explore_city_conflict_" + name.replace("/", "_"));
		REQUIRE(DirAccess::make_dir_recursive_absolute(folder.path.path_join(name).get_base_dir()) == OK);
		const String sentinel = "Existing city asset must survive.\n";
		Ref<FileAccess> file = FileAccess::open(folder.path.path_join(name), FileAccess::WRITE);
		REQUIRE(file.is_valid());
		REQUIRE(file->store_string(sentinel));
		file.unref();
		ProjectSettings::CustomMap settings;
		settings["application/config/name"] = "Existing City";
		ERR_PRINT_OFF;
		const Error result = ProjectTemplates::apply(ProjectTemplates::EXPLORE_CITY_ID, folder.path, settings);
		ERR_PRINT_ON;
		CHECK(result != OK);
		CHECK(settings.size() == 1);
		CHECK(String(settings["application/config/name"]) == "Existing City");
		CHECK(FileAccess::get_file_as_string(folder.path.path_join(name)) == sentinel);
		PackedStringArray after;
		collect_project_files(folder.path, "", after);
		CHECK(after.size() == 1);
	}

	StarterProjectFolder target("explore_city_symlink_target");
	StarterProjectFolder linked("explore_city_symlink_parent");
	Ref<DirAccess> directory = DirAccess::open(linked.path);
	REQUIRE(directory.is_valid());
	const String parent = nested_asset.get_slice("/", 0);
	ERR_PRINT_OFF;
	const Error link_result = directory->create_link(target.path, linked.path.path_join(parent));
	ERR_PRINT_ON;
	if (link_result != OK) {
		MESSAGE("Directory symlinks are unavailable on this host; nested file conflict checks passed.");
		return;
	}
	ProjectSettings::CustomMap settings;
	ERR_PRINT_OFF;
	const Error result = ProjectTemplates::apply(ProjectTemplates::EXPLORE_CITY_ID, linked.path, settings);
	ERR_PRINT_ON;
	CHECK(result != OK);
	CHECK(settings.is_empty());
	CHECK(DirAccess::get_files_at(target.path).is_empty());
	CHECK(DirAccess::get_directories_at(target.path).is_empty());
	CHECK(DirAccess::get_files_at(linked.path).is_empty());
	// Remove the link explicitly before either temporary directory is cleaned.
	CHECK(directory->remove(parent) == OK);
}

TEST_CASE("[Editor][NewProject][UGNStarter] A conflicting starter file is preserved and no partial project is written") {
	for (const char *id : { ProjectTemplates::COSMIC_COLLECTOR_ID, ProjectTemplates::ORBITAL_COURSE_ID, ProjectTemplates::NEON_DISTRICT_ID, ProjectTemplates::AFTERLIGHT_DISTRICT_ID }) {
		for (const char *name : { "project.orblit", "main.oscn", "game.ograph", "player.ograph", "signal.ograph", "export_presets.cfg", "README.md", "validation.oscn", "validation.ograph" }) {
			if ((String(id) == ProjectTemplates::ORBITAL_COURSE_ID || String(id) == ProjectTemplates::AFTERLIGHT_DISTRICT_ID) && String(name) == "player.ograph") {
				continue;
			}
			StarterProjectFolder folder(String(id) + "_clash_" + String(name));
			const String sentinel = "Existing staff work must survive.\n";
			Ref<FileAccess> file = FileAccess::open(folder.path.path_join(name), FileAccess::WRITE);
			REQUIRE(file.is_valid());
			REQUIRE(file->store_string(sentinel));
			file.unref();
			ProjectSettings::CustomMap settings;
			settings["application/config/name"] = "Existing Game";
			ERR_PRINT_OFF;
			const Error err = ProjectTemplates::apply(id, folder.path, settings);
			ERR_PRINT_ON;
			CHECK(err != OK);
			CHECK(settings.size() == 1);
			CHECK(String(settings["application/config/name"]) == "Existing Game");
			CHECK(DirAccess::get_files_at(folder.path).size() == 1);
			CHECK(FileAccess::get_file_as_string(folder.path.path_join(name)) == sentinel);
		}
	}
}

TEST_CASE("[Editor][NewProject] The other modes show one page") {
	ProjectForm *form = memnew(ProjectForm);
	form->set_mode(ProjectForm::MODE_RENAME);
	TestProjectFormAccessor::show_step(form, ProjectForm::STEP_CREATE);

	CHECK(form->get_step() == ProjectForm::STEP_DETAILS);
	CHECK_FALSE(TestProjectFormAccessor::is_template_visible(form));
	CHECK_FALSE(TestProjectFormAccessor::is_renderer_visible(form));
	CHECK_FALSE(TestProjectFormAccessor::is_summary_visible(form));
	CHECK(TestProjectFormAccessor::is_path_visible(form));
	CHECK_FALSE(form->get_dialog_title().is_empty());
	CHECK_FALSE(form->get_action_text().is_empty());

	form->set_mode(ProjectForm::MODE_NEW);
	CHECK_MESSAGE(form->get_dialog_title().is_empty(), "A new project has a page with headings, not a dialog title.");

	memdelete(form);
}

TEST_CASE("[Editor][NewProject] The page names each step and what its buttons do") {
	NewProjectPage *page = memnew(NewProjectPage);
	ProjectForm *form = page->get_form();
	form->set_mode(ProjectForm::MODE_NEW);
	TestProjectFormAccessor::show_step(form, ProjectForm::STEP_TEMPLATE);

	CHECK(TestNewProjectPageAccessor::heading(page)->get_text() == "Pick a template");
	CHECK(TestNewProjectPageAccessor::left_button(page)->get_text() == "Cancel");
	CHECK(TestNewProjectPageAccessor::next_button(page)->get_text() == "Next: Details");
	CHECK(TestNewProjectPageAccessor::stepper(page)->get_current() == ProjectForm::STEP_TEMPLATE);
	// The template cards sit straight on the page, not inside another card.
	CHECK(TestNewProjectPageAccessor::form_card(page)->get_theme_type_variation() == "ProjectFormBare");
	CHECK(TestNewProjectPageAccessor::next_button(page)->get_icon_alignment() == HORIZONTAL_ALIGNMENT_RIGHT);

	TestNewProjectPageAccessor::press_next(page);
	CHECK(form->get_step() == ProjectForm::STEP_DETAILS);
	CHECK(TestNewProjectPageAccessor::heading(page)->get_text() == "Name your project");
	CHECK(TestNewProjectPageAccessor::left_button(page)->get_text() == "Back");
	CHECK(TestNewProjectPageAccessor::next_button(page)->get_text() == "Next: Renderer");
	CHECK(TestNewProjectPageAccessor::form_card(page)->get_theme_type_variation() == "ProjectFormCard");
	CHECK(TestNewProjectPageAccessor::stepper(page)->get_current() == ProjectForm::STEP_DETAILS);

	TestNewProjectPageAccessor::press_next(page);
	CHECK(form->get_step() == ProjectForm::STEP_RENDERER);
	CHECK(TestNewProjectPageAccessor::form_card(page)->get_theme_type_variation() == "ProjectFormBare");
	CHECK(TestNewProjectPageAccessor::heading(page)->get_text() == "Pick a renderer");
	CHECK(TestNewProjectPageAccessor::next_button(page)->get_text() == "Next: Create");
	CHECK(TestNewProjectPageAccessor::stepper(page)->get_current() == ProjectForm::STEP_RENDERER);

	TestNewProjectPageAccessor::press_next(page);
	CHECK(TestNewProjectPageAccessor::heading(page)->get_text() == "Check and create");
	CHECK(TestNewProjectPageAccessor::next_button(page)->get_text() == "Create project");
	CHECK(TestNewProjectPageAccessor::form_card(page)->get_theme_type_variation() == "ProjectFormCard");
	// The tick comes before the words on the last step.
	CHECK(TestNewProjectPageAccessor::next_button(page)->get_icon_alignment() == HORIZONTAL_ALIGNMENT_LEFT);
	CHECK(TestNewProjectPageAccessor::stepper(page)->get_current() == ProjectForm::STEP_CREATE);

	TestNewProjectPageAccessor::press_left(page);
	CHECK(form->get_step() == ProjectForm::STEP_RENDERER);
	CHECK(TestNewProjectPageAccessor::stepper(page)->get_current() == ProjectForm::STEP_RENDERER);

	memdelete(page);
}

TEST_CASE("[Editor][NewProject] The page leaves only from its first step") {
	NewProjectPage *page = memnew(NewProjectPage);
	ProjectForm *form = page->get_form();
	form->set_mode(ProjectForm::MODE_NEW);
	TestProjectFormAccessor::show_step(form, ProjectForm::STEP_DETAILS);
	page->show();

	SIGNAL_WATCH(page, "closed");
	TestNewProjectPageAccessor::press_left(page);
	SIGNAL_CHECK_FALSE("closed");
	CHECK(page->is_visible());
	CHECK(form->get_step() == ProjectForm::STEP_TEMPLATE);

	TestNewProjectPageAccessor::press_left(page);
	SIGNAL_CHECK("closed", { {} });
	CHECK_FALSE(page->is_visible());
	SIGNAL_UNWATCH(page, "closed");

	memdelete(page);
}

TEST_CASE("[Editor][NewProject] The footer follows the content and stays in view on a short window") {
	NewProjectPage *page = memnew(NewProjectPage);
	// The sizes of a control are only kept once it is in the stage.
	Stage::get_singleton()->get_root()->add_child(page);
	page->show();
	ScrollContainer *scroll = TestNewProjectPageAccessor::scroll(page);
	MarginContainer *footer = TestNewProjectPageAccessor::footer_bar(page);
	const float footer_height = footer->get_combined_minimum_size().y;

	// A window that is too short for the content gives the footer its place at the bottom.
	page->set_size(Size2(1000, footer_height + 16));
	Stage::get_singleton()->process(0);
	CHECK(scroll->get_size().y == 16);
	CHECK(footer->get_position().y + footer->get_size().y == page->get_size().y);

	// A tall window puts the footer right under the content, as the design draws it.
	page->set_size(Size2(1000, 5000));
	// The text wraps to the new width, which can change the content height, so the page sorts twice.
	Stage::get_singleton()->process(0);
	Stage::get_singleton()->process(0);
	const float content_height = Math::ceil(TestNewProjectPageAccessor::content(page)->get_combined_minimum_size().y);
	CHECK(scroll->get_size().y == content_height);
	CHECK(footer->get_position().y == content_height);

	// The page never asks for more than its footer, so a short window cannot push it past the edge.
	CHECK(page->get_minimum_size().y == footer_height);

	memdelete(page);
}

TEST_CASE("[Editor][NewProject] The next button waits for the checks of its step") {
	NewProjectPage *page = memnew(NewProjectPage);
	ProjectForm *form = page->get_form();
	form->set_mode(ProjectForm::MODE_NEW);
	TestProjectFormAccessor::show_step(form, ProjectForm::STEP_DETAILS);
	CHECK_FALSE(TestNewProjectPageAccessor::next_button(page)->is_disabled());

	TestProjectFormAccessor::set_path_invalid(form, true);
	CHECK(TestNewProjectPageAccessor::next_button(page)->is_disabled());

	TestProjectFormAccessor::set_path_invalid(form, false);
	CHECK_FALSE(TestNewProjectPageAccessor::next_button(page)->is_disabled());

	memdelete(page);
}

TEST_CASE("[Editor][NewProject] The steps are drawn from the palette") {
	EditorThemeManager::initialize();
	const Variant old_preset = EDITOR_GET("interface/theme/color_preset");

	for (const char *name : palette_names) {
		const EditorPalette *palette = EditorPalette::find(name);
		REQUIRE(palette != nullptr);
		EditorSettings::get_singleton()->set_manually("interface/theme/color_preset", name);
		const Ref<EditorTheme> theme = EditorThemeManager::generate_theme();

		const Ref<StyleBoxFlat> lit = theme->get_stylebox("normal", "StepMarkerOn");
		const Ref<StyleBoxFlat> ring = theme->get_stylebox("normal", "StepMarkerOff");
		REQUIRE(lit.is_valid());
		REQUIRE(ring.is_valid());
		CHECK_MESSAGE(lit->get_bg_color() == palette->accent, name);
		CHECK_MESSAGE(ring->get_border_color() == palette->control_edge_lit, name);
		CHECK_MESSAGE(lit->get_corner_radius(CORNER_TOP_LEFT) >= EDSCALE_RND(13), name);
		CHECK_MESSAGE(theme->get_color("font_color", "StepMarkerOn") == palette->window, name);
		// The button sizes itself to its largest box, so every state is the same flush circle.
		CHECK_MESSAGE(theme->get_stylebox("disabled", "StepMarkerOn") == lit, name);
		CHECK_MESSAGE(theme->get_stylebox("disabled", "StepMarkerOff") == ring, name);
		CHECK_MESSAGE(lit->get_content_margin(SIDE_LEFT) == 0, name);
		CHECK_MESSAGE(theme->get_constant("icon_max_width", "StepMarkerOn") == EDSCALE_RND(14), name);

		CHECK_MESSAGE(theme->get_color("font_color", "StepLabelCurrent") == palette->text, name);
		CHECK_MESSAGE(theme->get_color("font_color", "StepLabel") == palette->text_soft, name);

		const Ref<StyleBoxFlat> line = theme->get_stylebox("panel", "StepLine");
		const Ref<StyleBoxFlat> done_line = theme->get_stylebox("panel", "StepLineDone");
		REQUIRE(line.is_valid());
		REQUIRE(done_line.is_valid());
		CHECK_MESSAGE(line->get_bg_color() == palette->control_edge_lit, name);
		CHECK_MESSAGE(done_line->get_bg_color() == palette->accent_tint_edge, name);

		// A chosen renderer has an accent edge with a ring beside it. The others sit on the panel colour.
		const Ref<StyleBoxFlat> chosen = theme->get_stylebox("pressed", "RendererCard");
		const Ref<StyleBoxFlat> idle = theme->get_stylebox("normal", "RendererCard");
		REQUIRE(chosen.is_valid());
		REQUIRE(idle.is_valid());
		CHECK_MESSAGE(chosen->get_bg_color() == palette->panel, name);
		CHECK_MESSAGE(chosen->get_border_color() == palette->accent, name);
		CHECK_MESSAGE(chosen->get_shadow_color() == palette->accent_tint_edge, name);
		CHECK_MESSAGE(chosen->get_shadow_size() == EDSCALE_RND(2), name);
		CHECK_MESSAGE(idle->get_bg_color() == palette->panel, name);
		CHECK_MESSAGE(idle->get_border_color() == palette->line, name);
		CHECK_MESSAGE(idle->get_corner_radius(CORNER_TOP_LEFT) == EDSCALE_RND(14), name);
		CHECK_MESSAGE(theme->get_constant("margin_left", "RendererCardBody") == EDSCALE_RND(20), name);
		CHECK_MESSAGE(theme->get_color("icon_color", "RendererCardBody") == palette->accent.lightened(0.22), name);
		CHECK_MESSAGE(theme->get_color("font_color", "RendererCardTitle") == palette->text, name);
		CHECK_MESSAGE(theme->get_color("font_color", "RendererCardDetail") == palette->text_soft, name);

		// A template card draws its text from the same palette as a renderer card.
		CHECK_MESSAGE(theme->get_color("font_color", "TemplateCardTitle") == palette->text, name);
		CHECK_MESSAGE(theme->get_color("font_color", "TemplateCardBlurb") == palette->text_soft, name);
		CHECK_MESSAGE(theme->get_constant("margin_left", "TemplateCardText") == EDSCALE_RND(12), name);

		// The details and the summary sit on a card of the same box.
		const Ref<StyleBoxFlat> card = theme->get_stylebox("panel", "ProjectFormCard");
		REQUIRE(card.is_valid());
		CHECK_MESSAGE(card->get_bg_color() == palette->panel, name);
		CHECK_MESSAGE(card->get_border_color() == palette->line, name);
		CHECK_MESSAGE(card->get_content_margin(SIDE_LEFT) == EDSCALE_RND(22), name);
		// The first field label brings its own space above, so the card pads less at the top.
		CHECK_MESSAGE(card->get_content_margin(SIDE_TOP) == EDSCALE_RND(16), name);
		CHECK_MESSAGE(card->get_content_margin(SIDE_BOTTOM) == EDSCALE_RND(22), name);

		// A hint and a switch sit flush in the card, so they line up with the fields.
		CHECK_MESSAGE(theme->get_color("font_color", "ProjectFormMessage") == palette->text_dim, name);
		const Ref<StyleBoxFlat> switch_box = theme->get_stylebox("normal", "ProjectFormSwitch");
		REQUIRE(switch_box.is_valid());
		CHECK_MESSAGE(switch_box->get_content_margin(SIDE_LEFT) == 0, name);
		CHECK_MESSAGE(theme->get_stylebox("hover_pressed_mirrored", "ProjectFormSwitch") == switch_box, name);
		CHECK_MESSAGE(theme->get_stylebox("panel", "SummaryRule").is_valid(), name);
		CHECK_MESSAGE(theme->get_font("font", "ProjectSummaryPath") == theme->get_font("source", EditorStringName(EditorFonts)), name);

		CHECK_MESSAGE(theme->get_color("font_color", "ProjectSummaryKey") == palette->text_dim, name);
		CHECK_MESSAGE(theme->get_color("font_color", "ProjectSummaryValue") == palette->text, name);
		CHECK_MESSAGE(theme->get_color("font_color", "FieldLabel") == palette->text_soft, name);
	}

	EditorSettings::get_singleton()->set_manually("interface/theme/color_preset", old_preset);
	EditorThemeManager::finalize();
}

TEST_CASE("[Editor][Launcher] The page headings follow the Start and Projects boards") {
	EditorThemeManager::initialize();
	const Ref<EditorTheme> theme = EditorThemeManager::generate_theme();

	CHECK(theme->get_font_size("font_size", "LauncherArtHeading") == EDSCALE_RND(38));
	CHECK(theme->get_font_size("font_size", "LauncherPageHeading") == EDSCALE_RND(26));
	CHECK_MESSAGE(theme->get_constant("line_spacing", "LauncherArtHeading") < 0, "A wrapped headline is set tight.");

	for (const char *label : { "LauncherPageHeading", "LauncherArtHeading", "LauncherArtLead", "LauncherCardTitle", "LauncherCardLine" }) {
		const Ref<StyleBox> box = theme->get_stylebox("normal", label);
		REQUIRE_MESSAGE(box.is_valid(), label);
		CHECK_MESSAGE(box->get_minimum_size() == Size2(), label);
	}

	for (const char *wordmark : { "LauncherWordmark", "LauncherArtWordmark" }) {
		CHECK_MESSAGE(theme->get_constant("align_to_largest_stylebox", wordmark) == 0, "The name sits on the margin, with no padding from the disabled box.");
	}

	EditorThemeManager::finalize();
}

TEST_CASE("[Editor][NewProject] The renderer and template icons exist") {
	EditorThemeManager::initialize();
	const Ref<EditorTheme> theme = EditorThemeManager::generate_theme();

	for (const char *icon : { "RendererForward", "RendererMobile", "RendererCompatibility", "Check" }) {
		const Ref<Texture2D> texture = theme->get_icon(icon, EditorStringName(EditorIcons));
		CHECK_MESSAGE(texture.is_valid(), icon);
	}
	for (int i = 0; i < ProjectTemplates::get_count(); i++) {
		const char *icon = ProjectTemplates::get_entry(i).icon;
		CHECK_MESSAGE(theme->get_icon(icon, EditorStringName(EditorIcons)).is_valid(), icon);
	}

	EditorThemeManager::finalize();
}

} // namespace TestEditorNewProject

#endif // TOOLS_ENABLED

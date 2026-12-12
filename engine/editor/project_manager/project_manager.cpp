/**************************************************************************/
/*  project_manager.cpp                                                   */

#include "project_manager.h"

#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "core/input/input.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/object/callable_mp.h"
#include "core/os/keyboard.h"
#include "core/os/os.h"
#include "core/version.h"
#include "editor/doc/editor_help.h"
#include "editor/editor_string_names.h"
#include "editor/inspector/editor_inspector.h"
#include "editor/project_manager/launcher_art.h"
#include "editor/project_manager/new_project_page.h"
#include "editor/project_manager/project_clone.h"
#include "editor/project_manager/project_dialog.h"
#include "editor/project_manager/project_form.h"
#include "editor/project_manager/project_list.h"
#include "editor/project_manager/project_tag.h"
#include "editor/project_manager/project_template.h"
#include "editor/project_manager/quick_settings_dialog.h"
#include "editor/settings/editor_settings.h"
#include "editor/themes/editor_scale.h"
#include "editor/themes/editor_theme_manager.h"
#include "editor/widgets/editor_about.h"
#include "editor/widgets/editor_file_dialog.h"
#include "editor/widgets/editor_icon_manager.h"
#include "editor/widgets/editor_title_bar.h"
#include "editor/widgets/editor_version_button.h"
#include "scene/stage/stage.h"
#include "scene/stage/window.h"
#include "scene/theme/theme_db.h"
#include "scene/ui/check_box.h"
#include "scene/ui/flow_container.h"
#include "scene/ui/line_edit.h"
#include "scene/ui/margin_container.h"
#include "scene/ui/menu_bar.h"
#include "scene/ui/menu_button.h"
#include "scene/ui/option_button.h"
#include "scene/ui/panel_container.h"
#include "scene/ui/separator.h"
#include "scene/ui/texture_rect.h"
#include "startup/main.h"
#include "systems/display/display_system.h"
#include "systems/navigation_spatial/navigation_system_spatial.h"

#ifdef ENGINE_UPDATE_CHECK_ENABLED
#include "editor/project_manager/engine_update_label.h"
#endif

#ifndef PHYSICS_PLANAR_DISABLED
#include "systems/physics_planar/physics_system_planar.h"
#endif // PHYSICS_PLANAR_DISABLED

#ifndef PHYSICS_SPATIAL_DISABLED
#include "systems/physics_spatial/physics_system_spatial.h"
#endif // PHYSICS_SPATIAL_DISABLED

ProjectManager *ProjectManager::singleton = nullptr;

static Button *_make_button(const String &p_text, const StringName &p_variation, const Callable &p_pressed) {
	Button *button = memnew(Button);
	button->set_text(p_text);
	button->set_theme_type_variation(p_variation);
	button->connect(SceneStringName(pressed), p_pressed);
	return button;
}

static Label *_make_label(const String &p_text, const StringName &p_variation) {
	Label *label = memnew(Label);
	label->set_text(p_text);
	label->set_theme_type_variation(p_variation);
	label->set_autowrap_mode(TextSystem::AUTOWRAP_WORD_SMART);
	return label;
}

// Notifications.

void ProjectManager::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_STAGE: {
			Engine::get_singleton()->set_editor_hint(false);

			Window *main_window = get_window();
			if (main_window) {
				// Handle macOS fullscreen and extend-to-title changes.
				main_window->connect("titlebar_changed", callable_mp(this, &ProjectManager::_titlebar_resized));
			}

			// Theme has already been created in the constructor, so we can skip that step.
			_update_theme(true);
		} break;

		case NOTIFICATION_START: {
			DisplaySystem::get_singleton()->screen_set_keep_on(EDITOR_GET("interface/editor/display/keep_screen_on"));
			const int default_sorting = (int)EDITOR_GET("project_manager/sorting_order");
			filter_option->select(default_sorting);
			project_list->set_order_option(default_sorting, false);

			_update_list_placeholder();
			_titlebar_resized();
			_update_compact_mode();

#ifndef ANDROID_ENABLED
			if (project_list->get_project_count() > 0) {
				// Deferred, otherwise the focus outline is always drawn.
				callable_mp((Control *)search_box, &Control::grab_focus).call_deferred(true);
			}
#endif
		} break;

		case NOTIFICATION_TRANSLATION_CHANGED: {
			// TRANSLATORS: This refers to the application where users manage their Orblit projects.
			Stage::get_singleton()->get_root()->set_title(ORBLIT_VERSION_NAME + String(" - ") + TTR("Project Manager", "Application"));

			_titlebar_resized();

			EditorHelpBit::clear_cache();
		} break;

		case NOTIFICATION_VISIBILITY_CHANGED: {
			set_shortcut_input_enabled(is_visible_in_stage());
		} break;

		case NOTIFICATION_WM_CLOSE_REQUEST: {
			_dim_window();
		} break;

		case NOTIFICATION_WM_ABOUT: {
			_show_about();
		} break;

		case EditorSettings::NOTIFICATION_EDITOR_SETTINGS_CHANGED: {
			if (EditorThemeManager::is_generated_theme_outdated()) {
				_update_theme();
			}
			_update_list_placeholder();
		} break;
		case NOTIFICATION_RESIZED: {
			_update_compact_mode();
		} break;
	}
}

// Utility data.

Ref<Texture2D> ProjectManager::_file_dialog_get_icon(const String &p_path) {
	if (p_path.has_extension("orblit")) {
		return singleton->icon_type_cache["OrblitMonochrome"];
	}

	return singleton->icon_type_cache["Object"];
}

Ref<Texture2D> ProjectManager::_file_dialog_get_thumbnail(const String &p_path) {
	if (p_path.has_extension("orblit")) {
		return singleton->icon_type_cache["OrblitFile"];
	}

	return Ref<Texture2D>();
}

void ProjectManager::_build_icon_type_cache(Ref<Theme> p_theme) {
	if (p_theme.is_null()) {
		return;
	}
	List<StringName> tl;
	p_theme->get_icon_list(EditorStringName(EditorIcons), &tl);
	for (const StringName &name : tl) {
		icon_type_cache[name] = p_theme->get_icon(name, EditorStringName(EditorIcons));
	}
}

// Main layout.

void ProjectManager::_update_compact_mode() {
	art->set_visible(get_size().width >= ART_MIN_WINDOW_WIDTH * EDSCALE);
}

void ProjectManager::_update_size_limits() {
	const Size2 default_minimum_size = Size2(720, 450) * EDSCALE;
	const Size2 display_size = DisplaySystem::get_singleton()->screen_get_usable_rect(DisplaySystemEnums::SCREEN_OF_MAIN_WINDOW).size;
	const real_t smallest_display_dimension = display_size.width < display_size.height ? display_size.width : display_size.height;
	const Size2 minimum_size = default_minimum_size.minf(smallest_display_dimension);

	// Define a minimum window size to prevent UI elements from overlapping or being cut off.
	Window *w = Object::cast_to<Window>(Stage::get_singleton()->get_root());
	if (w) {
		// Calling Window methods this early doesn't sync properties with DS.
		w->set_min_size(minimum_size);
		DisplaySystem::get_singleton()->window_set_min_size(minimum_size);
	}
}

void ProjectManager::_update_theme(bool p_skip_creation) {
	if (!p_skip_creation) {
		theme = EditorThemeManager::generate_theme(theme);
		DisplaySystem::set_early_window_clear_color_override(true, theme->get_color("background", EditorStringName(Editor)));
	}

	Vector<Ref<Theme>> editor_themes;
	editor_themes.push_back(theme);
	editor_themes.push_back(ThemeDB::get_singleton()->get_default_theme());

	ThemeContext *node_tc = ThemeDB::get_singleton()->get_theme_context(this);
	if (node_tc) {
		node_tc->set_themes(editor_themes);
	} else {
		ThemeDB::get_singleton()->create_theme_context(this, editor_themes);
	}

	Window *owner_window = get_window();
	if (owner_window) {
		ThemeContext *window_tc = ThemeDB::get_singleton()->get_theme_context(owner_window);
		if (window_tc) {
			window_tc->set_themes(editor_themes);
		} else {
			ThemeDB::get_singleton()->create_theme_context(owner_window, editor_themes);
		}
	}

	// Update styles.
	{
		background_panel->add_theme_style_override(SceneStringName(panel), get_theme_stylebox("Background", EditorStringName(EditorStyles)));

		title_bar_logo->set_button_icon(get_editor_theme_icon("OrblitWordmark"));
		loading_label->add_theme_font_override(SceneStringName(font), get_theme_font("bold", EditorStringName(EditorFonts)));
		search_box->set_right_icon(get_editor_theme_icon("Search"));
		new_project_button->set_button_icon(get_editor_theme_icon("Add"));
		open_project_button->set_button_icon(get_editor_theme_icon("Load"));
		clone_project_button->set_button_icon(get_editor_theme_icon("Download"));
		more_button->set_button_icon(get_editor_theme_icon("GuiEllipsis"));
		learn_button->set_button_icon(get_editor_theme_icon("Help"));
		quick_settings_button->set_button_icon(get_editor_theme_icon("Tools"));

		empty_list_icon->set_texture(get_editor_theme_icon("Folder"));
		empty_list_create_project->set_button_icon(get_editor_theme_icon("Add"));
		empty_list_open_sample->set_button_icon(get_editor_theme_icon("Object"));

		create_tag_btn->set_button_icon(get_editor_theme_icon("Add"));
		tag_error->add_theme_color_override(SceneStringName(font_color), get_theme_color("error_color", EditorStringName(Editor)));
		tag_edit_error->add_theme_color_override(SceneStringName(font_color), get_theme_color("error_color", EditorStringName(Editor)));
	}

#ifdef ANDROID_ENABLED
	DisplaySystem::get_singleton()->window_set_color(theme->get_color("background", EditorStringName(Editor)));
#endif
}

Control *ProjectManager::_add_title_clearance(Entity *p_parent) {
	Control *clearance = memnew(Control);
	clearance->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	p_parent->add_child(clearance);
	title_clearances.push_back(clearance);
	return clearance;
}

void ProjectManager::_build_title_bar(bool p_can_expand, Entity *p_parent) {
	title_bar = memnew(EditorTitleBar);
	p_parent->add_child(title_bar);

	if (p_can_expand) {
		// Add spacer to avoid other controls under window minimize/maximize/close buttons (left side).
		left_menu_spacer = memnew(Control);
		left_menu_spacer->set_mouse_filter(Control::MOUSE_FILTER_PASS);
		title_bar->add_child(left_menu_spacer);
	}

	HBoxContainer *left_hbox = memnew(HBoxContainer);
	left_hbox->set_alignment(BoxContainer::ALIGNMENT_BEGIN);
	left_hbox->set_h_size_flags(Control::SIZE_FILL);
	left_hbox->set_stretch_ratio(1.0);
	title_bar->add_child(left_hbox);

	bool global_menu = !bool(EDITOR_GET("interface/editor/appearance/use_embedded_menu")) && NativeMenu::get_singleton()->has_feature(NativeMenu::FEATURE_GLOBAL_MENU);
	if (global_menu) {
		MenuBar *main_menu_bar = memnew(MenuBar);
		main_menu_bar->set_start_index(0); // Main menu, add to the start of global menu.
		main_menu_bar->set_prefer_global_menu(true);
		left_hbox->add_child(main_menu_bar);

		if (NativeMenu::get_singleton()->has_system_menu(NativeMenu::WINDOW_MENU_ID)) {
			PopupMenu *window_menu = memnew(PopupMenu);
			window_menu->set_system_menu(NativeMenu::WINDOW_MENU_ID);
			window_menu->set_name(TTRC("Window"));
			main_menu_bar->add_child(window_menu);
		}
		if (NativeMenu::get_singleton()->has_system_menu(NativeMenu::HELP_MENU_ID)) {
			PopupMenu *help_menu = memnew(PopupMenu);
			help_menu->set_system_menu(NativeMenu::HELP_MENU_ID);
			help_menu->set_name(TTRC("Help"));
			main_menu_bar->add_child(help_menu);
		}
	}
	Control *title_spacer = memnew(Control);
	title_spacer->set_mouse_filter(Control::MOUSE_FILTER_PASS);
	title_spacer->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	title_bar->add_child(title_spacer);

	if (p_can_expand) {
		// Add spacer to avoid other controls under the window minimize/maximize/close buttons (right side).
		right_menu_spacer = memnew(Control);
		right_menu_spacer->set_mouse_filter(Control::MOUSE_FILTER_PASS);
		title_bar->add_child(right_menu_spacer);
	}
}

// The picture runs the full height of the window, with the name at the top and the headline at the bottom.
void ProjectManager::_build_art(Entity *p_parent) {
	art = memnew(LauncherArt);
	art->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	art->set_stretch_ratio(ART_SHARE);
	p_parent->add_child(art);

	MarginContainer *overlay = memnew(MarginContainer);
	overlay->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	overlay->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	for (const char *side : { "margin_left", "margin_right", "margin_bottom" }) {
		overlay->add_theme_constant_override(side, COLUMN_MARGIN * EDSCALE);
	}
	art->add_child(overlay);

	VBoxContainer *column = memnew(VBoxContainer);
	column->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	column->add_theme_constant_override("separation", 14 * EDSCALE);
	overlay->add_child(column);

	_add_title_clearance(column);

	title_bar_logo = _make_button("", "LauncherArtWordmark", callable_mp(this, &ProjectManager::_show_about));
	title_bar_logo->set_accessibility_name("UGN Engine");
	title_bar_logo->set_tooltip_text(TTR("About UGN Engine"));
	title_bar_logo->set_h_size_flags(Control::SIZE_SHRINK_BEGIN);
	column->add_child(title_bar_logo);

	Control *fill = memnew(Control);
	fill->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	fill->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	column->add_child(fill);

	column->add_child(_make_label(TTRC("Build worlds that move."), "LauncherArtHeading"));
	column->add_child(_make_label(TTRC("Water, voxels, networking and a visual scripter in one editor."), "LauncherArtLead"));
	// Original UGN artwork. The upstream artwork attribution is retained in LICENSE.launcher_art.txt.
	column->add_child(_make_label(TTRC("Universal Gaming Network · UGN Studios"), "LauncherArtCredit"));
}

void ProjectManager::_build_start_column(Entity *p_parent) {
	MarginContainer *margin = memnew(MarginContainer);
	margin->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	margin->set_stretch_ratio(START_SHARE);
	for (const char *side : { "margin_left", "margin_right", "margin_bottom" }) {
		margin->add_theme_constant_override(side, COLUMN_MARGIN * EDSCALE);
	}
	p_parent->add_child(margin);

	VBoxContainer *column = memnew(VBoxContainer);
	column->add_theme_constant_override("separation", 14 * EDSCALE);
	margin->add_child(column);

	_add_title_clearance(column);
	_build_header(column);
	_build_filter_row(column);
	_build_project_list(column);
	_build_footer(column);
}

void ProjectManager::_build_header(Entity *p_parent) {
	HBoxContainer *row = memnew(HBoxContainer);
	p_parent->add_child(row);

	page_heading = memnew(Label);
	page_heading->set_theme_type_variation("LauncherPageHeading");
	row->add_child(page_heading);

	loading_label = memnew(Label(TTRC("Loading, please wait...")));
	loading_label->set_accessibility_live(AccessibilitySystemEnums::AccessibilityLiveMode::LIVE_ASSERTIVE);
	loading_label->hide();
	row->add_child(loading_label);

	Control *fill = memnew(Control);
	fill->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	row->add_child(fill);

	new_project_button = _make_button(TTRC("New project"), "LauncherAccentButton", callable_mp(this, &ProjectManager::_new_project).bind(String()));
	new_project_button->set_shortcut(ED_SHORTCUT("project_manager/new_project", TTRC("New Project"), KeyModifierMask::CMD_OR_CTRL | Key::N));
	row->add_child(new_project_button);

	open_project_button = _make_button(TTRC("Open"), "LauncherOutlineButton", callable_mp(this, &ProjectManager::_import_project));
	open_project_button->set_tooltip_text(TTRC("Open a folder that already holds a project."));
	open_project_button->set_shortcut(ED_SHORTCUT("project_manager/import_project", TTRC("Import Project"), KeyModifierMask::CMD_OR_CTRL | Key::I));
	row->add_child(open_project_button);

	clone_project_button = _make_button(TTRC("Clone"), "LauncherOutlineButton", callable_mp(this, &ProjectManager::_clone_project));
	clone_project_button->set_tooltip_text(TTRC("Copy a project from a Git address."));
	row->add_child(clone_project_button);
}

void ProjectManager::_build_filter_row(Entity *p_parent) {
	filter_row = memnew(HBoxContainer);
	p_parent->add_child(filter_row);

	search_box = memnew(LineEdit);
	search_box->set_placeholder(TTRC("Find a project by name or folder"));
	search_box->set_accessibility_name(TTRC("Filter Projects"));
	search_box->set_tooltip_text(TTRC("This field filters projects by name and last path component.\nTo filter projects by name and full path, the query must contain at least one `/` character."));
	search_box->set_clear_button_enabled(true);
	search_box->connect(SceneStringName(text_changed), callable_mp(this, &ProjectManager::_on_search_term_changed));
	search_box->connect(SceneStringName(text_submitted), callable_mp(this, &ProjectManager::_on_search_term_submitted));
	search_box->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	filter_row->add_child(search_box);

	filter_option = memnew(OptionButton);
	filter_option->set_clip_text(true);
	filter_option->set_fit_to_longest_item(false);
	filter_option->set_custom_minimum_size(Size2(140, 0) * EDSCALE);
	filter_option->set_accessibility_name(TTRC("Sort projects"));
	filter_option->set_tooltip_text(TTRC("Sort projects"));
	filter_option->connect(SceneStringName(item_selected), callable_mp(this, &ProjectManager::_on_order_option_changed));
	filter_row->add_child(filter_option);

	filter_option->add_item(TTRC("Last Edited"));
	filter_option->add_item(TTRC("Name"));
	filter_option->add_item(TTRC("Path"));
	filter_option->add_item(TTRC("Tags"));

	more_button = memnew(MenuButton);
	more_button->set_theme_type_variation("LauncherOutlineButton");
	more_button->set_accessibility_name(TTRC("More"));
	more_button->set_tooltip_text(TTRC("More"));
	filter_row->add_child(more_button);

	PopupMenu *popup = more_button->get_popup();
	popup->add_shortcut(ED_SHORTCUT("project_manager/scan_projects", TTRC("Scan for projects"), KeyModifierMask::CMD_OR_CTRL | Key::S), MORE_SCAN);
	popup->add_item(TTRC("Remove missing projects"), MORE_REMOVE_MISSING);
	popup->add_separator();
	popup->add_item(TTRC("About UGN Engine"), MORE_ABOUT);
	popup->connect(SceneStringName(id_pressed), callable_mp(this, &ProjectManager::_on_more_selected));
	popup->connect("about_to_popup", callable_mp(this, &ProjectManager::_update_more_menu));
}

void ProjectManager::_build_project_list(Entity *p_parent) {
	project_list = memnew(ProjectList);
	project_list->set_horizontal_scroll_mode(ScrollContainer::SCROLL_MODE_DISABLED);
	project_list->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	p_parent->add_child(project_list);
	project_list->connect(ProjectList::SIGNAL_LIST_CHANGED, callable_mp(this, &ProjectManager::_update_list_placeholder));
	project_list->connect(ProjectList::SIGNAL_PROJECT_ASK_OPEN, callable_mp(this, &ProjectManager::_open_selected_projects_check_recovery_mode));
	project_list->connect(ProjectList::SIGNAL_MENU_OPTION_SELECTED, callable_mp(this, &ProjectManager::_project_list_menu_option));

	_build_empty_state(p_parent);
}

// What a first-time user sees: a tile, two lines and the two ways to begin.
void ProjectManager::_build_empty_state(Entity *p_parent) {
	empty_list_placeholder = memnew(VBoxContainer);
	empty_list_placeholder->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	empty_list_placeholder->set_alignment(BoxContainer::ALIGNMENT_CENTER);
	empty_list_placeholder->add_theme_constant_override("separation", 6 * EDSCALE);
	empty_list_placeholder->hide();
	p_parent->add_child(empty_list_placeholder);

	PanelContainer *tile = memnew(PanelContainer);
	tile->set_theme_type_variation("LauncherEmptyTile");
	tile->set_custom_minimum_size(Size2(56, 56) * EDSCALE);
	tile->set_h_size_flags(Control::SIZE_SHRINK_CENTER);
	empty_list_placeholder->add_child(tile);

	empty_list_icon = memnew(TextureRect);
	empty_list_icon->set_stretch_mode(TextureRect::STRETCH_KEEP_CENTERED);
	tile->add_child(empty_list_icon);

	Control *after_tile = memnew(Control);
	after_tile->set_custom_minimum_size(Size2(0, 10) * EDSCALE);
	empty_list_placeholder->add_child(after_tile);

	Label *title = _make_label(TTRC("No projects yet"), "LauncherCardTitle");
	title->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	empty_list_placeholder->add_child(title);

	Label *lead = _make_label(TTRC("Start from a template or open a folder. Your projects will list here."), "LauncherCardLine");
	lead->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	lead->set_custom_minimum_size(Size2(320, 0) * EDSCALE);
	lead->set_h_size_flags(Control::SIZE_SHRINK_CENTER);
	empty_list_placeholder->add_child(lead);

	Control *before_actions = memnew(Control);
	before_actions->set_custom_minimum_size(Size2(0, 18) * EDSCALE);
	empty_list_placeholder->add_child(before_actions);

	FlowContainer *actions = memnew(FlowContainer);
	actions->set_alignment(FlowContainer::ALIGNMENT_CENTER);
	actions->add_theme_constant_override("h_separation", 10 * EDSCALE);
	actions->add_theme_constant_override("v_separation", 10 * EDSCALE);
	empty_list_placeholder->add_child(actions);

	empty_list_create_project = _make_button(TTRC("Create your first project"), "LauncherAccentButton", callable_mp(this, &ProjectManager::_new_project).bind(String()));
	actions->add_child(empty_list_create_project);

	empty_list_open_sample = _make_button(TTRC("Open the Lantern Cove sample"), "LauncherOutlineButton", callable_mp(this, &ProjectManager::_new_project).bind(String(ProjectTemplates::SAMPLE_ID)));
	actions->add_child(empty_list_open_sample);
}

void ProjectManager::_build_footer(Entity *p_parent) {
	HBoxContainer *footer = memnew(HBoxContainer);
	p_parent->add_child(footer);

	// The short form keeps the long build string from crowding the buttons.
	EditorVersionButton *version_btn = memnew(EditorVersionButton(EditorVersionButton::FORMAT_BASIC));
	footer->add_child(version_btn);

#ifdef ENGINE_UPDATE_CHECK_ENABLED
	EngineUpdateLabel *update_label = memnew(EngineUpdateLabel);
	footer->add_child(update_label);
	update_label->connect("offline_clicked", callable_mp(this, &ProjectManager::_show_quick_settings));
#endif

	Control *fill = memnew(Control);
	fill->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	footer->add_child(fill);

	learn_button = _make_button(TTRC("Learn"), "PageGhostButton", callable_mp(this, &ProjectManager::_open_guide));
	learn_button->set_tooltip_text(TTRC("Opens the guide in your browser."));
	footer->add_child(learn_button);

	quick_settings_button = _make_button(TTRC("Settings"), "PageGhostButton", callable_mp(this, &ProjectManager::_show_quick_settings));
	footer->add_child(quick_settings_button);
}

// The list has no buttons for these, so they are registered here and read in shortcut_input.
void ProjectManager::_register_shortcuts() {
	ED_SHORTCUT("project_manager/edit_project", TTRC("Edit Project"), KeyModifierMask::CMD_OR_CTRL | Key::E);
	ED_SHORTCUT("project_manager/run_project", TTRC("Run Project"), KeyModifierMask::CMD_OR_CTRL | Key::R);
	// The F2 shortcut isn't overridden with Enter on macOS as Enter is already used to edit a project.
	ED_SHORTCUT("project_manager/rename_project", TTRC("Rename Project"), Key::F2);
	ED_SHORTCUT("project_manager/project_tags", TTRC("Manage Tags"), KeyModifierMask::CMD_OR_CTRL | Key::T);
	ED_SHORTCUT("project_manager/remove_project", TTRC("Remove Project"), Key::KEY_DELETE);
}

void ProjectManager::_open_guide() {
	OS::get_singleton()->shell_open(ORBLIT_VERSION_DOCS_URL "/");
}

void ProjectManager::_show_about() {
	if (!about_dialog) {
		about_dialog = memnew(EditorAbout);
		add_child(about_dialog);
	}
	about_dialog->popup_centered(Size2(780, 500) * EDSCALE);
}

void ProjectManager::_project_list_menu_option(int p_option) {
	switch (p_option) {
		case ProjectList::MENU_EDIT:
			_open_selected_projects();
			break;

		case ProjectList::MENU_EDIT_VERBOSE:
			open_in_verbose_mode = true;
			_open_selected_projects_check_warnings();
			break;

		case ProjectList::MENU_EDIT_RECOVERY:
			_open_recovery_mode_ask(true);
			break;

		case ProjectList::MENU_RUN:
			_run_project_confirm();
			break;

		case ProjectList::MENU_SHOW_IN_FILE_MANAGER:
			_show_project_in_file_manager();
			break;

		case ProjectList::MENU_COPY_PATH: {
			const Vector<ProjectList::Item> &selected_list = project_list->get_selected_projects();
			if (selected_list.is_empty()) {
				return;
			}
			DisplaySystem::get_singleton()->clipboard_set(selected_list[0].path);
		} break;

		case ProjectList::MENU_RENAME:
			_rename_project();
			break;

		case ProjectList::MENU_MANAGE_TAGS:
			_manage_project_tags();
			break;

		case ProjectList::MENU_DUPLICATE:
			_duplicate_project();
			break;

		case ProjectList::MENU_REMOVE:
			_erase_project();
			break;
	}
}

void ProjectManager::_show_error(const String &p_message, const Size2 &p_min_size) {
	error_dialog->set_text(p_message);
	error_dialog->popup_centered(p_min_size);
}

void ProjectManager::_dim_window() {
	// This method must be called before calling `get_stage()->quit()`.
	// Otherwise, its effect won't be visible

	// Dim the project manager window while it's quitting to make it clearer that it's busy.
	// No transition is applied, as the effect needs to be visible immediately
	float c = 0.5f;
	Color dim_color = Color(c, c, c);
	set_modulate(dim_color);
}

// Quick settings.

void ProjectManager::_show_quick_settings() {
	if (!EditorPropertyNameProcessor::get_singleton()) {
		EditorPropertyNameProcessor *epnp = memnew(EditorPropertyNameProcessor);
		add_child(epnp);

		EditorIconManager *icon_manager = memnew(EditorIconManager);
		add_child(icon_manager);

		EditorHelp::generate_doc();
	}
	quick_settings_dialog->popup_centered(Size2(640, 200) * EDSCALE);
}

void ProjectManager::_restart_confirmed() {
	List<String> args = OS::get_singleton()->get_cmdline_args();
	Error err = OS::get_singleton()->create_instance(args);
	ERR_FAIL_COND(err);

	_dim_window();
	get_stage()->quit();
}

// Project list.

void ProjectManager::_update_list_placeholder() {
	const bool has_projects = project_list->get_project_count() > 0;
	page_heading->set_text(has_projects ? TTRC("Projects") : TTRC("Get started"));
	filter_row->set_visible(has_projects);
	project_list->set_visible(has_projects);
	empty_list_placeholder->set_visible(!has_projects);
}

void ProjectManager::_update_more_menu() {
	PopupMenu *popup = more_button->get_popup();
	popup->set_item_disabled(popup->get_item_index(MORE_REMOVE_MISSING), !project_list->is_any_project_missing());
}

void ProjectManager::_on_more_selected(int p_id) {
	switch (p_id) {
		case MORE_SCAN:
			_scan_projects();
			break;

		case MORE_REMOVE_MISSING:
			_erase_missing_projects();
			break;

		case MORE_ABOUT:
			_show_about();
			break;
	}
}

void ProjectManager::_scan_projects() {
	scan_dir->popup_file_dialog();
}

void ProjectManager::_run_project() {
	const HashSet<String> &selected_list = project_list->get_selected_project_keys();

	if (selected_list.size() < 1) {
		return;
	}

	if (selected_list.size() > 1) {
		multi_run_ask->set_text(vformat(TTR("Are you sure to run %d projects at once?"), selected_list.size()));
		multi_run_ask->popup_centered();
	} else {
		_run_project_confirm();
	}
}

void ProjectManager::_run_project_confirm() {
	Vector<ProjectList::Item> selected_list = project_list->get_selected_projects();

	for (int i = 0; i < selected_list.size(); ++i) {
		const String &selected_main = selected_list[i].main_scene;
		if (selected_main.is_empty()) {
			_show_error(TTRC("Can't run project: Project has no main scene defined.\nPlease edit the project and set the main scene in the Project Settings under the \"Application\" category."));
			continue;
		}

		const String &path = selected_list[i].path;

		// `.substr(6)` on `ProjectSettings::get_singleton()->get_imported_files_path()` strips away the leading "res://".
		if (!DirAccess::exists(path.path_join(ProjectSettings::get_singleton()->get_imported_files_path().substr(6)))) {
			_show_error(TTRC("Can't run project: Assets need to be imported first.\nPlease edit the project to trigger the initial import."));
			continue;
		}

		print_line("Running project: " + path);

		List<String> args;

		for (const String &a : Main::get_forwardable_cli_arguments(Main::CLI_SCOPE_PROJECT)) {
			args.push_back(a);
		}

		args.push_back("--path");
		args.push_back(path);

		Error err = OS::get_singleton()->create_instance(args);
		ERR_FAIL_COND(err);
	}
}

void ProjectManager::_open_selected_projects() {
	// Show loading text to tell the user that the project manager is busy loading.
	// This is especially important for the Web project manager.
	loading_label->show();

	const HashSet<String> &selected_list = project_list->get_selected_project_keys();
	for (const String &path : selected_list) {
		String conf = path.path_join("project.orblit");

		if (!FileAccess::exists(conf)) {
			loading_label->hide();
			_show_error(vformat(TTR("Can't open project at '%s'.\nProject file doesn't exist or is inaccessible."), path));
			return;
		}

		print_line("Editing project: " + path);

		List<String> args;

		for (const String &a : Main::get_forwardable_cli_arguments(Main::CLI_SCOPE_TOOL)) {
			args.push_back(a);
		}

		args.push_back("--path");
		args.push_back(path);

		args.push_back("--editor");

		if (open_in_recovery_mode) {
			args.push_back("--recovery-mode");
		}

		if (open_in_verbose_mode) {
			args.push_back("--verbose");
		}

		if (ask_upgrade_tool->is_pressed()) {
			args.push_back("--run-upgrade-tool");
		}

		Error err = OS::get_singleton()->create_instance(args);
		if (err != OK) {
			loading_label->hide();
			_show_error(vformat(TTR("Can't open project at '%s'.\nFailed to start the editor."), path));
			ERR_PRINT(vformat("Failed to start an editor instance for the project at '%s', error code %d.", path, err));
			return;
		}
	}

	project_list->project_opening_initiated = true;

	_dim_window();
	get_stage()->quit();
}

void ProjectManager::_open_selected_projects_check_warnings() {
	const HashSet<String> &selected_list = project_list->get_selected_project_keys();
	if (selected_list.size() < 1) {
		return;
	}

	const Size2i popup_min_size = Size2i(400.0 * EDSCALE, 0);

	if (selected_list.size() > 1) {
		multi_open_ask->set_text(vformat(TTR("You requested to open %d projects in parallel. Do you confirm?\nNote that usual checks for engine version compatibility will be bypassed."), selected_list.size()));
		multi_open_ask->popup_centered(popup_min_size);
		return;
	}

	ProjectList::Item project = project_list->get_selected_projects()[0];
	if (project.missing) {
		return;
	}

	// Update the project settings or don't open.
	const int config_version = project.version;
	PackedStringArray unsupported_features = project.unsupported_features;

	ask_update_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_LEFT); // Reset in case of previous center align.
	ask_update_backup->set_pressed(false);
	ask_upgrade_tool->set_pressed(false);
	ask_update_backup->hide();
	ask_upgrade_tool->hide();

	ask_update_settings->get_ok_button()->set_text("OK");

	// Check if the config_version property was empty or 0.
	if (config_version == 0) {
		ask_update_label->set_text(vformat(TTR("The selected project \"%s\" does not specify its supported engine version in its configuration file (\"project.orblit\").\n\nProject path: %s\n\nIf you proceed with opening it, it will be converted to UGN Engine's current configuration file format.\n\nWarning: You won't be able to open the project with previous versions of the engine anymore."), project.project_name, project.path));
		ask_update_settings->popup_centered(popup_min_size);
		return;
	}
	// Check if we need to convert project settings from an earlier engine version.
	if (config_version < ProjectSettings::CONFIG_VERSION) {
		ask_update_label->set_text(vformat(TTR("The selected project \"%s\" was generated by an older engine version, and needs to be converted for this version.\n\nProject path: %s\n\nDo you want to convert it?\n\nWarning: You won't be able to open the project with previous versions of the engine anymore."), project.project_name, project.path));
		ask_update_settings->get_ok_button()->set_text(TTRC("Convert project.orblit"));
		ask_update_backup->show();
		ask_update_settings->popup_centered(popup_min_size);
		ask_update_settings->get_cancel_button()->grab_focus(); // To prevent accidents.
		return;
	}
	// Check if the file was generated by a newer, incompatible engine version.
	if (config_version > ProjectSettings::CONFIG_VERSION) {
		_show_error(vformat(TTR("Can't open project \"%s\" at the following path:\n\n%s\n\nThe project settings were created by a newer engine version, whose settings are not compatible with this version."), project.project_name, project.path), popup_min_size);
		return;
	}
	// Check if the project is using features not supported by this build of Orblit.
	if (!unsupported_features.is_empty()) {
		String warning_message = "";
		for (int i = 0; i < unsupported_features.size(); i++) {
			const String &feature = unsupported_features[i];
			if (feature == "Double Precision") {
				ask_update_backup->show();
				warning_message += TTR("Warning: This project uses double precision floats, but this version of\nUGN Engine uses single precision floats. Opening this project may cause data loss.\n\n");
				unsupported_features.remove_at(i);
				i--;
			} else if (ProjectList::project_feature_looks_like_version(feature)) {
				ask_update_backup->show();
				if (project.control->is_older_version()) {
					ask_upgrade_tool->show();
				}
				warning_message += vformat(TTR("Warning: This project was last edited with engine version %s. Opening in UGN Engine will change it to %s.\n\n"), Variant(feature), Variant(ORBLIT_VERSION_BRANCH));
				unsupported_features.remove_at(i);
				i--;
			}
		}
		if (!unsupported_features.is_empty()) {
			String unsupported_features_str = String(", ").join(unsupported_features);
			warning_message += vformat(TTR("Warning: This project uses the following features not supported by this build of UGN Engine:\n\n%s\n\n"), unsupported_features_str);
		}
		warning_message += TTR("Open anyway? Project will be modified.");
		ask_update_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
		ask_update_label->set_text(warning_message);
		ask_update_settings->popup_centered(popup_min_size);
		return;
	}

	// Open if the project is up-to-date.
	_open_selected_projects();
}

void ProjectManager::_open_selected_projects_check_recovery_mode() {
	Vector<ProjectList::Item> selected_projects = project_list->get_selected_projects();

	if (selected_projects.is_empty()) {
		return;
	}

	const ProjectList::Item &project = selected_projects[0];
	if (project.missing) {
		return;
	}

	open_in_verbose_mode = false;
	open_in_recovery_mode = false;
	// Check if the project failed to load during last startup.
	if (project.recovery_mode) {
		_open_recovery_mode_ask(false);
		return;
	}

	_open_selected_projects_check_warnings();
}

void ProjectManager::_open_selected_projects_with_migration() {
	if (ask_update_backup->is_pressed() && project_list->get_selected_projects().size() == 1) {
		ask_update_settings->hide();
		ask_update_backup->set_pressed(false);

		_duplicate_project_with_action(POST_DUPLICATE_ACTION_OPEN);
		return;
	}

	_open_selected_projects();
	ask_upgrade_tool->set_pressed(false);
}

void ProjectManager::_install_project(const String &p_zip_path, const String &p_title) {
	project_dialog->get_form()->set_mode(ProjectForm::MODE_INSTALL);
	project_dialog->get_form()->set_zip_path(p_zip_path);
	project_dialog->get_form()->set_zip_title(p_title);
	project_dialog->show_dialog();
}

void ProjectManager::_import_project() {
	project_dialog->get_form()->set_mode(ProjectForm::MODE_IMPORT);
	project_dialog->ask_for_path_and_show();
}

void ProjectManager::_clone_project() {
	project_clone->show_dialog();
}

void ProjectManager::_on_project_cloned(const String &p_path) {
	if (!FileAccess::exists(p_path.path_join("project.orblit"))) {
		_show_error(vformat(TTR("The folder \"%s\" was copied, but it holds no compatible project.orblit file."), p_path));
		return;
	}
	_on_project_created(p_path, false);
}

void ProjectManager::_new_project(const String &p_template_id) {
	body->hide();
	new_project_holder->show();
	new_project_page->open(p_template_id);
}

void ProjectManager::_new_project_closed() {
	new_project_holder->hide();
	body->show();
}

void ProjectManager::_connect_form(ProjectForm *p_form) {
	p_form->connect("projects_updated", callable_mp(this, &ProjectManager::_on_projects_updated));
	p_form->connect("project_created", callable_mp(this, &ProjectManager::_on_project_created));
	p_form->connect("project_duplicated", callable_mp(this, &ProjectManager::_on_project_duplicated));
}

void ProjectManager::_rename_project() {
	const Vector<ProjectList::Item> &selected_list = project_list->get_selected_projects();

	if (selected_list.is_empty()) {
		return;
	}

	for (const ProjectList::Item &E : selected_list) {
		project_dialog->get_form()->set_project_name(E.project_name);
		project_dialog->get_form()->set_project_path(E.path);
		project_dialog->get_form()->set_mode(ProjectForm::MODE_RENAME);
		project_dialog->show_dialog();
	}
}

void ProjectManager::_duplicate_project() {
	_duplicate_project_with_action(POST_DUPLICATE_ACTION_NONE);
}

void ProjectManager::_duplicate_project_with_action(PostDuplicateAction p_post_action) {
	Vector<ProjectList::Item> selected_projects = project_list->get_selected_projects();
	if (selected_projects.is_empty()) {
		return;
	}

	post_duplicate_action = p_post_action;

	const ProjectList::Item &project = selected_projects[0];

	project_dialog->get_form()->set_mode(ProjectForm::MODE_DUPLICATE);
	project_dialog->get_form()->set_project_name(vformat("%s (%s)", project.project_name, p_post_action == POST_DUPLICATE_ACTION_NONE ? "Copy" : project.project_version));
	project_dialog->get_form()->set_original_project_path(project.path);
	project_dialog->get_form()->set_duplicate_can_edit(p_post_action == POST_DUPLICATE_ACTION_NONE);
	project_dialog->show_dialog(false);
}

void ProjectManager::_show_project_in_file_manager() {
	const Vector<ProjectList::Item> &selected_list = project_list->get_selected_projects();
	if (selected_list.is_empty()) {
		return;
	}

	for (const ProjectList::Item &E : selected_list) {
		OS::get_singleton()->shell_show_in_file_manager(E.path, true);
	}
}

void ProjectManager::_erase_project() {
	const HashSet<String> &selected_list = project_list->get_selected_project_keys();

	if (selected_list.is_empty()) {
		return;
	}

	String confirm_message;
	if (selected_list.size() >= 2) {
		confirm_message = vformat(TTR("Remove %d projects from the list?"), selected_list.size());
	} else {
		confirm_message = TTRC("Remove this project from the list?");
	}

	erase_ask_label->set_text(confirm_message);
	//delete_project_contents->set_pressed(false);
	erase_ask->popup_centered();
}

void ProjectManager::_erase_missing_projects() {
	erase_missing_ask->set_text(TTRC("Remove all missing projects from the list?\nThe project folders' contents won't be modified."));
	erase_missing_ask->popup_centered();
}

void ProjectManager::_erase_project_confirm() {
	project_list->erase_selected_projects(false);
	_update_list_placeholder();
}

void ProjectManager::_erase_missing_projects_confirm() {
	project_list->erase_missing_projects();
	_update_list_placeholder();
}

void ProjectManager::_open_recovery_mode_ask(bool manual) {
	String recovery_mode_details;

	// Only show the initial crash preamble if this popup wasn't manually triggered.
	if (!manual) {
		recovery_mode_details +=
				TTR("It looks like UGN Engine crashed when opening this project the last time. If you're having problems editing this project, you can try to open it in Recovery Mode.") +
				String::utf8("\n\n");
	}

	recovery_mode_details +=
			TTR("Recovery Mode is a special mode that may help to recover projects that crash the engine during initialization. This mode temporarily disables the following features:") +
			String::utf8("\n\n•  ") + TTR("Tool scripts") +
			String::utf8("\n•  ") + TTR("Editor plugins") +
			String::utf8("\n•  ") + TTR("NativeExtension addons") +
			String::utf8("\n•  ") + TTR("Automatic scene restoring") +
			String::utf8("\n\n") + TTR("This mode is intended only for basic editing to troubleshoot such issues, and therefore it will not be possible to run the project during this mode. It is also a good idea to make a backup of your project before proceeding.") +
			String::utf8("\n\n") + TTR("Edit the project in Recovery Mode?");

	open_recovery_mode_ask->set_text(recovery_mode_details);
	open_recovery_mode_ask->popup_centered(Size2(550, 70) * EDSCALE);
}

void ProjectManager::_on_projects_updated() {
	Vector<ProjectList::Item> selected_projects = project_list->get_selected_projects();
	int index = 0;
	for (int i = 0; i < selected_projects.size(); ++i) {
		index = project_list->refresh_project(selected_projects[i].path);
	}
	if (index != -1) {
		project_list->ensure_project_visible(index);
	}

	project_list->update_dock_menu();
}

void ProjectManager::_on_recovery_mode_popup_open_normal() {
	open_recovery_mode_ask->hide();
	open_in_recovery_mode = false;
	_open_selected_projects_check_warnings();
}

void ProjectManager::_on_recovery_mode_popup_open_recovery() {
	open_in_recovery_mode = true;
	_open_selected_projects_check_warnings();
}

void ProjectManager::_on_project_created(const String &dir, bool edit) {
	project_list->add_project(dir, false);
	project_list->save_config();
	search_box->clear();

	int i = project_list->refresh_project(dir);
	project_list->ensure_project_visible(i);
	_update_list_placeholder();

	if (edit) {
		_open_selected_projects_check_warnings();
	}

	project_list->update_dock_menu();
}

void ProjectManager::_on_project_duplicated(const String &p_original_path, const String &p_duplicate_path, bool p_edit) {
	if (post_duplicate_action == POST_DUPLICATE_ACTION_NONE) {
		_on_project_created(p_duplicate_path, p_edit);
	} else {
		project_list->add_project(p_duplicate_path, false);
		project_list->save_config();

		if (post_duplicate_action == POST_DUPLICATE_ACTION_OPEN) {
			_open_selected_projects_with_migration();
		}

		project_list->update_dock_menu();
	}

	post_duplicate_action = POST_DUPLICATE_ACTION_NONE;
}

void ProjectManager::_on_order_option_changed(int p_idx) {
	if (is_inside_stage()) {
		project_list->set_order_option(p_idx, true);
	}
}

void ProjectManager::_on_search_term_changed(const String &p_term) {
	project_list->set_search_term(p_term);
	project_list->sort_projects();

	// Select the first visible project in the list.
	// This makes it possible to open a project without ever touching the mouse,
	// as the search field is automatically focused on startup.
	project_list->select_first_visible_project();
}

void ProjectManager::_on_search_term_submitted(const String &p_text) {
	_open_selected_projects_check_recovery_mode();
}

LineEdit *ProjectManager::get_search_box() {
	return search_box;
}

// Project tag management.

void ProjectManager::_manage_project_tags() {
	for (int i = 0; i < project_tags->get_child_count(); i++) {
		project_tags->get_child(i)->queue_destroy();
	}

	const ProjectList::Item item = project_list->get_selected_projects()[0];
	current_project_tags = item.tags;
	for (const String &tag : current_project_tags) {
		ProjectTag *tag_control = memnew(ProjectTag(tag, true));
		project_tags->add_child(tag_control);
		tag_control->connect_button_to(callable_mp(this, &ProjectManager::_delete_project_tag).bind(tag));
	}

	tag_edit_error->hide();
	tag_manage_dialog->popup_centered(Vector2i(500, 0) * EDSCALE);
}

void ProjectManager::_add_project_tag(const String &p_tag) {
	if (current_project_tags.has(p_tag)) {
		return;
	}
	current_project_tags.append(p_tag);

	ProjectTag *tag_control = memnew(ProjectTag(p_tag, true));
	project_tags->add_child(tag_control);
	tag_control->connect_button_to(callable_mp(this, &ProjectManager::_delete_project_tag).bind(p_tag));
}

void ProjectManager::_delete_project_tag(const String &p_tag) {
	current_project_tags.erase(p_tag);
	for (int i = 0; i < project_tags->get_child_count(); i++) {
		ProjectTag *tag_control = Object::cast_to<ProjectTag>(project_tags->get_child(i));
		if (tag_control && tag_control->get_tag() == p_tag) {
			memdelete(tag_control);
			break;
		}
	}
}

void ProjectManager::_apply_project_tags() {
	PackedStringArray tags;
	for (int i = 0; i < project_tags->get_child_count(); i++) {
		ProjectTag *tag_control = Object::cast_to<ProjectTag>(project_tags->get_child(i));
		if (tag_control) {
			tags.append(tag_control->get_tag());
		}
	}

	const String project_orblit = project_list->get_selected_projects()[0].path.path_join("project.orblit");
	ProjectSettings *cfg = memnew(ProjectSettings(project_orblit));
	if (!cfg->is_project_loaded()) {
		memdelete(cfg);
		tag_edit_error->set_text(vformat(TTR("Couldn't load project at '%s'. It may be missing or corrupted."), project_orblit));
		tag_edit_error->show();
		callable_mp((Window *)tag_manage_dialog, &Window::show).call_deferred(); // Make sure the dialog does not disappear.
		return;
	} else {
		tags.sort();
		cfg->set("application/config/tags", tags);
		Error err = cfg->save_custom(project_orblit);
		memdelete(cfg);

		if (err != OK) {
			tag_edit_error->set_text(vformat(TTR("Couldn't save project at '%s' (error %d)."), project_orblit, err));
			tag_edit_error->show();
			callable_mp((Window *)tag_manage_dialog, &Window::show).call_deferred();
			return;
		}
	}

	_on_projects_updated();
}

void ProjectManager::_set_new_tag_name(const String p_name) {
	create_tag_dialog->get_ok_button()->set_disabled(true);
	if (p_name.strip_edges().is_empty()) {
		tag_error->set_text(TTRC("Tag name can't be empty."));
		return;
	}

	if (p_name[0] == '_' || p_name[p_name.length() - 1] == '_') {
		tag_error->set_text(TTRC("Tag name can't begin or end with underscore."));
		return;
	}

	bool was_underscore = false;
	for (const char32_t &c : p_name.span()) {
		// Treat spaces as underscores, as we convert spaces to underscores automatically in the tag input field.
		if (c == '_' || c == ' ') {
			if (was_underscore) {
				tag_error->set_text(TTRC("Tag name can't contain consecutive underscores or spaces."));
				return;
			}
			was_underscore = true;
		} else {
			was_underscore = false;
		}
	}

	for (const String &c : forbidden_tag_characters) {
		if (p_name.contains(c)) {
			tag_error->set_text(vformat(TTR("These characters are not allowed in tags: %s."), String(" ").join(forbidden_tag_characters)));
			return;
		}
	}

	tag_error->set_text("");
	create_tag_dialog->get_ok_button()->set_disabled(false);
}

void ProjectManager::_create_new_tag() {
	if (!tag_error->get_text().is_empty()) {
		return;
	}
	create_tag_dialog->hide(); // When using text_submitted, need to hide manually.

	// Enforce a valid tag name (no spaces, lowercase only) automatically.
	// The project manager displays underscores as spaces, and capitalization is performed automatically.
	const String new_tag = new_tag_name->get_text().strip_edges().to_lower().replace_char(' ', '_');
	add_new_tag(new_tag);
	_add_project_tag(new_tag);
}

void ProjectManager::add_new_tag(const String &p_tag) {
	if (!tag_set.has(p_tag)) {
		tag_set.insert(p_tag);
		ProjectTag *tag_control = memnew(ProjectTag(p_tag));
		all_tags->add_child(tag_control);
		all_tags->move_child(tag_control, -2);
		tag_control->connect_button_to(callable_mp(this, &ProjectManager::_add_project_tag).bind(p_tag));
	}
}

// Project migration.

// Input and I/O.

bool ProjectManager::_can_act_on_selection(bool p_allow_missing, bool p_single_only) const {
	const Vector<ProjectList::Item> selected = project_list->get_selected_projects();
	if (selected.is_empty() || (p_single_only && selected.size() > 1)) {
		return false;
	}
	for (const ProjectList::Item &item : selected) {
		if (item.missing && !p_allow_missing) {
			return false;
		}
	}
	return true;
}

bool ProjectManager::_handle_selection_shortcut(const Ref<InputEvent> &p_ev) {
	struct SelectionShortcut {
		const char *shortcut;
		void (ProjectManager::*run)();
		bool allow_missing;
		bool single_only;
	};
	static const SelectionShortcut shortcuts[] = {
		{ "project_manager/edit_project", &ProjectManager::_open_selected_projects_check_recovery_mode, false, false },
		{ "project_manager/run_project", &ProjectManager::_run_project, false, false },
		{ "project_manager/rename_project", &ProjectManager::_rename_project, false, false },
		{ "project_manager/project_tags", &ProjectManager::_manage_project_tags, false, true },
		{ "project_manager/remove_project", &ProjectManager::_erase_project, true, false },
	};

	for (const SelectionShortcut &entry : shortcuts) {
		if (ED_IS_SHORTCUT(entry.shortcut, p_ev) && _can_act_on_selection(entry.allow_missing, entry.single_only)) {
			(this->*entry.run)();
			return true;
		}
	}
	return false;
}

void ProjectManager::shortcut_input(const Ref<InputEvent> &p_ev) {
	ERR_FAIL_COND(p_ev.is_null());

	Ref<InputEventKey> k = p_ev;

	if (k.is_valid()) {
		if (!k->is_pressed()) {
			return;
		}

		// Pressing Command + Q quits the Project Manager
		// This is handled by the platform implementation on macOS,
		// so only define the shortcut on other platforms
#ifndef MACOS_ENABLED
		if (k->get_keycode_with_modifiers() == (KeyModifierMask::META | Key::Q)) {
			_dim_window();
			get_stage()->quit();
		}
#endif

		// The New project page covers the list, and an empty list has nothing to act on.
		if (!body->is_visible_in_stage() || project_list->get_project_count() == 0) {
			return;
		}

		if (!k->is_echo() && _handle_selection_shortcut(p_ev)) {
			accept_event();
			return;
		}

		bool keycode_handled = true;

		switch (k->get_keycode()) {
			case Key::HOME: {
				project_list->ensure_project_visible(0);
			} break;
			case Key::END: {
				project_list->ensure_project_visible(project_list->get_project_count() - 1);
			} break;
			case Key::F: {
				if (k->is_command_or_control_pressed()) {
					search_box->grab_focus();
				} else {
					keycode_handled = false;
				}
			} break;
			case Key::A: {
				if (k->is_command_or_control_pressed()) {
					if (k->is_shift_pressed()) {
						project_list->deselect_all_visible_projects();
					} else {
						project_list->select_all_visible_projects();
					}
				}
			} break;
			default: {
				keycode_handled = false;
			} break;
		}

		if (keycode_handled) {
			accept_event();
		}
	}
}

void ProjectManager::_files_dropped(PackedStringArray p_files) {
#ifdef WEB_ENABLED
	if (p_files.size() == 1 && p_files[0].ends_with(".zip")) {
		const String &file = p_files[0];
		Error err = DirAccess::rename_absolute(file, "/tmp/install.zip"); // Cleaned up at shutdown.
		if (err) {
			_show_error(vformat("Error importing the ZIP file: %d", err));
			return;
		}
		_install_project("/tmp/install.zip", file.get_file().get_basename().capitalize());
		return;
	}

	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	PackedStringArray errors;
	PackedStringArray folders;
	const String home = "/home/web_user";
	for (const String &folder : p_files) {
		if (!da->dir_exists(folder)) {
			if (folder.ends_with(".zip")) {
				errors.push_back("Importing multiple ZIP projects is not supported.");
			} else {
				errors.push_back(vformat("Unrecognized file: %s", folder.get_file()));
			}
			continue;
		}
		const String &name = folder.get_file();
		const String base = folder.get_base_dir();
		const String dest = home + "/" + name;
		if (da->dir_exists(dest)) {
			errors.push_back(vformat("Cannot import folder '%s', path already exists.", name));
			continue;
		}
		// Move dropped folder to the home folder destination
		List<String> dirs;
		dirs.push_back(name);
		Error err = OK;
		while (dirs.size()) {
			const String cur = dirs.front()->get();
			dirs.pop_front();
			err = DirAccess::make_dir_absolute(home + "/" + cur);
			if (err != OK) {
				errors.push_back(vformat("Failed to create folder: '%s/%s'", home, cur));
				break;
			}
			for (const String &F : DirAccess::get_files_at(base + "/" + cur)) {
				const String src = base + "/" + cur + "/" + F;
				const String dst = home + "/" + cur + "/" + F;
				err = DirAccess::rename_absolute(src, dst);
				if (err != OK) {
					errors.push_back(vformat("Failed to move file: '%s' to '%s'", src, dst));
					break;
				}
			}
			if (err != OK) {
				break;
			}
			for (const String &D : DirAccess::get_directories_at(base + "/" + cur)) {
				dirs.push_back(cur + "/" + D);
			}
		}
		if (err != OK) {
			// Try removing the import destination.
			Ref<DirAccess> dab = DirAccess::open(dest);
			if (dab.is_valid()) {
				dab->erase_contents_recursive();
				dab.unref();
				DirAccess::remove_absolute(dest);
			}
		} else {
			folders.push_back(dest);
		}
	}

	if (errors.size()) {
		_show_error(String("\n").join(errors));
	}
	project_list->find_projects_multiple(folders);
#else
	// TODO: Support installing multiple ZIPs at the same time?
	if (p_files.size() == 1 && p_files[0].ends_with(".zip")) {
		const String &file = p_files[0];
		_install_project(file, file.get_file().get_basename().capitalize());
		return;
	}

	HashSet<String> folders_set;
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	for (int i = 0; i < p_files.size(); i++) {
		const String &file = p_files[i];
		folders_set.insert(da->dir_exists(file) ? file : file.get_base_dir());
	}
	ERR_FAIL_COND(folders_set.is_empty()); // This can't really happen, we consume every dropped file path above.

	PackedStringArray folders;
	for (const String &E : folders_set) {
		folders.push_back(E);
	}
	project_list->find_projects_multiple(folders);
#endif // WEB_ENABLED
}

void ProjectManager::_titlebar_resized() {
	DisplaySystem::get_singleton()->window_set_window_buttons_offset(Vector2i(title_bar->get_global_position().y + title_bar->get_size().y / 2, title_bar->get_global_position().y + title_bar->get_size().y / 2), DisplaySystemEnums::MAIN_WINDOW_ID);
	const Vector3i &margin = DisplaySystem::get_singleton()->window_get_safe_title_margins(DisplaySystemEnums::MAIN_WINDOW_ID);
	if (left_menu_spacer) {
		int w = (root_container->is_layout_rtl()) ? margin.y : margin.x;
		left_menu_spacer->set_custom_minimum_size(Size2(w, 0));
	}
	if (right_menu_spacer) {
		int w = (root_container->is_layout_rtl()) ? margin.x : margin.y;
		right_menu_spacer->set_custom_minimum_size(Size2(w, 0));
	}
	if (title_bar) {
		title_bar->set_custom_minimum_size(Size2(0, margin.z - title_bar->get_global_position().y));
		const real_t clearance = MAX(title_bar->get_combined_minimum_size().height, MIN_TITLE_CLEARANCE * EDSCALE);
		for (Control *spacer : title_clearances) {
			spacer->set_custom_minimum_size(Size2(0, clearance));
		}
	}
}

// Object methods.

ProjectManager::ProjectManager() {
	singleton = this;

	// Turn off some servers we aren't going to be using in the Project Manager.
	NavigationSystem3D::get_singleton()->set_active(false);
	PhysicsSystem3D::get_singleton()->set_active(false);
	PhysicsSystem2D::get_singleton()->set_active(false);

	// Initialize settings.
	{
		if (!EditorSettings::get_singleton()) {
			EditorSettings::create();
		}
		EditorSettings::get_singleton()->set_optimize_save(false); // Just write settings as they come.

		{
			bool agile_input_event_flushing = EDITOR_GET("input/buffering/agile_event_flushing");
			bool use_accumulated_input = EDITOR_GET("input/buffering/use_accumulated_input");

			Input::get_singleton()->set_agile_input_event_flushing(agile_input_event_flushing);
			Input::get_singleton()->set_use_accumulated_input(use_accumulated_input);
		}

		int display_scale = EDITOR_GET("interface/editor/appearance/display_scale");

		switch (display_scale) {
			case 0:
				// Try applying a suitable display scale automatically.
				EditorScale::set_scale(EditorSettings::get_auto_display_scale());
				break;
			case 1:
				EditorScale::set_scale(0.75);
				break;
			case 2:
				EditorScale::set_scale(1.0);
				break;
			case 3:
				EditorScale::set_scale(1.25);
				break;
			case 4:
				EditorScale::set_scale(1.5);
				break;
			case 5:
				EditorScale::set_scale(1.75);
				break;
			case 6:
				EditorScale::set_scale(2.0);
				break;
			default:
				EditorScale::set_scale(EDITOR_GET("interface/editor/appearance/custom_display_scale"));
				break;
		}
		FileDialog::set_get_icon_callback(callable_mp_static(ProjectManager::_file_dialog_get_icon));
		FileDialog::set_get_thumbnail_callback(callable_mp_static(ProjectManager::_file_dialog_get_thumbnail));

		FileDialog::set_default_show_hidden_files(EDITOR_GET("filesystem/file_dialog/show_hidden_files"));
		FileDialog::set_default_display_mode((FileDialog::DisplayMode)EDITOR_GET("filesystem/file_dialog/display_mode").operator int());

		int swap_cancel_ok = EDITOR_GET("interface/editor/appearance/accept_dialog_cancel_ok_buttons");
		if (swap_cancel_ok != 0) { // 0 is auto, set in register_scene based on DisplaySystem.
			// Swap on means OK first.
			AcceptDialog::set_swap_cancel_ok(swap_cancel_ok == 2);
		}

		OS::get_singleton()->set_low_processor_usage_mode(true);
	}

	Stage::get_singleton()->get_root()->connect("files_dropped", callable_mp(this, &ProjectManager::_files_dropped));

	// Initialize UI.
	{
		int pm_root_dir = EDITOR_GET("interface/editor/localization/ui_layout_direction");
		Control::set_root_layout_direction(pm_root_dir);
		Window::set_root_layout_direction(pm_root_dir);

		EditorThemeManager::initialize();
		theme = EditorThemeManager::generate_theme();
		DisplaySystem::set_early_window_clear_color_override(true, theme->get_color(SNAME("background"), EditorStringName(Editor)));

		set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);

		_build_icon_type_cache(theme);
	}

	// Project manager layout.

	background_panel = memnew(Panel);
	add_child(background_panel);
	background_panel->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);

	// The columns, the New project page and the title bar share one rectangle, so the picture can run up behind the title bar.
	root_container = memnew(MarginContainer);
	add_child(root_container);
	root_container->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);

	_register_shortcuts();

	body = memnew(HBoxContainer);
	body->add_theme_constant_override("separation", 0);
	root_container->add_child(body);
	_build_art(body);
	_build_start_column(body);

	new_project_holder = memnew(VBoxContainer);
	new_project_holder->add_theme_constant_override("separation", 0);
	new_project_holder->hide();
	root_container->add_child(new_project_holder);
	_add_title_clearance(new_project_holder);

	new_project_page = memnew(NewProjectPage);
	_connect_form(new_project_page->get_form());
	new_project_page->connect("closed", callable_mp(this, &ProjectManager::_new_project_closed));
	new_project_page->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	new_project_holder->add_child(new_project_page);

	// The title bar goes last so it stays on top and can still drag the window.
	bool can_expand = bool(EDITOR_GET("interface/editor/appearance/expand_to_title")) && DisplaySystem::get_singleton()->has_feature(DisplaySystemEnums::FEATURE_EXTEND_TO_TITLE);

	VBoxContainer *title_layer = memnew(VBoxContainer);
	title_layer->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	title_layer->add_theme_constant_override("separation", 0);
	root_container->add_child(title_layer);
	_build_title_bar(can_expand, title_layer);

	Control *below_title_bar = memnew(Control);
	below_title_bar->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
	below_title_bar->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	title_layer->add_child(below_title_bar);

	// Dialogs.
	{
		quick_settings_dialog = memnew(QuickSettingsDialog);
		add_child(quick_settings_dialog);
		quick_settings_dialog->connect("restart_required", callable_mp(this, &ProjectManager::_restart_confirmed));

		scan_dir = memnew(EditorFileDialog);
		scan_dir->set_access(EditorFileDialog::ACCESS_FILESYSTEM);
		scan_dir->set_file_mode(EditorFileDialog::FILE_MODE_OPEN_DIR);
		scan_dir->set_title(TTRC("Select a Folder to Scan")); // Must be after mode or it's overridden.
		scan_dir->set_current_dir(EDITOR_GET("filesystem/directories/default_project_path"));
		add_child(scan_dir);
		scan_dir->connect("dir_selected", callable_mp(project_list, &ProjectList::find_projects));

		erase_missing_ask = memnew(ConfirmationDialog);
		erase_missing_ask->set_flag(Window::FLAG_RESIZE_DISABLED, true);
		erase_missing_ask->set_ok_button_text(TTRC("Remove All"));
		erase_missing_ask->get_ok_button()->connect(SceneStringName(pressed), callable_mp(this, &ProjectManager::_erase_missing_projects_confirm));
		add_child(erase_missing_ask);

		erase_ask = memnew(ConfirmationDialog);
		erase_ask->set_ok_button_text(TTRC("Remove"));
		erase_ask->get_ok_button()->connect(SceneStringName(pressed), callable_mp(this, &ProjectManager::_erase_project_confirm));
		add_child(erase_ask);

		VBoxContainer *erase_ask_vb = memnew(VBoxContainer);
		erase_ask->add_child(erase_ask_vb);

		erase_ask_label = memnew(Label);
		erase_ask_label->set_focus_mode(FOCUS_ACCESSIBILITY);
		erase_ask_vb->add_child(erase_ask_label);

		// Comment out for now until we have a better warning system to
		// ensure users delete their project only.
		//delete_project_contents = memnew(CheckBox);
		//delete_project_contents->set_text(TTRC("Also delete project contents (no undo!)"));
		//erase_ask_vb->add_child(delete_project_contents);

		multi_open_ask = memnew(ConfirmationDialog);
		multi_open_ask->set_flag(Window::FLAG_RESIZE_DISABLED, true);
		multi_open_ask->set_ok_button_text(TTRC("Edit"));
		multi_open_ask->get_ok_button()->connect(SceneStringName(pressed), callable_mp(this, &ProjectManager::_open_selected_projects));
		add_child(multi_open_ask);

		multi_run_ask = memnew(ConfirmationDialog);
		multi_run_ask->set_flag(Window::FLAG_RESIZE_DISABLED, true);
		multi_run_ask->set_ok_button_text(TTRC("Run"));
		multi_run_ask->get_ok_button()->connect(SceneStringName(pressed), callable_mp(this, &ProjectManager::_run_project_confirm));
		add_child(multi_run_ask);

		open_recovery_mode_ask = memnew(ConfirmationDialog);
		open_recovery_mode_ask->set_min_size(Size2(550, 70) * EDSCALE);
		open_recovery_mode_ask->set_autowrap(true);
		open_recovery_mode_ask->add_button(TTRC("Edit normally"))->connect(SceneStringName(pressed), callable_mp(this, &ProjectManager::_on_recovery_mode_popup_open_normal));
		open_recovery_mode_ask->set_ok_button_text(TTRC("Edit in Recovery Mode"));
		open_recovery_mode_ask->get_ok_button()->connect(SceneStringName(pressed), callable_mp(this, &ProjectManager::_on_recovery_mode_popup_open_recovery));
		add_child(open_recovery_mode_ask);

		ask_update_settings = memnew(ConfirmationDialog);
		add_child(ask_update_settings);
		ask_update_vb = memnew(VBoxContainer);
		ask_update_settings->add_child(ask_update_vb);
		ask_update_label = memnew(Label);
		ask_update_label->set_focus_mode(FOCUS_ACCESSIBILITY);
		ask_update_label->set_custom_minimum_size(Size2(300 * EDSCALE, 1));
		ask_update_label->set_autowrap_mode(TextSystem::AUTOWRAP_WORD);
		ask_update_label->set_v_size_flags(SIZE_EXPAND_FILL);
		ask_update_vb->add_child(ask_update_label);
		ask_update_backup = memnew(CheckBox);
		ask_update_backup->set_text(TTRC("Back Up Project First"));
		ask_update_backup->set_h_size_flags(SIZE_SHRINK_CENTER);
		ask_update_vb->add_child(ask_update_backup);
		ask_upgrade_tool = memnew(CheckBox);
		ask_upgrade_tool->set_text(TTRC("Upgrade All Project Files"));
		ask_upgrade_tool->set_tooltip_text(TTRC("Automatically runs the upgrade tool. This may take a while to finish. The editor may restart during the process."));
		ask_upgrade_tool->set_h_size_flags(SIZE_SHRINK_CENTER);
		ask_update_vb->add_child(ask_upgrade_tool);
		ask_update_settings->get_ok_button()->connect(SceneStringName(pressed), callable_mp(this, &ProjectManager::_open_selected_projects_with_migration));

		project_dialog = memnew(ProjectDialog);
		_connect_form(project_dialog->get_form());
		add_child(project_dialog);

		project_clone = memnew(ProjectClone);
		project_clone->connect("project_cloned", callable_mp(this, &ProjectManager::_on_project_cloned));
		add_child(project_clone);

		error_dialog = memnew(AcceptDialog);
		error_dialog->set_title(TTRC("Error"));
		add_child(error_dialog);
	}

	// Tag management.
	{
		tag_manage_dialog = memnew(ConfirmationDialog);
		add_child(tag_manage_dialog);
		tag_manage_dialog->set_title(TTRC("Manage Project Tags"));
		tag_manage_dialog->get_ok_button()->connect(SceneStringName(pressed), callable_mp(this, &ProjectManager::_apply_project_tags));

		VBoxContainer *tag_vb = memnew(VBoxContainer);
		tag_manage_dialog->add_child(tag_vb);

		Label *label = memnew(Label(TTRC("Project Tags")));
		tag_vb->add_child(label);
		label->set_theme_type_variation("HeaderMedium");
		label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);

		label = memnew(Label(TTRC("Click tag to remove it from the project.")));
		tag_vb->add_child(label);
		label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);

		project_tags = memnew(HFlowContainer);
		tag_vb->add_child(project_tags);
		project_tags->set_custom_minimum_size(Vector2(0, 100) * EDSCALE);

		tag_vb->add_child(memnew(HSeparator));

		label = memnew(Label(TTRC("All Tags")));
		tag_vb->add_child(label);
		label->set_theme_type_variation("HeaderMedium");
		label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);

		label = memnew(Label(TTRC("Click tag to add it to the project.")));
		tag_vb->add_child(label);
		label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);

		all_tags = memnew(HFlowContainer);
		tag_vb->add_child(all_tags);
		all_tags->set_custom_minimum_size(Vector2(0, 100) * EDSCALE);

		tag_edit_error = memnew(Label);
		tag_vb->add_child(tag_edit_error);
		tag_edit_error->set_autowrap_mode(TextSystem::AUTOWRAP_WORD);

		create_tag_dialog = memnew(ConfirmationDialog);
		tag_manage_dialog->add_child(create_tag_dialog);
		create_tag_dialog->set_title(TTRC("Create New Tag"));
		create_tag_dialog->get_ok_button()->connect(SceneStringName(pressed), callable_mp(this, &ProjectManager::_create_new_tag));

		tag_vb = memnew(VBoxContainer);
		create_tag_dialog->add_child(tag_vb);

		Label *info = memnew(Label(TTRC("Tags are capitalized automatically when displayed.")));
		tag_vb->add_child(info);

		new_tag_name = memnew(LineEdit);
		tag_vb->add_child(new_tag_name);
		new_tag_name->set_accessibility_name(TTRC("New Tag Name"));
		new_tag_name->set_placeholder(TTRC("example_tag (will display as Example Tag)"));
		new_tag_name->connect(SceneStringName(text_changed), callable_mp(this, &ProjectManager::_set_new_tag_name));
		new_tag_name->connect(SceneStringName(text_submitted), callable_mp(this, &ProjectManager::_create_new_tag).unbind(1));
		create_tag_dialog->connect("about_to_popup", callable_mp(new_tag_name, &LineEdit::clear));
		create_tag_dialog->connect("about_to_popup", callable_mp((Control *)new_tag_name, &Control::grab_focus).bind(false), CONNECT_DEFERRED);

		tag_error = memnew(Label);
		tag_error->set_focus_mode(FOCUS_ACCESSIBILITY);
		tag_vb->add_child(tag_error);

		create_tag_btn = memnew(Button);
		create_tag_btn->set_accessibility_name(TTRC("Create Tag"));
		all_tags->add_child(create_tag_btn);
		create_tag_btn->connect(SceneStringName(pressed), callable_mp((Window *)create_tag_dialog, &Window::popup_centered).bind(Vector2i(500, 0) * EDSCALE));

		_set_new_tag_name("");
	}

	// Initialize project list.
	{
		project_list->load_project_list();

		Ref<DirAccess> dir_access = DirAccess::create(DirAccess::AccessType::ACCESS_FILESYSTEM);

		String default_project_path = EDITOR_GET("filesystem/directories/default_project_path");
		if (!default_project_path.is_empty() && !dir_access->dir_exists(default_project_path)) {
			Error error = dir_access->make_dir_recursive(default_project_path);
			if (error != OK) {
				ERR_PRINT("Could not create default project directory at: " + default_project_path);
			}
		}

		String autoscan_path = EDITOR_GET("filesystem/directories/autoscan_project_path");
		if (!autoscan_path.is_empty()) {
			if (dir_access->dir_exists(autoscan_path)) {
				project_list->find_projects(autoscan_path);
			} else {
				Error error = dir_access->make_dir_recursive(autoscan_path);
				if (error != OK) {
					ERR_PRINT("Could not create project autoscan directory at: " + autoscan_path);
				}
			}
		}
		project_list->update_project_list();
		initialized = true;
	}

	// Extend menu bar to window title.
	if (can_expand) {
		DisplaySystem::get_singleton()->process_events();
		DisplaySystem::get_singleton()->window_set_flag(DisplaySystemEnums::WINDOW_FLAG_EXTEND_TO_TITLE, true, DisplaySystemEnums::MAIN_WINDOW_ID);
		title_bar->set_can_move_window(true);
		title_bar->connect(SceneStringName(item_rect_changed), callable_mp(this, &ProjectManager::_titlebar_resized));
	}

	_update_size_limits();
}

ProjectManager::~ProjectManager() {
	singleton = nullptr;
	EditorInspector::cleanup_plugins();

	EditorHelp::cleanup_doc();

	if (EditorSettings::get_singleton()) {
		EditorSettings::destroy();
	}

	EditorThemeManager::finalize();
}

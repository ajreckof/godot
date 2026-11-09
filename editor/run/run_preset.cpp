/**************************************************************************/
/*  run_preset.cpp                                                        */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "run_preset.h"

#include "core/config/project_settings.h"
#include "core/input/shortcut.h"
#include "core/io/resource_loader.h"
#include "core/object/class_db.h"
#include "editor/editor_node.h"
#include "editor/editor_string_names.h"
#include "editor/export/editor_export.h"
#include "editor/gui/editor_icon_manager.h"
#include "editor/settings/editor_settings.h"
#include "scene/resources/texture.h"
#include "servers/display/display_server.h"
#include "servers/xr/xr_server.h"

void RunPreset::update_from_new_preset(const Ref<RunPreset> &p_new_preset) {
	if (p_new_preset.is_null() || this == p_new_preset.ptr()) {
		return;
	}

	if (!p_new_preset->use_current_destination) {
		set_destination(p_new_preset->get_destination());
	}
	if (!p_new_preset->show_toolbar_use_current) {
		set_show_toolbar(p_new_preset->get_show_toolbar());
	}
#ifndef XR_DISABLED
	if (!p_new_preset->run_xr_enabled_use_current) {
		set_run_xr_enabled(p_new_preset->get_run_xr_enabled());
	}
#endif //XR_DISABLED

	if (!p_new_preset->movie_maker_enabled_use_current) {
		set_movie_maker_enabled(p_new_preset->get_movie_maker_enabled());
	}

	if (!p_new_preset->use_current_mode) {
		set_mode(p_new_preset->get_mode());
	}

	custom_icon = p_new_preset->custom_icon;
	set_editor_icon(p_new_preset->get_editor_icon());
	set_custom_preset_name(p_new_preset->get_custom_preset_name());
	set_use_custom_icon(p_new_preset->get_use_custom_icon());
	set_custom_scene_path(p_new_preset->get_custom_scene_path());
	set_remote_platform_id(p_new_preset->get_remote_platform_id());
	set_remote_device_id(p_new_preset->get_remote_device_id());
	emit_changed();
}

void RunPreset::update_options() {
	cached_options.clear();
	if (!EditorExport::get_singleton()) {
		return;
	}
	if (get_destination() == RunDestination::DESTINATION_REMOTE && (get_select_remote_platform_id())) {
		for (int i = 0; i < EditorExport::get_singleton()->get_export_platform_count(); i++) {
			Ref<EditorExportPlatform> eep = EditorExport::get_singleton()->get_export_platform(i);
			Ref<EditorExportPreset> preset = EditorExport::get_singleton()->get_runnable_preset_for_platform(eep);

			if (preset.is_null()) {
				continue;
			}
			const int device_count = MIN(eep->get_options_count(), 9000);
			if (device_count == 0) {
				continue;
			}
			cached_options.push_back(RunPresetOptions{
					EditorExport::encode_platform_device_id(i, -1),
					eep->get_name(),
					eep->get_run_icon(),
					true,
			});
			for (int j = 0; j < device_count; j++) {
				cached_options.push_back(RunPresetOptions{
						EditorExport::get_singleton()->encode_platform_device_id(i, j),
						eep->get_option_label(j),
						eep->get_option_icon(j),
				});
			}
		}
	} else if (get_destination() == RunDestination::DESTINATION_REMOTE && (get_select_remote_device_id())) {
		Ref<EditorExportPlatform> eep = EditorExport::get_singleton()->get_export_platform(get_remote_platform_id());
		const int device_count = MIN(eep->get_options_count(), 9000);
		for (int j = 0; j < device_count; j++) {
			cached_options.push_back(RunPresetOptions{
					EditorExport::get_singleton()->encode_platform_device_id(get_remote_platform_id(), j),
					eep->get_option_label(j),
					eep->get_option_icon(j),
			});
		}
	}
	emit_changed();
	return;
}

bool RunPreset::has_options() const {
	return get_destination() == RunDestination::DESTINATION_REMOTE && (get_select_remote_platform_id() || get_select_remote_device_id());
}

String RunPreset::get_disable_message() const {
	if (get_destination() == RunDestination::DESTINATION_REMOTE) {
		if (get_select_remote_platform_id()) {
			if (cached_options.is_empty()) {
				return TTR("No Remote Deploy export presets configured.");
			}
		} else if (get_select_remote_device_id()) {
			if (cached_options.is_empty()) {
				Ref<EditorExportPlatform> eep = EditorExport::get_singleton()->get_export_platform(get_remote_platform_id());
				Ref<EditorExportPreset> preset = EditorExport::get_singleton()->get_runnable_preset_for_platform(eep);
				if (preset.is_null()) {
					return TTR("No Remote deploy export presets configured for the selected platform.");
				} else {
					return TTR("No Remote Deploy devices available for the selected platform.");
				}
			}
		} else if (get_remote_device_index() == -1) {
			return TTR("Remote Device cannot be found. The device might have been disconnected. Please Try Reconnecting it or choosing another device.");
		}
	}

	return "";
}

void RunPreset::set_option(int p_option_id) {
	int platform_id = EditorExport::decode_platform_from_id(p_option_id);
	int device_id = EditorExport::decode_device_from_id(p_option_id);
	_block_emit_changed();
	set_select_remote_platform_id(false);
	set_remote_platform_id(platform_id);
	set_select_remote_device_id(false);
	set_remote_device_index(device_id);
	_unblock_emit_changed();
}

String RunPreset::get_preset_name() const {
	if (!preset_name.is_empty()) {
		return "Preset: " + preset_name;
	}
	if (get_destination() == DESTINATION_REMOTE) {
		if (!get_select_remote_platform_id()) {
			Ref<EditorExportPlatform> eep = EditorExport::get_singleton()->get_export_platform(get_remote_platform_id());
			if (eep.is_valid()) {
				if (select_remote_device_id) {
					return TTR("Remote: ") + eep->get_name();
				} else {
					int option_index = eep->get_option_index(remote_device_id);
					if (option_index >= 0) {
						return TTR("Remote - " + eep->get_option_full_label(option_index));
					} else {
						return TTR("Remote - Unknown Device");
					}
				}
			}
		}
		return TTR("Remote");
	}

	switch (get_mode()) {
		case RunMode::RUN_MAIN:
			return TTR("Main Scene");
			break;
		case RunMode::RUN_CURRENT:
			return TTR("Current Scene");
			break;
		case RunMode::RUN_CUSTOM:
			return TTR("Custom Scene: ") + get_custom_scene_path().get_file();
			break;
	}
	ERR_FAIL_V("Unnamed preset");
}
String RunPreset::get_custom_preset_name() const {
	return preset_name;
}
void RunPreset::set_custom_preset_name(const String &p_name) {
	String old_name = preset_name;
	if (p_name.is_empty()) {
		preset_name = "";
		preset_name = get_preset_name();
	} else {
		preset_name = p_name;
	}

	if (old_name == preset_name) {
		return;
	}
	shortcut->set_name(preset_name);
	if (!editor_shortcut_path.is_empty()) {
		set_editor_shortcut_path(get_editor_shortcut_path_from_name(preset_name));
	}

	emit_changed();
}

String RunPreset::get_editor_shortcut_path() const {
	return editor_shortcut_path;
}
void RunPreset::set_editor_shortcut_path(const String &p_path) {
	if (p_path == editor_shortcut_path) {
		return;
	}

	if (p_path.is_empty()) {
		ERR_FAIL();
	}
	if (editor_shortcut_path == "") {
		// If there is no existing editor shortcut path, this means we are loading a preset from disk and need to fetch the shortcut from editor settings to keep values stored there.
		editor_shortcut_path = p_path;
	} else {
		EditorSettings::get_singleton()->remove_shortcut(editor_shortcut_path);
		int i = 1;
		editor_shortcut_path = p_path + "_" + itos(i);
		while (EditorSettings::get_singleton()->has_shortcut(editor_shortcut_path)) {
			i++;
			editor_shortcut_path = p_path + "_" + itos(i);
		}
	}
	EditorSettings::get_singleton()->add_shortcut(editor_shortcut_path, shortcut);
	emit_changed();
}

String RunPreset::get_editor_shortcut_path_from_name(String preset_name) {
	return "run_presets/" + preset_name.to_snake_case();
}

void RunPreset::activate_editor_shortcut() {
	String p_path = get_editor_shortcut_path_from_name(preset_name);
	int i = 1;
	while (EditorSettings::get_singleton()->has_shortcut(p_path)) {
		i++;
		p_path = get_editor_shortcut_path_from_name(preset_name) + "_" + itos(i);
	}
	editor_shortcut_path = p_path;
	EditorSettings::get_singleton()->add_shortcut(editor_shortcut_path, shortcut);
}

void RunPreset::deactivate_editor_shortcut() {
	if (!editor_shortcut_path.is_empty()) {
		EditorSettings::get_singleton()->remove_shortcut(editor_shortcut_path);
		editor_shortcut_path = "";
	}
}

void RunPreset::clear_custom_preset_name() {
	preset_name = "";
	shortcut->set_name("");
	emit_changed();
}

bool RunPreset::get_use_custom_icon() const {
	return use_custom_icon;
}
void RunPreset::set_use_custom_icon(bool p_use) {
	use_custom_icon = p_use;
	emit_changed();
	notify_property_list_changed();
}

String RunPreset::get_custom_icon_uid() const {
	if (custom_icon.is_null()) {
		return "";
	}
	return ResourceUID::path_to_uid(custom_icon->get_path());
}
void RunPreset::set_custom_icon_uid(const String &p_uid) {
	if (p_uid.is_empty()) {
		custom_icon = nullptr;
	} else {
		custom_icon = ResourceLoader::load(p_uid);
	}
	emit_changed();
}

String RunPreset::get_editor_icon() const {
	return editor_icon;
}
void RunPreset::set_editor_icon(const String &p_icon) {
	editor_icon = p_icon;
	emit_changed();
}

RunMode RunPreset::get_mode() const {
	return mode;
}
void RunPreset::set_mode(RunMode p_mode) {
	mode = p_mode;
	if (mode != RunMode::RUN_MAIN && destination == RunDestination::DESTINATION_REMOTE) {
		destination = RunDestination::DESTINATION_EMBEDDED_IN_EDITOR;
		reset_destination_from_editor_settings();
	}
	notify_property_list_changed();
	emit_changed();
}

void RunPreset::reset_destination_from_editor_settings() {
	_block_emit_changed();
	if (DisplayServer::get_singleton()->has_feature(DisplayServerEnums::FEATURE_WINDOW_EMBEDDING)) {
		int game_mode = EDITOR_GET("run/window_placement/game_embed_mode");
		switch (game_mode) {
			case -1: { // Disabled.
				set_destination(DESTINATION_FLOATING_WINDOW);
				set_show_toolbar(false);
			} break;
			case 1: { // Embed.
				set_destination(DESTINATION_EMBEDDED_IN_EDITOR);
				set_show_toolbar(true);
			} break;
			case 2: { // Floating.
				set_destination(DESTINATION_FLOATING_WINDOW);
				set_show_toolbar(true);
			} break;
			default: {
				// nothing to do here, we keep the value that was saved last time.
			} break;
		}
	} else {
		set_destination(DESTINATION_FLOATING_WINDOW);
		set_show_toolbar(false);
	}
	_unblock_emit_changed();
}

bool RunPreset::get_use_current_mode() const {
	return use_current_mode;
}
void RunPreset::set_use_current_mode(bool p_use) {
	use_current_mode = p_use;
	emit_changed();
}

int RunPreset::get_mode_as_int() const {
	if (use_current_mode) {
		return -1;
	}
	return static_cast<int>(mode);
}

void RunPreset::set_mode_as_int(int p_mode) {
	_block_emit_changed();
	ERR_FAIL_COND_MSG(p_mode < -1 || p_mode > 2, "Invalid mode value");
	if (p_mode == -1) {
		set_use_current_mode(true);
	} else {
		set_mode(static_cast<RunMode>(p_mode));
		set_use_current_mode(false);
	}
	_unblock_emit_changed();
}

String RunPreset::get_custom_scene_path() const {
	return custom_scene_path;
}
void RunPreset::set_custom_scene_path(const String &p_path) {
	custom_scene_path = p_path;
	select_custom_scene_path = custom_scene_path.is_empty();
	emit_changed();
}

bool RunPreset::needs_selecting_custom_scene_path() const {
	return select_custom_scene_path;
}

void RunPreset::set_running_scene_path(const String &p_path) {
	custom_scene_path = p_path;
}

RunDestination RunPreset::get_destination() const {
	return destination;
}
void RunPreset::set_destination(RunDestination p_destination) {
	destination = p_destination;
	if (destination == RunDestination::DESTINATION_REMOTE) {
		set_mode(RunMode::RUN_MAIN); // Remote run only supports running the main scene for now, so switch to this mode if not already.
		set_use_current_mode(false);
	}
	update_options();
}

bool RunPreset::get_use_current_destination() const {
	return use_current_destination;
}
void RunPreset::set_use_current_destination(bool p_use) {
	use_current_destination = p_use;
	emit_changed();
}

int RunPreset::get_destination_as_int() const {
	if (use_current_destination) {
		return -1;
	}
	return static_cast<int>(destination);
}

void RunPreset::set_destination_as_int(int p_destination) {
	ERR_FAIL_COND_MSG(p_destination < -1 || p_destination > 2, "Invalid destination value");
	if (p_destination == -1) {
		set_use_current_destination(true);
	} else {
		set_destination(static_cast<RunDestination>(p_destination));
		set_use_current_destination(false);
	}
	update_options();
	notify_property_list_changed();
}

int RunPreset::get_remote_platform_id() const {
	return remote_platform_id;
}
void RunPreset::set_remote_platform_id(int p_id) {
	remote_platform_id = p_id;
	remote_device_id = "";
	emit_changed();
}

bool RunPreset::get_select_remote_platform_id() const {
	return remote_platform_id == -1 || select_remote_platform_id;
}

void RunPreset::set_select_remote_platform_id(bool p_select) {
	select_remote_platform_id = p_select;
	emit_changed();
}

int RunPreset::get_remote_platform_id_as_int() const {
	if (select_remote_platform_id) {
		return -1;
	}
	return remote_platform_id;
}

void RunPreset::set_remote_platform_id_as_int(int p_id) {
	if (p_id == -1) {
		select_remote_platform_id = true;
	} else {
		remote_platform_id = p_id;
		select_remote_platform_id = false;
	}
	update_options();
	notify_property_list_changed();
}

String RunPreset::get_remote_device_id() const {
	return remote_device_id;
}
void RunPreset::set_remote_device_id(String p_id) {
	remote_device_id = p_id;
	emit_changed();
}

int RunPreset::get_remote_device_index() const {
	Ref<EditorExportPlatform> eep = EditorExport::get_singleton()->get_export_platform(remote_platform_id);
	ERR_FAIL_COND_V_MSG(!eep.is_valid(), -1, "No export platform! Cannot get device index.");
	return eep->get_option_index(remote_device_id);
}
void RunPreset::set_remote_device_index(int p_id) {
	Ref<EditorExportPlatform> eep = EditorExport::get_singleton()->get_export_platform(remote_platform_id);
	ERR_FAIL_COND(!eep.is_valid());
	remote_device_id = eep->get_option_id(p_id);
	emit_changed();
}

bool RunPreset::get_select_remote_device_id() const {
	return remote_device_id.is_empty() || select_remote_device_id;
}
void RunPreset::set_select_remote_device_id(bool p_select) {
	select_remote_device_id = p_select;
	emit_changed();
}

int RunPreset::get_remote_device_index_as_int() const {
	if (get_select_remote_device_id()) {
		return -1;
	}
	return get_remote_device_index();
}

void RunPreset::set_remote_device_index_as_int(int p_id) {
	if (p_id == -1) {
		select_remote_device_id = true;
		remote_device_id = "";
	} else {
		select_remote_device_id = false;
		set_remote_device_index(p_id);
	}
}

bool RunPreset::get_show_toolbar() const {
	if (destination == RunDestination::DESTINATION_EMBEDDED_IN_EDITOR) {
		return true;
	}

	if (destination == RunDestination::DESTINATION_REMOTE) {
		return false;
	}

	return show_toolbar;
}

void RunPreset::set_show_toolbar(bool p_show) {
	show_toolbar = p_show;
	emit_changed();
}

bool RunPreset::get_show_toolbar_use_current() const {
	return show_toolbar_use_current;
}

void RunPreset::set_show_toolbar_use_current(bool p_use) {
	show_toolbar_use_current = p_use;
	emit_changed();
}

int RunPreset::get_show_toolbar_as_int() const {
	if (show_toolbar_use_current) {
		return -1;
	}
	return static_cast<int>(get_show_toolbar());
}

void RunPreset::set_show_toolbar_as_int(int p_show) {
	if (p_show == -1) {
		show_toolbar_use_current = true;
	} else {
		show_toolbar = bool(p_show);
		show_toolbar_use_current = false;
	}
	emit_changed();
}

bool RunPreset::get_run_xr_enabled() const {
	return run_xr_enabled;
}
void RunPreset::set_run_xr_enabled(bool p_enabled) {
	run_xr_enabled = p_enabled;
	emit_changed();
}

bool RunPreset::get_run_xr_enabled_use_current() const {
	return run_xr_enabled_use_current;
}
void RunPreset::set_run_xr_enabled_use_current(bool p_use) {
	run_xr_enabled_use_current = p_use;
	emit_changed();
}

int RunPreset::get_run_xr_enabled_as_int() const {
	if (run_xr_enabled_use_current) {
		return -1;
	}
	return static_cast<int>(run_xr_enabled);
}

void RunPreset::set_run_xr_enabled_as_int(int p_enabled) {
	if (p_enabled == -1) {
		run_xr_enabled_use_current = true;
	} else {
		run_xr_enabled = bool(p_enabled);
		run_xr_enabled_use_current = false;
	}
	emit_changed();
}

bool RunPreset::is_pinned() const {
	return pinned && (get_icon().is_valid());
}
void RunPreset::set_pinned(bool p_pinned) {
	pinned = p_pinned;
	emit_changed();
}

bool RunPreset::get_movie_maker_enabled() const {
	return movie_maker_enabled;
}

void RunPreset::set_movie_maker_enabled(bool p_enabled) {
	movie_maker_enabled = p_enabled;
	emit_changed();
}

bool RunPreset::get_movie_maker_enabled_use_current() const {
	return movie_maker_enabled_use_current;
}

void RunPreset::set_movie_maker_enabled_use_current(bool p_use) {
	movie_maker_enabled_use_current = p_use;
	emit_changed();
}

int RunPreset::get_movie_maker_enabled_as_int() const {
	if (movie_maker_enabled_use_current) {
		return -1;
	}
	return static_cast<int>(movie_maker_enabled);
}

void RunPreset::set_movie_maker_enabled_as_int(int p_enabled) {
	if (p_enabled == -1) {
		movie_maker_enabled_use_current = true;
	} else {
		movie_maker_enabled = bool(p_enabled);
		movie_maker_enabled_use_current = false;
	}
	emit_changed();
}

Ref<InputEventKey> RunPreset::get_input_event() const {
	for (const Ref<InputEvent> ie : shortcut->get_events()) {
		if (ie.is_valid()) {
			return ie;
		}
	}
	return nullptr;
}

Ref<Shortcut> RunPreset::get_shortcut() const {
	return shortcut;
}

void RunPreset::set_shortcut(const Ref<Shortcut> &p_shortcut) {
	ERR_FAIL_COND_MSG(!editor_shortcut_path.is_empty(), "This preset uses editor shortcut hence you cannot freely set the shortcut.");
	ERR_FAIL_COND_MSG(!p_shortcut.is_valid(), "Invalid shortcut.");
	shortcut = p_shortcut;
	shortcut->set_name(preset_name);
}

Ref<Texture2D> RunPreset::get_icon() const {
	if (use_custom_icon) {
		return custom_icon;
	} else if (!editor_icon.is_empty()) {
		return EditorIconManager::get_icon(editor_icon);
	}
	return nullptr;
}

void RunPreset::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_preset_name"), &RunPreset::get_preset_name);
	ClassDB::bind_method(D_METHOD("get_custom_preset_name"), &RunPreset::get_custom_preset_name);
	ClassDB::bind_method(D_METHOD("set_custom_preset_name", "name"), &RunPreset::set_custom_preset_name);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "preset_name"), "set_custom_preset_name", "get_custom_preset_name");

	ClassDB::bind_method(D_METHOD("get_use_custom_icon"), &RunPreset::get_use_custom_icon);
	ClassDB::bind_method(D_METHOD("set_use_custom_icon", "use"), &RunPreset::set_use_custom_icon);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "use_custom_icon"), "set_use_custom_icon", "get_use_custom_icon");

	ClassDB::bind_method(D_METHOD("get_custom_icon_uid"), &RunPreset::get_custom_icon_uid);
	ClassDB::bind_method(D_METHOD("set_custom_icon_uid", "uid"), &RunPreset::set_custom_icon_uid);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "custom_icon", PROPERTY_HINT_FILE, "*.bmp,*.dds,*.exr,*.jpeg,*.jpg,*.hdr,*.png,*.svg,*.tga,*.webp"), "set_custom_icon_uid", "get_custom_icon_uid");

	ClassDB::bind_method(D_METHOD("get_editor_icon"), &RunPreset::get_editor_icon);
	ClassDB::bind_method(D_METHOD("set_editor_icon", "icon"), &RunPreset::set_editor_icon);
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "editor_icon", PROPERTY_HINT_ENUM_SUGGESTION, ""), "set_editor_icon", "get_editor_icon");

	ClassDB::bind_method(D_METHOD("get_mode"), &RunPreset::get_mode_as_int);
	ClassDB::bind_method(D_METHOD("set_mode", "mode"), &RunPreset::set_mode_as_int);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "selected_scene", PROPERTY_HINT_ENUM, ""), "set_mode", "get_mode");

	ClassDB::bind_method(D_METHOD("get_custom_scene_path"), &RunPreset::get_custom_scene_path);
	ClassDB::bind_method(D_METHOD("set_custom_scene_path", "path"), &RunPreset::set_custom_scene_path);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "custom_scene_path", PROPERTY_HINT_FILE, "*.tscn,*.scn"), "set_custom_scene_path", "get_custom_scene_path");

	ClassDB::bind_method(D_METHOD("get_destination"), &RunPreset::get_destination_as_int);
	ClassDB::bind_method(D_METHOD("set_destination", "destination"), &RunPreset::set_destination_as_int);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "destination", PROPERTY_HINT_ENUM, "Keep Current : -1, Embedded in Editor, Floating Window, Remote"), "set_destination", "get_destination");

	ClassDB::bind_method(D_METHOD("get_remote_platform_id"), &RunPreset::get_remote_platform_id_as_int);
	ClassDB::bind_method(D_METHOD("set_remote_platform_id", "id"), &RunPreset::set_remote_platform_id_as_int);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "remote_platform", PROPERTY_HINT_ENUM, "Choose on Play : -1"), "set_remote_platform_id", "get_remote_platform_id");

	ClassDB::bind_method(D_METHOD("get_select_remote_device"), &RunPreset::get_select_remote_device_id);
	ClassDB::bind_method(D_METHOD("set_select_remote_device", "value"), &RunPreset::set_select_remote_device_id);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "select_remote_device", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_STORAGE), "set_select_remote_device", "get_select_remote_device");

	ClassDB::bind_method(D_METHOD("get_remote_device_index"), &RunPreset::get_remote_device_index_as_int);
	ClassDB::bind_method(D_METHOD("set_remote_device_index", "index"), &RunPreset::set_remote_device_index_as_int);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "remote_device", PROPERTY_HINT_ENUM, "Choose on Play : -1", PROPERTY_USAGE_EDITOR), "set_remote_device_index", "get_remote_device_index");

	ClassDB::bind_method(D_METHOD("get_remote_device_id"), &RunPreset::get_remote_device_id);
	ClassDB::bind_method(D_METHOD("set_remote_device_id", "id"), &RunPreset::set_remote_device_id);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "remote_device_id", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_STORAGE), "set_remote_device_id", "get_remote_device_id");

	ClassDB::bind_method(D_METHOD("get_show_toolbar"), &RunPreset::get_show_toolbar_as_int);
	ClassDB::bind_method(D_METHOD("set_show_toolbar", "show"), &RunPreset::set_show_toolbar_as_int);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "show_toolbar", PROPERTY_HINT_ENUM, "Keep Current : -1, Hidden, Shown"), "set_show_toolbar", "get_show_toolbar");

#ifndef XR_DISABLED
	ClassDB::bind_method(D_METHOD("get_run_xr_enabled"), &RunPreset::get_run_xr_enabled_as_int);
	ClassDB::bind_method(D_METHOD("set_run_xr_enabled", "enabled"), &RunPreset::set_run_xr_enabled_as_int);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "run_xr_enabled", PROPERTY_HINT_ENUM, "Keep Current : -1, Disabled, Enabled"), "set_run_xr_enabled", "get_run_xr_enabled");
#endif

	ClassDB::bind_method(D_METHOD("is_pinned"), &RunPreset::is_pinned);
	ClassDB::bind_method(D_METHOD("set_pinned", "pinned"), &RunPreset::set_pinned);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "pinned"), "set_pinned", "is_pinned");

	ClassDB::bind_method(D_METHOD("get_movie_maker_enabled"), &RunPreset::get_movie_maker_enabled_as_int);
	ClassDB::bind_method(D_METHOD("set_movie_maker_enabled", "enabled"), &RunPreset::set_movie_maker_enabled_as_int);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "movie_maker", PROPERTY_HINT_ENUM, "Keep Current : -1, Disabled, Enabled"), "set_movie_maker_enabled", "get_movie_maker_enabled");

	ClassDB::bind_method(D_METHOD("get_shortcut"), &RunPreset::get_shortcut);
	ClassDB::bind_method(D_METHOD("set_shortcut", "shortcut"), &RunPreset::set_shortcut);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "shortcut", PROPERTY_HINT_RESOURCE_TYPE, "Shortcut", PROPERTY_USAGE_DEFAULT | PROPERTY_USAGE_READ_ONLY), "set_shortcut", "get_shortcut");
	ADD_PROPERTY_DEFAULT("shortcut", Variant());

	ClassDB::bind_method(D_METHOD("get_editor_shortcut_path"), &RunPreset::get_editor_shortcut_path);
	ClassDB::bind_method(D_METHOD("set_editor_shortcut_path", "path"), &RunPreset::set_editor_shortcut_path);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "editor_shortcut_path", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_STORAGE), "set_editor_shortcut_path", "get_editor_shortcut_path");
}

void RunPreset::_validate_property(PropertyInfo &p_property) const {
	if (p_property.name == "editor_icon") {
		if (use_custom_icon) {
			p_property.usage &= ~PROPERTY_USAGE_EDITOR;
		} else {
			p_property.usage |= PROPERTY_USAGE_EDITOR;
		}
		List<StringName> icon_list;
		EditorNode::get_singleton()->get_editor_theme()->get_icon_list(EditorStringName(EditorIcons), &icon_list);
		p_property.hint_string = "";
		for (const StringName &icon_name : icon_list) {
			if (!p_property.hint_string.is_empty()) {
				p_property.hint_string += ",";
			}
			p_property.hint_string += icon_name;
		}
	} else if (p_property.name == "custom_icon") {
		if (use_custom_icon) {
			p_property.usage |= PROPERTY_USAGE_EDITOR;
		} else {
			p_property.usage &= ~PROPERTY_USAGE_EDITOR;
		}
	} else if (p_property.name == "remote_platform") {
		if (destination == DESTINATION_REMOTE) {
			p_property.hint_string = "Choose on Play:-1";
			for (int i = 0; i < EditorExport::get_singleton()->get_export_platform_count(); i++) {
				Ref<EditorExportPlatform> eep = EditorExport::get_singleton()->get_export_platform(i);
				p_property.hint_string += "," + eep->get_name();
			}
			p_property.usage |= PROPERTY_USAGE_EDITOR;
		} else {
			p_property.usage &= ~PROPERTY_USAGE_EDITOR;
		}
	} else if (p_property.name == "remote_device") {
		if (destination == DESTINATION_REMOTE && !get_select_remote_platform_id()) {
			p_property.hint_string = "Choose on Play:-1";
			Ref<EditorExportPlatform> eep = EditorExport::get_singleton()->get_export_platform(remote_platform_id);
			for (int i = 0; i < eep->get_options_count(); i++) {
				p_property.hint_string += "," + eep->get_option_label(i).replace_char(',', ';').replace_char(':', ';');
			}
			p_property.usage |= PROPERTY_USAGE_EDITOR;
		} else {
			p_property.usage &= ~PROPERTY_USAGE_EDITOR;
		}
	} else if (p_property.name == "Resource" || p_property.name.begins_with("resource_")) {
		p_property.usage &= ~PROPERTY_USAGE_EDITOR;
	}
#ifndef XR_DISABLED
	else if (p_property.name == "run_xr_enabled") {
		if (XRServer::get_xr_mode() == XRServer::XRMODE_ON ||
				(XRServer::get_xr_mode() == XRServer::XRMODE_DEFAULT && GLOBAL_GET("xr/openxr/enabled"))) {
			p_property.usage |= PROPERTY_USAGE_EDITOR;
		} else {
			p_property.usage &= ~PROPERTY_USAGE_EDITOR;
		}
		if (destination == DESTINATION_REMOTE) {
			p_property.usage &= ~PROPERTY_USAGE_EDITOR;
		}
	}
#endif
	else if (p_property.name == "custom_scene_path") {
		if (mode == RunMode::RUN_CUSTOM) {
			p_property.usage |= PROPERTY_USAGE_EDITOR;
		} else {
			p_property.usage &= ~PROPERTY_USAGE_EDITOR;
		}
	} else if (p_property.name == "selected_scene") {
		if (destination == DESTINATION_REMOTE) {
			p_property.hint_string = "Main Scene : 0";
		} else {
			p_property.hint_string = "Keep Current : -1, Main Scene, Current Scene, Custom Scene";
		}
	} else if (p_property.name == "pinned") {
		if (get_icon().is_valid()) {
			p_property.usage |= PROPERTY_USAGE_EDITOR;
		} else {
			p_property.usage &= ~PROPERTY_USAGE_EDITOR;
		}
	} else if (p_property.name == "movie_maker_enabled") {
		if (destination == DESTINATION_REMOTE) {
			p_property.usage |= PROPERTY_USAGE_EDITOR;
		} else {
			p_property.usage &= ~PROPERTY_USAGE_EDITOR;
		}
	}
}

RunPreset::RunPreset() {
	shortcut = memnew(Shortcut);
}

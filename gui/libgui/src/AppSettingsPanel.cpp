/*
 * ======================================================================================
 *
 * ░▒▓███████▓▒░░▒▓████████▓▒░▒▓███████▓▒░       ░▒▓███████▓▒░ ░▒▓██████▓▒░▒▓████████▓▒░
 * ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓███████▓▒░░▒▓██████▓▒░ ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓███████▓▒░░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓███████▓▒░░▒▓████████▓▒░▒▓█▓▒░░▒▓█▓▒░      ░▒▓███████▓▒░ ░▒▓██████▓▒░  ░▒▓█▓▒░
 *
 * ======================================================================================
 */

#include "ImUtil.hpp" // NOLINT(build/include_subdir)
#include <filesystem>
#include <format>
#include <imgui.h>
#include <libbenbot/Resources.hpp>
#include <libgui/AppSettingsPanel.hpp>
#include <libgui/AppUI.hpp>
#include <libgui/Resources.hpp>
#include <libutil/Files.hpp>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <utility>

namespace ben_bot::gui {

using std::filesystem::path;
using std::string;
using std::string_view;

namespace {
    void render_state_buttons(
        AppState& state)
    {
        const ScopedGroup group;

        const bool showTooltips = state.appSettings.showTooltips;

        if (ImGui::Button("Load state")) {
            state.appSettings.stateLoadSave.load_file(
                [&state](const path& file) { state.load_from(file); });
        }

        if (showTooltips)
            ImGui::SetItemTooltip("Load app state from a file");

        ImGui::SameLine();

        if (ImGui::Button("Save state")) {
            state.appSettings.stateLoadSave.save_file(
                [&state](const path& file) { state.write_to(file); });
        }

        if (showTooltips)
            ImGui::SetItemTooltip("Save app state to a file");

        if (ImGui::Button("Reset state"))
            state.update_from_string(resources::get_default_app_state());

        if (showTooltips)
            ImGui::SetItemTooltip("Reset app state to default");

        ImGui::SameLine();

        if (ImGui::Button("Reset layout"))
            load_default_ui_layout();

        if (showTooltips)
            ImGui::SetItemTooltip("Reset UI layout to default");
    }

    void render_build_info()
    {
        namespace res = ben_bot::resources;

        UnformattedText(
            std::format("BenBot version: {}", res::get_version_string()));

        UnformattedText(
            std::format("Compiler: {}", res::get_compiler_name()));

        UnformattedText(
            std::format("Compiler version: {}", res::get_compiler_version()));

        UnformattedText(
            std::format("Build configuration: {}", res::get_build_config()));
    }

    [[maybe_unused]] void render_default_state_save_buttons(
        AppState& state, const path& srcTreeResourcesPath)
    {
        ImGui::SeparatorText("Save default state");

        const ScopedGroup group;

        const bool showTooltips = state.appSettings.showTooltips;

        if (ImGui::Button("UI layout")) {
            // imgui expects a UTF-8 char path; path::c_str() is wchar_t on Windows
            const auto iniPath = (srcTreeResourcesPath / "default_layout.ini").u8string();

            ImGui::SaveIniSettingsToDisk(
                reinterpret_cast<const char*>(iniPath.c_str()));

            remove(
                get_default_imgui_ini_path());
        }

        if (showTooltips)
            ImGui::SetItemTooltip("Save current UI layout as default in source tree");

        ImGui::SameLine();

        auto& saveError = state.appSettings.defaultStateSaveError;

        if (ImGui::Button("App state")) {
            [[maybe_unused]] const auto result
                = util::files::overwrite(
                    srcTreeResourcesPath / "default_state.json",
                    state.to_string())
                      .transform([&saveError] {
                          remove(
                              get_default_app_state_path());
                          return saveError.set_success();
                      })
                      .transform_error([&saveError](string&& message) {
                          return saveError.set_error(std::move(message));
                      });
        }

        if (showTooltips)
            ImGui::SetItemTooltip("Save current app state as default in source tree");

        saveError.render();
    }
} // namespace

void render_app_settings_panel(AppState& state)
{
    if (ImGui::Begin("App settings")) {
        auto& showTooltips = state.appSettings.showTooltips;

        ImGui::Checkbox("Show tooltips", &showTooltips);

        if (showTooltips)
            ImGui::SetItemTooltip("Display widget tooltips");

        render_state_buttons(state);

        ImGui::Separator();

        render_build_info();

#ifdef BENBOT_RES_SRC_TREE_PATH
        render_default_state_save_buttons(
            state,
            path { BENBOT_RES_SRC_TREE_PATH });
#endif
    }

    ImGui::End();
}

using nlohmann::json;

inline constexpr string_view TAG_TOOLTIPS { "show_tooltips" };

auto AppSettings::to_string() const -> string
{
    json data;

    data[TAG_TOOLTIPS] = showTooltips;

    return data.dump();
}

auto AppSettings::from_string(const string_view str) -> AppSettings
{
    const auto parsed = json::parse(str);

    return AppSettings {
        .showTooltips = parsed.at(TAG_TOOLTIPS).get<bool>()
    };
}

} // namespace ben_bot::gui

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

#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <libgui/FileDialogContext.hpp>
#include <nfd.hpp>
#include <platform_folders.h>
#include <print>
#include <string>
#include <string_view>

namespace ben_bot::gui {

namespace {
    [[nodiscard]] auto get_default_file_chooser_dir()
        -> std::filesystem::path
    {
        return sago::getDocumentsFolder();
    }
} // namespace

FileDialogContext::FileDialogContext(
    const char*                         defaultFilename_,
    const std::initializer_list<Filter> filters_)
    : defaultFilename { defaultFilename_ }
    , filters { filters_ }
    , defaultPath { get_default_file_chooser_dir() }
{
}

void FileDialogContext::load_file(const Callback& callback)
{
    this->show<true>(callback);
}

void FileDialogContext::save_file(const Callback& callback)
{
    this->show<false>(callback);
}

template <bool IsLoading>
void FileDialogContext::show(const Callback& callback)
{
    // use nfd's UTF-8 API throughout (our filters are UTF-8, & on Windows the
    // native char type & path::c_str() are wchar_t)
    NFD::UniquePathU8 outPath;

    const auto defaultPathU8 = defaultPath.u8string();

    const auto* defaultPathStr = reinterpret_cast<const nfdu8char_t*>(defaultPathU8.c_str());

    const auto result = [this, &outPath, defaultPathStr]() noexcept {
        if constexpr (IsLoading) {
            return OpenDialog(
                outPath,
                filters.data(), static_cast<nfdfiltersize_t>(filters.size()),
                defaultPathStr);
        } else {
            return SaveDialog(
                outPath,
                filters.data(), static_cast<nfdfiltersize_t>(filters.size()),
                defaultPathStr,
                defaultFilename);
        }
    }();

    switch (result) {
        case NFD_OKAY: {
            const auto resultPath = absolute(
                std::filesystem::path {
                    std::u8string_view { reinterpret_cast<const char8_t*>(outPath.get()) } });

            defaultPath = resultPath.parent_path();

            if (not(is_directory(defaultPath) and exists(defaultPath)))
                defaultPath = get_default_file_chooser_dir();

            callback(resultPath);
            return;
        }

        case NFD_CANCEL:
            std::println("Info: user canceled file selection dialog");
            return;

        default: [[fallthrough]];
        case NFD_ERROR:
            std::println(
                stderr, "Info: error with file selection dialog");
    }
}

template void FileDialogContext::show<true>(const Callback&);
template void FileDialogContext::show<false>(const Callback&);

} // namespace ben_bot::gui

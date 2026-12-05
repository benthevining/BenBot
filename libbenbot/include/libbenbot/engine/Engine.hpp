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

/** @file
    This file defines the BenBot UCI engine base class.
    @ingroup libbenbot
 */

#pragma once

#include <array>
#include <expected>
#include <filesystem>
#include <functional>
#include <libbenbot/search/Thread.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <libchess/notation/MoveFormats.hpp>
#include <libchess/uci/EngineBase.hpp>
#include <libchess/uci/Options.hpp>
#include <span>
#include <string>
#include <string_view>

namespace chess::uci {
struct GoCommandOptions;
} // namespace chess::uci

namespace ben_bot {

namespace search {
    struct Options;
} // namespace search

namespace uci = chess::uci;

using chess::game::Position;
using chess::moves::Move;
using chess::notation::MoveFormat;
using std::string_view;
using uci::EngineCommand;

/** The BenBot UCI engine base class.
    This class implements BenBot's UCI options & commands. What happens to search
    results is up to subclasses, which implement ``create_search_callbacks()``:
    CLIEngine prints them, & ResultCollectorEngine collects them.

    @ingroup libbenbot
    @see CLIEngine, ResultCollectorEngine
 */
class [[nodiscard]] Engine : public uci::EngineBase {
public:
    Engine() = default;

    ~Engine() override = default;

    Engine(const Engine&)            = delete;
    Engine& operator=(const Engine&) = delete;

    Engine(Engine&&)            = delete;
    Engine& operator=(Engine&&) = delete;

    /** Loads the engine's state from a configuration file at the given path. */
    void read_config_file(const std::filesystem::path& file);

    /** Saves the engine's state to a string. */
    [[nodiscard]] auto state_to_string() const -> std::string;

    /** Restores the engine's state from a stringified version.
        Options that are missing from the saved state retain their current values,
        and options with invalid saved values are skipped. Returns an error if the
        state string could not be parsed at all.
     */
    auto restore_state_from_string(string_view state) -> std::expected<void, std::string>;

    /** Sets the options to be used for the next search. */
    void set_search_options(const search::Options& opts) { searcher.context.set_options(opts); }

    /** Returns the engine's current search parameters, set by the last go command. */
    [[nodiscard]] auto get_search_options() const noexcept -> const search::Options&
    {
        return searcher.context.get_options();
    }

    /** Starts a search with the specified options. */
    void go(const search::Options& opts);

    /** Returns the move format being used to pretty-print moves. */
    [[nodiscard]] auto get_pretty_print_move_format() const -> MoveFormat
    {
        return moveFormat.get_enum_value();
    }

    /** Pretty-prints a move using the engine's current settings. */
    [[nodiscard]] auto pretty_print_move(
        Move move, const Position& position) const -> std::string;

protected:
    /** This function is used to initialize the search context's result callbacks.
        It's called before the first command is handled, & again whenever the
        "Pretty Print" option changes.
     */
    [[nodiscard]] virtual auto create_search_callbacks() -> search::Callbacks = 0;

    /** Returns true if search output should be pretty-printed instead of printed in UCI format. */
    [[nodiscard]] auto is_pretty_print_mode() const noexcept -> bool { return prettyPrintMode.get_value(); }

private:
    [[nodiscard]] auto get_name() const -> std::string override;
    [[nodiscard]] auto get_author() const -> string_view override { return "Ben Vining"; }

    void new_game(bool firstCall) override;

    void position_changed(const Position& pos) override { searcher.context.set_position(pos); }

    void go(const uci::GoCommandOptions& opts) override;

    void go_internal(search::Options opts);

    void abort_search() override { searcher.context.abort(); }

    void ponder_hit() override { searcher.context.ponder_hit(); }

    void wait() override { searcher.context.wait(); }

    auto is_searching() const noexcept -> bool override { return searcher.context.in_progress(); }

    [[nodiscard]] auto get_custom_uci_options() noexcept -> OptionList override
    {
        return options;
    }

    [[nodiscard]] auto get_custom_uci_commands() const noexcept -> CommandList override
    {
        return customCommands;
    }

    void run_perft(string_view arguments) const;

    void run_bench(string_view arguments) const;

    void make_null_move();
    void color_flip();

    void print_logo_and_version() const;
    void print_help(string_view args) const;
    void print_options();
    void print_current_position(string_view arguments) const;

    void init_search_callbacks();

    static void print_compiler_info();

    static void start_file_logger(string_view arg);

    void load_tablebases(string_view path);

    void write_config_file(string_view arg) const;
    void read_config_file(string_view arg);

    void resize_transposition_table(const size_t sizeMB) override
    {
        searcher.context.resize_transposition_table(sizeMB);
    }

    void set_ponder(const bool shouldPonder) override
    {
        // the ponder flag is only ever turned on via the go options,
        // but it can be turned off by disabling this UCI option
        if (not shouldPonder)
            searcher.context.set_pondering(false);
    }

    search::Thread searcher;

    /* ----- UCI options ----- */

    // the same limit as Stockfish 11
    static constexpr auto MAX_THREADS = 512;

    uci::Action clearTT {
        "Clear Hash",
        [this] { searcher.context.clear_transposition_table(); },
        "Press to clear the transposition table."
    };

    uci::IntOption threads {
        "Threads", 1, MAX_THREADS, 1,
        "Number of searcher threads.",
        [this](const int numThreads) { searcher.context.set_num_threads(static_cast<size_t>(numThreads)); }
    };

    uci::IntOption moveOverhead {
        "Move Overhead", 0, 5000, 10,
        "Extra overhead time subtracted from search time (in ms). Increase this if engine loses on time."
    };

    uci::IntOption multiPV {
        "MultiPV", 1, static_cast<int>(chess::moves::MAX_MOVES), 1,
        "Number of best lines to search for and report."
    };

    uci::StringOption logFile {
        "Debug Log File", "<empty>",
        "If not empty, engine I/O will be mirrored to this file.",
        start_file_logger
    };

    uci::BoolOption prettyPrintMode {
        "Pretty Print",
        false,
        "When on, search output is pretty-printed instead of printed in UCI format.",
        [this]([[maybe_unused]] const bool usePretty) { init_search_callbacks(); }
    };

    uci::EnumOption<MoveFormat> moveFormat {
        "Move Format",
        MoveFormat::Algebraic,
        "Notation format used to display moves in pretty printing mode."
    };

    uci::BoolOption moveFormatUTF8PieceType {
        "Move Format UTF8",
        false,
        "When on, the algebraic & descriptive move formats use UTF8 glyphs for piece types."
    };

    uci::BoolOption sanitizePositions {
        "Sanitize Positions",
        false,
        "When on, the engine checks if the position is legal before setting it.",
        [this](const bool sanitize) { set_sanitize_positions(sanitize); }
    };

    uci::StringOption syzygyPath {
        "SyzygyPath", "<empty>",
        "Directories with Syzygy tablebase files, separated by : (or ; on Windows).",
        [this](const string_view path) { load_tablebases(path); }
    };

    // the same ranges & defaults as Stockfish
    uci::IntOption syzygyProbeDepth {
        "SyzygyProbeDepth", 1, 100, 1,
        "In positions with as many pieces as the largest tablebases, only probe with more than this much depth left."
    };

    uci::BoolOption syzygy50MoveRule {
        "Syzygy50MoveRule", true,
        "When on, tablebase wins & losses that the 50-move rule would turn into draws are scored as draws."
    };

    uci::IntOption syzygyProbeLimit {
        "SyzygyProbeLimit", 0, 7, 7,
        "Only probe the tablebases in positions with at most this many pieces."
    };

    uci::BoolOption showCurrLine {
        "UCI_ShowCurrLine", false,
        "When on, the engine shows the line it's currently calculating."
    };

    uci::BoolOption showRefutations {
        "UCI_ShowRefutations", false,
        "When on, the engine shows the move that refutes each root move other than the best move."
    };

    std::array<uci::Option*, 15uz> options {
        &clearTT, &threads, &moveOverhead, &multiPV, &logFile, &prettyPrintMode, &moveFormat, &moveFormatUTF8PieceType, &sanitizePositions,
        &syzygyPath, &syzygyProbeDepth, &syzygy50MoveRule, &syzygyProbeLimit, &showCurrLine, &showRefutations
    };

    std::array<EngineCommand, 10uz> customCommands {
        EngineCommand {
            .name   = "showpos",
            .action = [this](const string_view args) { print_current_position(args); },
            .description = "Prints the current position",
            .argsHelp    = "[utf8]" },
        EngineCommand {
            .name   = "makenull",
            .action = EngineCommand::void_cb([this] { make_null_move(); }),
            .description = "Play a null move on the internal board",
            .argsHelp    = { } },
        EngineCommand {
            .name   = "flip",
            .action = EngineCommand::void_cb([this] { color_flip(); }),
            .description = "Color-flip the current position",
            .argsHelp    = { } },
        EngineCommand {
            .name   = "options",
            .action = EngineCommand::void_cb([this] { print_options(); }),
            .description = "Dump current UCI option values",
            .argsHelp    = { } },
        EngineCommand {
            .name   = "perft",
            .action = [this](const string_view args) { run_perft(args); },
            .description = "Computes perft of the current position to the given depth",
            .argsHelp    = "<N> [json]" },
        EngineCommand {
            .name   = "bench",
            .action = [this](const string_view args) { run_bench(args); },
            .description = "Runs a search and reports total nodes and NPS",
            .argsHelp    = "[<depth>] [<epdPath>]" },
        EngineCommand {
            .name   = "compiler",
            .action = EngineCommand::void_cb([] { print_compiler_info(); }),
            .description = "Print compiler info",
            .argsHelp    = { } },
        EngineCommand {
            .name   = "writeconfig",
            .action = [this](const string_view args) { write_config_file(args); },
            .description = "Writes the engine's current state to a configuration file at the given path",
            .argsHelp    = "<path>" },
        EngineCommand {
            .name   = "readconfig",
            .action = [this](const string_view args) { read_config_file(args); },
            .description = "Loads engine state from a configuration file at the given path",
            .argsHelp    = "<path>" },
        EngineCommand {
            .name   = "help",
            .action = [this](const string_view args) { print_help(args); },
            .description = "Display this text",
            .argsHelp    = "[--no-logo]" }
    };
};

} // namespace ben_bot

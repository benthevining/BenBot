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
    This file defines the UCI @cite Meyer-Kahlen_2006 engine base class.
    @ingroup uci
 */

#pragma once

#include <array>
#include <atomic>
#include <cassert>
#include <functional>
#include <libchess/game/Position.hpp>
#include <libchess/uci/CommandParsing.hpp>
#include <libchess/uci/Options.hpp>
#include <libchess/uci/Printing.hpp>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace chess::uci {

using game::Position;
using std::string_view;

/** A UCI command that the engine can respond to.
    @ingroup uci
 */
struct EngineCommand final {
    /** Function type that is invoked when this command is executed. */
    using Callback = std::function<void(string_view)>;

    /** The name of the command.
        This is the token the user should type in the CLI to execute the command.
     */
    string_view name;

    /** Function object that will be called when the command is executed.
        This callback will receive the rest of the command line as its argument.
     */
    Callback action;

    /** Brief description of this command. This will be shown in the engine's help output. */
    string_view description;

    /** A brief string to provide some documentation for the command's arguments.
        This will be shown in the engine's help output.
        For example, if the command expects a single filepath argument, this help string
        might be ``<path>``.
     */
    string_view argsHelp;

    /** Wraps a callback taking no arguments into a ``Callback`` for a command. */
    [[nodiscard]] static auto void_cb(std::function<void()>&& func) -> Callback
    {
        return [callback = std::move(func)]([[maybe_unused]] const string_view args) {
            callback();
        };
    }
};

/** A base class for UCI @cite Meyer-Kahlen_2006 chess engines.

    This class provides handling of UCI command parsing, so that
    the engine implementation can focus purely on implementing
    evaluation and search. UCI printing is provided by the functions
    in the ``uci::printing`` namespace.

    To use this class, implement a derived class, then in your
    program's ``main()`` function, create an instance of your
    derived engine class and call its ``loop()`` method.

    @ingroup uci
 */
struct EngineBase {
    EngineBase() = default;

    virtual ~EngineBase();

    EngineBase(const EngineBase&)            = delete;
    EngineBase(EngineBase&&)                 = delete;
    EngineBase& operator=(const EngineBase&) = delete;
    EngineBase& operator=(EngineBase&&)      = delete;

    /** This must return the name of the engine.
        The returned string may optionally contain the engine's current version,
        such as ``BenBot 1.2.0``.
     */
    [[nodiscard]] virtual auto get_name() const -> std::string = 0;

    /** This must return the name of the engine's author. */
    [[nodiscard]] virtual auto get_author() const -> string_view = 0;

    /** This function will be called when the "isready" command is received,
        and may block while waiting for background tasks to complete. This
        function should be thread-safe.
     */
    virtual void wait() { }

    /** This function must return true if a search is currently in progress.
        This function should be thread-safe.
     */
    [[nodiscard]] virtual auto is_searching() const noexcept -> bool = 0;

    /** This function will be called when the "ucinewgame" command is received.
        Since GUIs aren't required to send "ucinewgame", it's also called before
        handling the first command if that command isn't "ucinewgame".
        This should flush any game-specific data structures such as hash tables,
        transposition table, etc. ``wait()`` will be called after this, before
        the next search begins.

        @param firstCall True if this is the first time ``new_game()`` has been
        called.
     */
    virtual void new_game([[maybe_unused]] bool firstCall) { }

    /** This function is called when the search should be exited. */
    virtual void abort_search() { }

    /** This function is called when the "ponderhit" command is received.
        This means that the engine was told to ponder on the same move the user has played.
        The engine should continue searching but switch from pondering to normal search.
     */
    virtual void ponder_hit() { }

    /** Sets the engine's current position. */
    void set_position(const Position& pos)
    {
        position = pos;
        position_changed(pos);
    }

    /** Returns the engine's current position. */
    [[nodiscard]] auto get_position() const -> const Position& { return position; }

    /** Called when the "go" command is received. The engine should begin searching. After
        this function has been called, the engine should print to stdout a line of the form
        "bestmove <from><to>".
     */
    virtual void go([[maybe_unused]] const GoCommandOptions& opts) = 0;

    /** Handles a UCI command.
        Typically you will not call this directly, you'll just invoke ``loop()``, but this
        method can be used to manually invoke UCI commands if needed.

        @see loop()
     */
    void handle_command(string_view command);

    /** Runs the engine's event loop.
        This function blocks while reading from stdin. The calling thread becomes the
        engine's "main thread".

        @see handle_command()
     */
    void loop();

    /** Called when the user send a "register" command.
        The engine may simply do nothing if it does not require registration.
     */
    virtual void handle_registration([[maybe_unused]] const RegisterOptions& opts) { }

    /** Typedef for a view of a list of engine commands. */
    using CommandList = std::span<const EngineCommand>;

    /** Returns the engine's list of supported standard UCI commands. */
    [[nodiscard]] auto get_standard_uci_commands() const noexcept -> CommandList
    {
        return standardUCICommands;
    }

    /** Subclasses should overload this to return their custom UCI commands. */
    [[nodiscard]] virtual auto get_custom_uci_commands() const noexcept -> CommandList
    {
        return { };
    }

    /** Typedef for a view of a list of engine options. */
    using OptionList = std::span<Option*>;

    /** Subclasses should overload this to return their custom UCI options. */
    [[nodiscard]] virtual auto get_custom_uci_options() noexcept -> OptionList
    {
        return { };
    }

    /** Returns the engine's list of supported standard UCI commands. */
    [[nodiscard]] auto get_standard_uci_options() noexcept -> OptionList
    {
        return standardUCIOptions;
    }

    /** Returns true if the engine's debugging mode is active. */
    [[nodiscard]] auto is_debug_mode() const noexcept -> bool
    {
        return debugMode.load(std::memory_order_relaxed);
    }

    /** Sets the engine's debugging mode. */
    void set_debug_mode(const bool shouldDebug) noexcept
    {
        debugMode.store(shouldDebug, std::memory_order_relaxed);
    }

    /** Tells the base class whether to sanitize incoming positions when processing
        the ``position`` command.
        When sanitizing is on, after evaluating each ``position`` command, the engine
        performs some basic checks to determine if the position is illegal, and if so,
        prints a diagnostic message and reverts the internal board to the previous
        position.
     */
    void set_sanitize_positions(const bool shouldSanitize) noexcept
    {
        sanitizeIncomingPositions.store(shouldSanitize, std::memory_order_release);
    }

    /** Subclasses should implement this to resize their transposition table. */
    virtual void resize_transposition_table([[maybe_unused]] const size_t sizeMB) { }

    /** Subclasses can implement this to be informed when the ponder parameter changes. */
    virtual void set_ponder([[maybe_unused]] const bool shouldPonder) { }

    //// @name Standard UCI options
    /// @{

    /** Standard UCI option for hash size. */
    IntOption opt_Hash {
        "Hash",
        1, 2048, 16,
        "Sets the transposition table size (in MB).",
        [this](const int sizeMB) {
            assert(sizeMB >= 0);
            resize_transposition_table(static_cast<size_t>(sizeMB));
        }
    };

    /** Standard UCI option for pondering.
        The engine doesn't start pondering on its own without explicitly being told to
        via another ``go`` command; this option is needed to inform the GUI that the engine
        supports pondering, and also gives the engine the opportunity to adjust its time
        management algorithm when pondering is enabled.
     */
    BoolOption opt_Ponder {
        "Ponder",
        false,
        "Controls whether pondering is allowed.",
        [this](const bool shouldPonder) { set_ponder(shouldPonder); }
    };

    /** Standard UCI option for Chess960.
        When this is on, castling moves are printed as the king capturing its own rook
        (such as ``e1h1``), as the UCI protocol requires for Chess960. Castling moves are
        parsed correctly in either form, regardless of this option. Chess960 positions
        are always supported (for example, from a Shredder-FEN or X-FEN string), regardless
        of this option.

        @see printing::set_chess960()
     */
    BoolOption opt_UCI_Chess960 {
        "UCI_Chess960",
        false,
        "Print castling moves as king-takes-rook, for Chess960.",
        [](const bool chess960) { printing::set_chess960(chess960); }
    };

    /// @}

protected:
    /** Subclasses can implement this to be informed when the position has changed. */
    virtual void position_changed([[maybe_unused]] const Position& pos) { }

    std::array<EngineCommand, 11uz> standardUCICommands {
        EngineCommand {
            .name   = "uci",
            .action = EngineCommand::void_cb([this] { respond_to_uci(); }),
            .description = "Initialize UCI communication",
            .argsHelp    = { } },
        EngineCommand {
            .name   = "isready",
            .action = EngineCommand::void_cb([this] { respond_to_isready(); }),
            .description = "Wait for engine to complete background tasks",
            .argsHelp    = { } },
        EngineCommand {
            .name   = "ucinewgame",
            .action = EngineCommand::void_cb([this] { respond_to_newgame(); }),
            .description = "Initialize a new game",
            .argsHelp    = { } },
        EngineCommand {
            .name   = "quit",
            .action = EngineCommand::void_cb([this] { handle_quit(); }),
            .description = "Exit the engine as quickly as possible",
            .argsHelp    = { } },
        EngineCommand {
            .name   = "stop",
            .action = EngineCommand::void_cb([this] { abort_search(); }),
            .description = "Abort the current search, if any",
            .argsHelp    = { } },
        EngineCommand {
            .name   = "ponderhit",
            .action = EngineCommand::void_cb([this] { ponder_hit(); }),
            .description = "Indicate that the user played the ponder move",
            .argsHelp    = { } },
        EngineCommand {
            .name   = "position",
            .action = [this](const string_view args) { handle_setpos(args); },
            .description = "Set the position on the engine's internal board",
            .argsHelp    = "[startpos|fen <fen>] [moves <move...>]" },
        EngineCommand {
            .name   = "go",
            .action = [this](const string_view args) { handle_go(args); },
            .description = "Start a search",
            .argsHelp    = { } },
        EngineCommand {
            .name   = "setoption",
            .action = [this](const string_view args) { handle_setoption(args); },
            .description = "Set UCI option values",
            .argsHelp    = "[name <name>] [value <value>]" },
        EngineCommand {
            .name   = "debug",
            .action = [this](const string_view args) noexcept { set_debug_mode(args == "on"); },
            .description = "Enable/disable engine debug mode",
            .argsHelp    = "[on|off]" },
        EngineCommand {
            .name   = "register",
            .action = [this](const string_view args) {
                handle_registration(parse_register_options(args));
            },
            .description = "Handle license registration",
            .argsHelp    = { } }
    };

    std::array<Option*, 3uz> standardUCIOptions {
        &opt_Hash, &opt_Ponder, &opt_UCI_Chess960
    };

private:
    void respond_to_uci();
    void respond_to_isready();
    void respond_to_newgame();
    void handle_quit();
    void handle_setpos(string_view arguments);
    void handle_setoption(string_view arguments);
    void handle_go(string_view arguments);

    static_assert(
        std::atomic_bool::is_always_lock_free,
        "Platform doesn't support lock-free atomic operations");

    Position position;

    std::atomic_bool shouldExit { false }; // used as flag for exiting the loop() function
    std::atomic_bool initialized { false };
    std::atomic_bool debugMode { false };
    std::atomic_bool sanitizeIncomingPositions { false };
};

} // namespace chess::uci

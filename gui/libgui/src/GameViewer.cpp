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
#include <algorithm>
#include <cstddef> // IWYU pragma: keep - for size_t
#include <filesystem>
#include <format>
#include <imgui.h>
#include <imgui_stdlib.h>
#include <libbenbot/engine/Engine.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/game/Result.hpp>
#include <libchess/notation/MoveFormats.hpp>
#include <libchess/notation/PGN.hpp>
#include <libgui/ChessboardWidget.hpp>
#include <libgui/ErrorPopup.hpp>
#include <libgui/FileDialogContext.hpp>
#include <libgui/GameViewer.hpp>
#include <libgui/PieceTextures.hpp>
#include <libutil/Console.hpp>
#include <libutil/Files.hpp>
#include <libutil/Strings.hpp>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace ben_bot::gui {

using chess::notation::GameRecord;
using chess::notation::MoveFormat;
using chess::notation::NAG;
using std::filesystem::path;
using std::size_t;
using std::string;
using std::string_view;
using Pointer = GameRecord::Pointer;

namespace {
    // loading a different game invalidates the focused move
    void set_game(
        GameViewerState& state, GameRecord&& game)
    {
        state.game        = std::move(game);
        state.focusedMove = Pointer::start();
    }

    void show_pgn_load_dialog(
        GameViewerState& state)
    {
        state.pgnLoadSave.load_file(
            [&state](const path& file) {
                auto& error = state.pgnFileError;

                [[maybe_unused]] const auto result
                    = util::files::load(file)
                          .and_then(chess::notation::from_pgn)
                          .transform([&state, &error](GameRecord&& loaded) {
                              set_game(state, std::move(loaded));
                              return error.set_success();
                          })
                          .transform_error([&error](string&& message) {
                              return error.set_error(std::move(message));
                          });
            });
    }

    void show_pgn_save_dialog(
        const GameRecord& game, FileDialogContext& chooser, ErrorPopup& error)
    {
        chooser.save_file(
            [&game, &error](const path& file) {
                [[maybe_unused]] const auto result
                    = util::files::overwrite(file, to_pgn(game))
                          .transform([&error] {
                              return error.set_success();
                          })
                          .transform_error([&error](string&& message) {
                              return error.set_error(std::move(message));
                          });
            });
    }

    void render_load_save_buttons(
        GameViewerState& state, const bool showTooltips)
    {
        const ScopedGroup group;

        if (ImGui::Button("Load"))
            show_pgn_load_dialog(state);

        if (showTooltips)
            ImGui::SetItemTooltip("Load a game from a PGN file");

        ImGui::SameLine();

        if (ImGui::Button("Save"))
            show_pgn_save_dialog(state.game, state.pgnLoadSave, state.pgnFileError);

        if (showTooltips)
            ImGui::SetItemTooltip("Save game to a PGN file");

        state.pgnFileError.render();
    }

    void render_new_game_button(
        GameViewerState& state, const Position& boardEditorPos, const bool showTooltips)
    {
        if (ImGui::Button("New game"))
            set_game(state, GameRecord::from_starting_position(boardEditorPos));

        if (showTooltips)
            ImGui::SetItemTooltip("Start a new PGN game");
    }

    void render_raw_pgn_text(
        GameViewerState& state)
    {
        if (not ImGui::CollapsingHeader("PGN text"))
            return;

        auto& error = state.pgnParseError;

        auto inputBuf = to_pgn(state.game);

        if (ImGui::InputTextMultiline("##PGN", &inputBuf)) {
            [[maybe_unused]] const auto result
                = chess::notation::from_pgn(inputBuf)
                      .transform([&state, &error](GameRecord&& parsed) {
                          state.game = std::move(parsed);

                          // keep the focused move while editing the text, if it still exists
                          if (not state.focusedMove.is_valid(state.game))
                              state.focusedMove = Pointer::start();

                          return error.set_success();
                      })
                      .transform_error([&error](string&& message) {
                          return error.set_error(std::move(message));
                      });
        }

        error.render();
    }

    void render_metadata_tags(
        GameRecord& game)
    {
        if (not ImGui::CollapsingHeader("Metadata"))
            return;

        const ScopedGroup group;

        // TODO: add/delete tags
        // TODO: special handling for 7-tag roster, Position/Setup keys

        for (auto& [key, value] : game.metadata) {
            ImGui::InputText(
                key.c_str(), &value, InputTextFlags);
        }
    }

    [[nodiscard]] auto is_ascii(const string_view text) -> bool
    {
        static constexpr auto MaxASCII = 127;

        return std::ranges::all_of(text, [](const char character) {
            return static_cast<unsigned char>(character) <= MaxASCII;
        });
    }

    // the default font only has glyphs for ASCII, so only ASCII NAG glyphs are appended
    [[nodiscard]] auto format_move_label(
        const MoveFormat format, const Position& position, const GameRecord::Move& move)
        -> string
    {
        auto label = format_move(format, position, move.move);

        for (const auto nag : move.nags) {
            if (const auto glyph = chess::notation::format_nag(nag);
                is_ascii(glyph))
                label.append(glyph);
        }

        return label;
    }

    [[nodiscard]] auto describe_nag(const NAG nag) -> string
    {
        switch (nag) {
            using enum NAG;

            case Null                  : return "Null annotation";
            case Good                  : return "Good move";
            case Brilliant             : return "Brilliant move";
            case Inaccuracy            : return "Mistake";
            case Blunder               : return "Blunder";
            case Interesting           : return "Interesting move";
            case Dubious               : return "Dubious move";
            case Forced                : return "Only move";
            case Drawish               : return "Equal position";
            case Unclear               : return "Unclear position";
            case WhiteSlightAdvantage  : return "White is slightly better";
            case WhiteModerateAdvantage: return "White is better";
            case WhiteDecisiveAdvantage: return "White is winning";
            case WhiteCrushingAdvantage: return "White is crushing";
            case BlackSlightAdvantage  : return "Black is slightly better";
            case BlackModerateAdvantage: return "Black is better";
            case BlackDecisiveAdvantage: return "Black is winning";
            case BlackCrushingAdvantage: return "Black is crushing";
            case WhiteZugzwang         : return "White is in zugzwang";
            case BlackZugzwang         : return "Black is in zugzwang";
            case WhiteInitiative       : return "White has the initiative";
            case BlackInitiative       : return "Black has the initiative";

            default: return std::format("NAG ${}", std::to_underlying(nag));
        }
    }

    [[nodiscard]] auto format_result(const chess::game::Result result) -> string_view
    {
        switch (result) {
            using enum chess::game::Result;

            case WhiteWon: return "1-0";
            case BlackWon: return "0-1";

            default  : [[fallthrough]];
            case Draw: return "1/2-1/2";
        }
    }

    // "3." for White's move, "3..." for Black's
    [[nodiscard]] auto format_move_number(
        const Position& positionBeforeMove) -> string
    {
        return std::format(
            "{}{}",
            positionBeforeMove.fullMoveCounter,
            positionBeforeMove.is_white_to_move() ? "." : "...");
    }

    void DisabledText(const string_view text)
    {
        ImGui::PushStyleColor(
            ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));

        UnformattedText(text);

        ImGui::PopStyleColor();
    }

    void WrappedText(const string_view text)
    {
        ImGui::PushTextWrapPos(0.f);

        UnformattedText(text);

        ImGui::PopTextWrapPos();
    }

    struct [[nodiscard]] ScopedIndent final {
        ScopedIndent() { ImGui::Indent(); }
        ~ScopedIndent() { ImGui::Unindent(); }

        ScopedIndent(const ScopedIndent&)            = delete;
        ScopedIndent& operator=(const ScopedIndent&) = delete;
        ScopedIndent(ScopedIndent&&)                 = delete;
        ScopedIndent& operator=(ScopedIndent&&)      = delete;
    };

    /* Renders the move list, Lichess-style: the main line is laid out in numbered rows,
       with White's & Black's moves in two columns. When a main line move has a comment
       or variations, the row is broken & they're shown below it, indented, with each
       variation's moves flowing inline. Nested variations are indented further.

       Each move is a selectable that focuses the point just after that move.
     */
    class [[nodiscard]] MoveListRenderer final {
    public:
        MoveListRenderer(
            const GameRecord& game_, const Pointer& focused_,
            const MoveFormat format_, const bool scrollToFocused_)
            : game { game_ }
            , focused { focused_ }
            , format { format_ }
            , scrollToFocused { scrollToFocused_ }
        {
        }

        // returns the point after the move that was clicked, if any
        [[nodiscard]] auto render() -> std::optional<Pointer>
        {
            render_main_line();

            return clicked;
        }

    private:
        void render_main_line()
        {
            const auto rowStartX = ImGui::GetCursorPosX();

            const auto numberWidth = ImGui::CalcTextSize("0000.").x;

            const auto moveWidth = std::max(
                (ImGui::GetContentRegionAvail().x - numberWidth) * 0.5f,
                ImGui::CalcTextSize("Qa1xa1+!?").x);

            const auto whiteColumnX = rowStartX + numberWidth;
            const auto blackColumnX = whiteColumnX + moveWidth;

            auto position = game.get_starting_position();
            auto pointer  = Pointer::start();

            // true after rendering a White move, until the row is finished
            bool rowIsOpen { false };

            for (const auto& move : game.moves.moves) {
                const auto afterMove = pointer.next(game).value();

                const auto label = format_move_label(format, position, move);

                if (position.is_white_to_move()) {
                    UnformattedText(std::format("{}.", position.fullMoveCounter));

                    ImGui::SameLine(whiteColumnX);

                    render_move(label, afterMove, moveWidth);

                    rowIsOpen = true;
                } else {
                    // Black's move starts a new row if the game started with Black to move,
                    // or if White's move was followed by a comment or variations
                    if (not rowIsOpen) {
                        UnformattedText(std::format("{}.", position.fullMoveCounter));

                        ImGui::SameLine(whiteColumnX);

                        DisabledText("...");
                    }

                    ImGui::SameLine(blackColumnX);

                    render_move(label, afterMove, moveWidth);

                    rowIsOpen = false;
                }

                if (not move.comment.empty() or not move.variations.empty()) {
                    if (rowIsOpen) {
                        ImGui::SameLine(blackColumnX);

                        DisabledText("...");

                        rowIsOpen = false;
                    }

                    const ScopedIndent indent;

                    render_annotations(move, afterMove, position);
                }

                position.make_move(move.move);

                pointer = afterMove;
            }

            if (game.result.has_value())
                UnformattedText(format_result(*game.result));
        }

        // renders a move's comment & variations, each starting on a new line
        void render_annotations(
            const GameRecord::Move& move, const Pointer& afterMove, const Position& positionBeforeMove)
        {
            if (not move.comment.empty()) {
                ImGui::PushStyleColor(
                    ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));

                WrappedText(move.comment);

                ImGui::PopStyleColor();
            }

            for (auto idx { 0uz }; idx < move.variations.size(); ++idx) {
                if (const auto variationStart = afterMove.enter_move_variation(game, idx))
                    render_variation(*variationStart, positionBeforeMove);
            }
        }

        // firstMove is the point after the variation's first move,
        // & position is the position before it
        void render_variation(
            const Pointer& firstMove, Position position)
        {
            const ScopedIndent indent;

            const auto& line = firstMove.get_line(game);

            auto pointer = firstMove;

            lineHasItems = false;

            // true for the first move, & the first move after a comment or nested variation
            bool needsMoveNumber { true };

            for (auto idx { 0uz }; idx < line.moves.size(); ++idx) {
                const auto& move = line.moves[idx];

                if (idx > 0uz)
                    pointer = pointer.next(game).value();

                if (needsMoveNumber or position.is_white_to_move()) {
                    const auto number = format_move_number(position);

                    place_inline(ImGui::CalcTextSize(number.c_str()).x);

                    DisabledText(number);
                }

                needsMoveNumber = false;

                const auto label = format_move_label(format, position, move);

                const auto labelWidth = ImGui::CalcTextSize(label.c_str()).x;

                place_inline(labelWidth);

                render_move(label, pointer, labelWidth);

                if (not move.comment.empty() or not move.variations.empty()) {
                    lineHasItems = false;

                    render_annotations(move, pointer, position);

                    lineHasItems    = false;
                    needsMoveNumber = true;
                }

                position.make_move(move.move);
            }

            // whatever comes after this variation starts on a new line
            lineHasItems = false;
        }

        // positions the cursor for the next inline item of the given width,
        // wrapping to a new line if it doesn't fit on the current one
        void place_inline(const float width)
        {
            if (lineHasItems) {
                ImGui::SameLine();

                if (ImGui::GetContentRegionAvail().x < width)
                    ImGui::NewLine();
            }

            lineHasItems = true;
        }

        void render_move(
            const string& label, const Pointer& afterMove, const float width)
        {
            const bool isFocused = afterMove == focused;

            ImGui::PushID(nextID++);

            if (ImGui::Selectable(label.c_str(), isFocused, ImGuiSelectableFlags_None, { width, 0.f }))
                clicked = afterMove;

            ImGui::PopID();

            if (isFocused and scrollToFocused)
                ImGui::SetScrollHereY();
        }

        const GameRecord& game;
        const Pointer&    focused;

        MoveFormat format;

        bool scrollToFocused;

        std::optional<Pointer> clicked;

        bool lineHasItems { false };

        int nextID { 0 };
    };

    void render_move_list(
        GameViewerState& state, const Engine& engine)
    {
        if (not ImGui::CollapsingHeader("Move list", ImGuiTreeNodeFlags_DefaultOpen))
            return;

        static constexpr auto DefaultHeightInLines = 12.f;

        if (ImGui::BeginChild("MoveList",
                { 0.f, ImGui::GetTextLineHeightWithSpacing() * DefaultHeightInLines },
                ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY)) {
            MoveListRenderer renderer {
                state.game, state.focusedMove,
                engine.get_pretty_print_move_format(),
                state.scrollToFocusedMove
            };

            if (const auto clicked = renderer.render())
                state.focusedMove = *clicked;
        }

        ImGui::EndChild();

        state.scrollToFocusedMove = false;
    }

    void render_navigation_buttons(
        GameViewerState& state, const bool showTooltips)
    {
        const auto& game = state.game;

        const auto focus = [&state](const std::optional<Pointer>& pointer) {
            if (pointer.has_value()) {
                state.focusedMove         = *pointer;
                state.scrollToFocusedMove = true;
            }
        };

        {
            const ScopedGroup group;

            ImGui::BeginDisabled(state.focusedMove.is_start());

            if (ImGui::Button("<<"))
                focus(Pointer::start());

            if (showTooltips)
                ImGui::SetItemTooltip("Go to the start of the game (Home)");

            ImGui::SameLine();

            if (ImGui::ArrowButton("##previous", ImGuiDir_Left))
                focus(state.focusedMove.previous());

            if (showTooltips)
                ImGui::SetItemTooltip("Go back one move (left arrow)");

            ImGui::EndDisabled();

            ImGui::SameLine();

            ImGui::BeginDisabled(state.focusedMove.get_next_move(game) == nullptr);

            if (ImGui::ArrowButton("##next", ImGuiDir_Right))
                focus(state.focusedMove.next(game));

            if (showTooltips)
                ImGui::SetItemTooltip("Go forward one move (right arrow)");

            ImGui::SameLine();

            if (ImGui::Button(">>"))
                focus(state.focusedMove.line_end(game));

            if (showTooltips)
                ImGui::SetItemTooltip("Go to the end of the current line (End)");

            ImGui::EndDisabled();

            ImGui::SameLine();

            ImGui::BeginDisabled(state.focusedMove.is_main_line());

            if (ImGui::Button("Exit variation"))
                focus(state.focusedMove.exit_variation());

            if (showTooltips)
                ImGui::SetItemTooltip("Go back to where the current variation branches off (up arrow)");

            ImGui::EndDisabled();
        }

        // keyboard shortcuts work while any part of the game viewer window is focused,
        // unless a text field is being edited
        if (not ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)
            or ImGui::GetIO().WantTextInput)
            return;

        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
            focus(state.focusedMove.previous());
        else if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
            focus(state.focusedMove.next(game));
        else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, false))
            focus(state.focusedMove.exit_variation());
        else if (ImGui::IsKeyPressed(ImGuiKey_Home, false))
            focus(Pointer::start());
        else if (ImGui::IsKeyPressed(ImGuiKey_End, false))
            focus(state.focusedMove.line_end(game));
    }

    // shows the focused move along with its NAGs & comment
    void render_focused_move_info(
        const GameRecord& game, const Pointer& focused, const Engine& engine)
    {
        const auto* move = focused.get_move(game);

        if (move == nullptr) {
            DisabledText("Starting position");
            return;
        }

        const auto positionBeforeMove = focused.previous()->get_position(game);

        UnformattedText(
            std::format(
                "{} {}",
                format_move_number(positionBeforeMove),
                format_move_label(
                    engine.get_pretty_print_move_format(), positionBeforeMove, *move)));

        if (not focused.is_main_line()) {
            ImGui::SameLine();

            DisabledText("(variation)");
        }

        for (const auto nag : move->nags) {
            const auto glyph = chess::notation::format_nag(nag);

            if (glyph.empty() or not is_ascii(glyph))
                UnformattedText(describe_nag(nag));
            else
                UnformattedText(std::format("{}  {}", glyph, describe_nag(nag)));
        }

        if (not move->comment.empty())
            WrappedText(move->comment);
    }

    void render_board(
        const GameRecord& game, const Pointer& focused, const PieceTextures& pieceTextures)
    {
        if (not ImGui::CollapsingHeader("Board"))
            return;

        // the chessboard fills the available region, so give it a square child window
        const auto size = ImGui::GetContentRegionAvail().x;

        if (ImGui::BeginChild("Board", { size, size }, ImGuiChildFlags_None,
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            render_chessboard(
                focused.get_position(game), pieceTextures);
        }

        ImGui::EndChild();
    }
} // namespace

void render_game_viewer(
    GameViewerState&     state,
    const Engine&        engine,
    const Position&      boardEditorPos,
    const PieceTextures& pieceTextures,
    const bool           showTooltips)
{
    if (ImGui::Begin("Game")) {
        render_load_save_buttons(
            state, showTooltips);

        render_new_game_button(
            state, boardEditorPos, showTooltips);

        render_raw_pgn_text(
            state);

        ImGui::Separator();

        render_metadata_tags(
            state.game);

        ImGui::Separator();

        render_board(
            state.game, state.focusedMove, pieceTextures);

        render_navigation_buttons(
            state, showTooltips);

        render_focused_move_info(
            state.game, state.focusedMove, engine);

        ImGui::Separator();

        render_move_list(
            state, engine);
    }

    ImGui::End();
}

using nlohmann::json;

inline constexpr string_view TAG_PGN { "pgn" };
inline constexpr string_view TAG_FOCUSED_MOVE { "focused_move" };
inline constexpr string_view TAG_PATH { "path" };
inline constexpr string_view TAG_PLY { "ply" };

namespace {
    [[nodiscard]] auto focused_move_to_json(const Pointer& pointer) -> json
    {
        auto branches = json::array();

        for (const auto& branch : pointer.get_path())
            branches.push_back({ branch.moveIndex, branch.variationIndex });

        json data;

        data[TAG_PATH] = std::move(branches);
        data[TAG_PLY]  = pointer.get_ply_in_line();

        return data;
    }

    // rebuilds a pointer by navigating along the saved path
    // returns nullopt if the path doesn't exist in the game
    [[nodiscard]] auto focused_move_from_json(
        const GameRecord& game, const json& data)
        -> std::optional<Pointer>
    {
        auto pointer = Pointer::start();

        const auto walk_to = [&game, &pointer](const size_t plyInLine) {
            while (pointer.get_ply_in_line() < plyInLine) {
                const auto next = pointer.next(game);

                if (not next.has_value())
                    return false;

                pointer = *next;
            }

            return pointer.get_ply_in_line() == plyInLine;
        };

        for (const auto& branch : data.at(TAG_PATH)) {
            const auto moveIndex      = branch.at(0).get<size_t>();
            const auto variationIndex = branch.at(1).get<size_t>();

            if (not walk_to(moveIndex + 1uz))
                return std::nullopt;

            const auto variation = pointer.enter_move_variation(game, variationIndex);

            if (not variation.has_value())
                return std::nullopt;

            pointer = *variation;
        }

        if (not walk_to(data.at(TAG_PLY).get<size_t>()))
            return std::nullopt;

        return pointer;
    }
} // namespace

auto GameViewerState::to_string() const -> string
{
    json data;

    data[TAG_PGN] = to_pgn(game);

    data[TAG_FOCUSED_MOVE] = focused_move_to_json(focusedMove);

    return data.dump();
}

auto GameViewerState::from_string(const string_view str) -> GameViewerState
{
    const auto parsed = json::parse(str);

    GameViewerState state;

    [[maybe_unused]] const auto result
        = chess::notation::from_pgn(
            parsed.at(TAG_PGN).get<string_view>())
              .transform([&state](GameRecord&& loaded) {
                  state.game = std::move(loaded);
                  return std::monostate { };
              })
              .transform_error(util::print_error);

    if (parsed.contains(TAG_FOCUSED_MOVE)) {
        try {
            state.focusedMove = focused_move_from_json(
                state.game, parsed.at(TAG_FOCUSED_MOVE))
                                    .value_or(Pointer::start());
        } catch (const json::exception&) {
            state.focusedMove = Pointer::start();
        }
    }

    return state;
}

} // namespace ben_bot::gui

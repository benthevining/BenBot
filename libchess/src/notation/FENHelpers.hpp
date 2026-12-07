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

// This file provides functions common to FEN and EPD handling

#pragma once

#include <expected>
#include <libchess/board/Square.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace chess::game {
struct Position;
} // namespace chess::game

namespace chess::notation::fen_helpers {

using board::Square;
using game::Position;
using std::string;
using std::string_view;

void write_piece_positions(
    const Position& position,
    string&         output);

// writes KQkq-style castling rights if the castling is compatible with standard chess,
// otherwise writes Shredder-FEN-style rook files (such as HAha)
void write_castling_rights(
    const Position& position,
    string&         output);

void write_en_passant_target_square(
    std::optional<Square> targetSquare,
    string&               output);

[[nodiscard]] auto parse_piece_positions(
    string_view fenFragment, Position& position)
    -> std::expected<void, string>;

[[nodiscard]] auto parse_side_to_move(
    string_view fenFragment, Position& position)
    -> std::expected<void, string>;

// accepts standard KQkq, X-FEN (where K & Q refer to the outermost rook on that side of
// the king) & Shredder-FEN (rook file letters, such as HAha). The piece positions must
// have already been parsed
void parse_castling_rights(
    string_view fenFragment, Position& position);

void parse_en_passant_target_square(
    string_view fenFragment, Position& position);

} // namespace chess::notation::fen_helpers

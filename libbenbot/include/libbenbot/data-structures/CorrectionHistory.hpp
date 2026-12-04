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
    This file defines the correction history tables.
    @ingroup benbot_data_structures
 */

#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef> // IWYU pragma: keep - for size_t
#include <cstdint>
#include <libchess/game/Position.hpp>

namespace ben_bot {

/** This structure stores how far off the static evaluation has been in
    positions with each pawn structure.

    After a node is searched, the difference between the search's score and the
    node's static eval is averaged into the entry for the side to move and the
    position's pawn hash, giving deeper searches more weight. The search then adds
    the entry to the static evals of positions with the same pawns, so that pawn
    structures that the eval keeps misjudging are corrected for.

    @ingroup benbot_data_structures
 */
struct CorrectionHistory final {
    using Hash = chess::game::Position::Hash;

    /** The number of entries for each side.
        This must be a power of 2.
     */
    static constexpr auto SIZE { 16384uz };

    static_assert(std::has_single_bit(SIZE));

    /** The entries are stored in fractions of a centipawn, with this many to a centipawn. */
    static constexpr auto GRAIN { 256 };

    /** The largest correction, in centipawns, either way. */
    static constexpr auto MAX_CORRECTION { 64 };

    /** The most weight (out of ``WEIGHT_SCALE``) that one update can have. */
    static constexpr auto MAX_WEIGHT { 16 };

    /** The total weight that an update's weight is out of. */
    static constexpr auto WEIGHT_SCALE { 256 };

    /** Clears all the stored corrections. */
    void clear() noexcept { entries = { }; }

    /** Averages the difference between a search's score and the uncorrected
        static eval into the given position's entry.

        @param whiteToMove The side to move in the position.
        @param pawnHash The position's pawn hash.
        @param difference The search's score minus the uncorrected static eval.
        @param depth The depth of the search. Deeper searches get more weight,
        up to ``MAX_WEIGHT``.
     */
    void update(
        const bool whiteToMove, const Hash pawnHash, const int difference, const int depth) noexcept
    {
        static constexpr auto MAX_ENTRY { GRAIN * MAX_CORRECTION };

        auto& entry = get_ref(whiteToMove, pawnHash);

        const auto weight = std::clamp(depth + 1, 1, MAX_WEIGHT);

        const auto target = std::clamp(difference, -MAX_CORRECTION, MAX_CORRECTION) * GRAIN;

        const auto averaged = ((entry * (WEIGHT_SCALE - weight)) + (target * weight)) / WEIGHT_SCALE;

        entry = static_cast<Entry>(std::clamp(averaged, -MAX_ENTRY, MAX_ENTRY));
    }

    /** Returns the correction for the given position, in centipawns.
        This is always within ``[-MAX_CORRECTION, MAX_CORRECTION]``.
     */
    [[nodiscard]] auto get(const bool whiteToMove, const Hash pawnHash) const noexcept -> int
    {
        return get_fine(whiteToMove, pawnHash) / GRAIN;
    }

    /** Returns the correction for the given position, in fractions of a centipawn
        (with ``GRAIN`` to a centipawn), so that several tables' corrections can be
        weighted & summed without rounding each one first.
     */
    [[nodiscard]] auto get_fine(const bool whiteToMove, const Hash pawnHash) const noexcept -> int
    {
        return entries[whiteToMove ? 1uz : 0uz][index(pawnHash)];
    }

private:
    using Entry = std::int16_t;

    static_assert(GRAIN * MAX_CORRECTION <= INT16_MAX);

    [[nodiscard]] static constexpr auto index(const Hash pawnHash) noexcept -> std::size_t
    {
        return static_cast<std::size_t>(pawnHash & (SIZE - 1uz));
    }

    [[nodiscard]] auto get_ref(const bool whiteToMove, const Hash pawnHash) noexcept -> Entry&
    {
        return entries[whiteToMove ? 1uz : 0uz][index(pawnHash)];
    }

    std::array<std::array<Entry, SIZE>, 2uz> entries { };
};

/** The correction histories that the search adds to its static evals: one indexed
    by the pawn hash, & one for each side's non-pawn pieces (indexed by that side's
    non-pawn hash). Each table is updated with the same difference, & the non-pawn
    tables count for a quarter each in the total, so that the total correction stays
    about the size of a single table's.

    @see CorrectionHistory

    @ingroup benbot_data_structures
 */
struct CorrectionHistories final {
    using Position = chess::game::Position;

    /** Clears all three tables. */
    void clear() noexcept
    {
        pawns.clear();
        whiteNonPawns.clear();
        blackNonPawns.clear();
    }

    /** Averages the difference between a search's score and the uncorrected
        static eval into each table's entry for the given position.

        @see CorrectionHistory::update()
     */
    void update(const Position& position, const int difference, const int depth) noexcept
    {
        const bool whiteToMove = position.is_white_to_move();

        pawns.update(whiteToMove, position.pawnHash, difference, depth);
        whiteNonPawns.update(whiteToMove, position.whiteNonPawnHash, difference, depth);
        blackNonPawns.update(whiteToMove, position.blackNonPawnHash, difference, depth);
    }

    /** Returns the total correction for the given position, in centipawns. */
    [[nodiscard]] auto get(const Position& position) const noexcept -> int
    {
        const bool whiteToMove = position.is_white_to_move();

        const auto total = (4 * pawns.get_fine(whiteToMove, position.pawnHash))
                         + whiteNonPawns.get_fine(whiteToMove, position.whiteNonPawnHash)
                         + blackNonPawns.get_fine(whiteToMove, position.blackNonPawnHash);

        return total / (4 * CorrectionHistory::GRAIN);
    }

    /** The table indexed by the pawn hash. */
    CorrectionHistory pawns;

    /** The table indexed by White's non-pawn hash. */
    CorrectionHistory whiteNonPawns;

    /** The table indexed by Black's non-pawn hash. */
    CorrectionHistory blackNonPawns;
};

} // namespace ben_bot

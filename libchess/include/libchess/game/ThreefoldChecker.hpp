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
    This file defines the ThreefoldChecker class.
    @ingroup game
 */

#pragma once

#include <algorithm>
#include <array>
#include <cstddef> // IWYU pragma: keep - for size_t
#include <cstdint> // IWYU pragma: keep - for std::uint64_t
#include <span>
#include <utility>

namespace chess::game {

/** This struct keeps a history of Zobrist hash values to detect threefold repetitions.
    @ingroup game
 */
struct ThreefoldChecker final {
    using HashValue = std::uint64_t;

    ThreefoldChecker() = default;

    /// @name Copying
    /// Copying only copies the hash values in use. Every Position has one of these, & the
    /// search copies a position for each move it makes, so copying the whole array (most of
    /// a Position's size) took a large part of the search's time.
    /// @{
    constexpr ThreefoldChecker(const ThreefoldChecker& other) noexcept;
    constexpr auto operator=(const ThreefoldChecker& other) noexcept -> ThreefoldChecker&;
    /// @}

    ~ThreefoldChecker() = default;

    /** Clears the history, inserting a single hash value. */
    constexpr void reset(HashValue initialPositionHash);

    /** Pushes a new hash value into the history. */
    constexpr void push(HashValue newHash);

    /** Returns true if the last call to ``push()`` created a threefold repetition in the history. */
    [[nodiscard]] constexpr auto is_threefold() const noexcept -> bool;

    /** Returns the number of times the current position has occurred since the last history reset. */
    [[nodiscard]] constexpr auto repetition_count() const noexcept -> size_t;

private:
    // stores a history of hash values
    // the oldest value is at front() and the most recent is at back()
    // The history is reset by every capture & pawn move, so it only needs to hold the positions
    // since the last one. That's at most 101, since the fifty-move rule draws the game when the
    // halfmove clock reaches 100, so the history never fills up in a real game.
    static constexpr auto CAPACITY = 101uz;

    [[nodiscard]] constexpr auto in_use() const noexcept -> std::span<const HashValue>
    {
        return std::span { history }.first(size);
    }

    // only the first `size` values are ever read, so the array isn't initialized
    std::array<HashValue, CAPACITY> history; // NOLINT(cppcoreguidelines-pro-type-member-init)

    size_t size { 0uz };
};

/*
                         ___                           ,--,
      ,---,            ,--.'|_                ,--,   ,--.'|
    ,---.'|            |  | :,'             ,--.'|   |  | :
    |   | :            :  : ' :             |  |,    :  : '    .--.--.
    |   | |   ,---.  .;__,'  /    ,--.--.   `--'_    |  ' |   /  /    '
  ,--.__| |  /     \ |  |   |    /       \  ,' ,'|   '  | |  |  :  /`./
 /   ,'   | /    /  |:__,'| :   .--.  .-. | '  | |   |  | :  |  :  ;_
.   '  /  |.    ' / |  '  : |__  \__\/: . . |  | :   '  : |__ \  \    `.
'   ; |:  |'   ;   /|  |  | '.'| ," .--.; | '  : |__ |  | '.'| `----.   \
|   | '/  ''   |  / |  ;  :    ;/  /  ,.  | |  | '.'|;  :    ;/  /`--'  /__  ___  ___
|   :    :||   :    |  |  ,   /;  :   .'   \;  :    ;|  ,   /'--'.     /  .\/  .\/  .\
 \   \  /   \   \  /    ---`-' |  ,     .-./|  ,   /  ---`-'   `--'---'\  ; \  ; \  ; |
  `----'     `----'             `--`---'     ---`-'                     `--" `--" `--"

 */

constexpr ThreefoldChecker::ThreefoldChecker(const ThreefoldChecker& other) noexcept
    : size { other.size }
{
    std::ranges::copy(other.in_use(), history.begin());
}

constexpr auto ThreefoldChecker::operator=(const ThreefoldChecker& other) noexcept -> ThreefoldChecker&
{
    if (this != &other) {
        size = other.size;
        std::ranges::copy(other.in_use(), history.begin());
    }

    return *this;
}

constexpr void ThreefoldChecker::reset(const HashValue initialPositionHash)
{
    history.front() = initialPositionHash;
    size            = 1uz;
}

constexpr void ThreefoldChecker::push(const HashValue newHash)
{
    // if the history is full, forget the oldest position. That can only happen if more than 100
    // moves are played without a capture or pawn move, which the fifty-move rule doesn't allow
    if (size == CAPACITY) {
        std::ranges::copy(in_use().subspan(1uz), history.begin());
        --size;
    }

    history[size++] = newHash;
}

constexpr auto ThreefoldChecker::is_threefold() const noexcept -> bool
{
    return std::cmp_greater_equal(
        repetition_count(), 3uz);
}

constexpr auto ThreefoldChecker::repetition_count() const noexcept -> size_t
{
    if (size == 0uz)
        return 0uz;

    return static_cast<size_t>(
        std::ranges::count(in_use(), history[size - 1uz]));
}

} // namespace chess::game

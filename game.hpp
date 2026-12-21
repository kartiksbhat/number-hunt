// game.hpp: what Number Hunt can do. game.cpp holds the code, main.cpp starts the program, and check.cpp
// tests it. The guide explains every TODO step by step.
#pragma once

#include <iosfwd>
#include <optional>
#include <string>

constexpr int kLowest = 1;        // the secret number is a whole number from kLowest to kHighest
constexpr int kHighest = 100;
constexpr int kMaxGuesses = 10;   // halving the range finds any number from 1 to 100 in 7 guesses

// What one guess says about the secret number.
enum class Hint { TooLow, TooHigh, Correct };

// How one round went.
struct Round {
    int guesses = 0;       // guesses made; typing mistakes do not count
    bool found = false;    // true when a guess was the secret number
    bool ended = false;    // true when the typing ran out before the round was over
};

// The welcome, exactly as Number Hunt prints it. (inline lets a header define it once for every file.)
inline const std::string WELCOME =
    "Number Hunt: I am thinking of a whole number from 1 to 100.\n"
    "You have 10 guesses. After each one I say if it was too low or too high.\n";

// Done: text without the spaces and tabs at either end.
std::string trim(const std::string& text);

// Done: text in small letters, so "YES" and "Yes" can be checked as "yes".
std::string lower(std::string text);

// Done: 100 points for a first-guess win, 10 fewer for each guess after that, 0 if not found.
int score(const Round& round);

// TODO 1: a random whole number from low to high, both included, made with std::rand().
int pick_number(int low, int high);

// TODO 2: whether guess is too low, too high or correct.
Hint judge(int guess, int target);

// TODO 3: show prompt and read lines until one is a whole number from low to high;
// std::nullopt when the typing ends.
std::optional<int> read_guess(std::istream& in, std::ostream& out, const std::string& prompt, int low,
                              int high);

// TODO 4: one round: read guesses until one is target or kMaxGuesses have been used.
Round play_round(std::istream& in, std::ostream& out, int target);

// TODO 5: the game: seed std::rand() with seed, play rounds while the player wants more, show the
// scores. Returns 0.
int run(std::istream& in, std::ostream& out, unsigned seed);

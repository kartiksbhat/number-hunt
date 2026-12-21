// game.cpp: Number Hunt's code. Work through the TODOs in order: build check after each one and run it.
#include "game.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

std::string trim(const std::string& text) {
    std::size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    std::size_t last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

int score(const Round& round) {
    if (!round.found) return 0;
    return 100 - 10 * (round.guesses - 1);
}

// TODO 1: a random whole number from low to high, both included.
int pick_number(int low, int high) {
    int span = high - low + 1;
    return low + (std::rand() % span);
}

// TODO 2: Hint::TooLow, Hint::TooHigh, or Hint::Correct.
Hint judge(int guess, int target) {
    if (guess < target) return Hint::TooLow;
    if (guess > target) return Hint::TooHigh;
    return Hint::Correct;
}

// TODO 3: show prompt, read a whole line and return it as an int when it is a whole number from low to high.
std::optional<int> read_guess(std::istream& in, std::ostream& out, const std::string& prompt, int low,
                              int high) {
    std::string line;
    while (true) {
        out << prompt;
        if (!std::getline(in, line)) {
            return std::nullopt;
        }

        std::string cleaned = trim(line);
        if (cleaned.empty()) {
            out << "Type a whole number from " << low << " to " << high << ", then press Enter.\n";
            continue;
        }

        std::size_t used = 0;
        int value = 0;
        try {
            value = std::stoi(cleaned, &used);
        } catch (const std::invalid_argument&) {
            out << cleaned << " is not a whole number.\n";
            continue;
        } catch (const std::out_of_range&) {
            out << cleaned << " is outside " << low << " to " << high << ".\n";
            continue;
        }

        if (used != cleaned.size()) {
            out << cleaned << " is not a whole number.\n";
            continue;
        }

        if (value < low || value > high) {
            out << value << " is outside " << low << " to " << high << ".\n";
            continue;
        }

        return value;
    }
}

// TODO 4: one round with the secret number target.
Round play_round(std::istream& in, std::ostream& out, int target) {
    Round round;
    int low = kLowest;
    int high = kHighest;

    while (round.guesses < kMaxGuesses) {
        std::string prompt = "Guess " + std::to_string(round.guesses + 1) + " of " +
                             std::to_string(kMaxGuesses) + ": ";
        std::optional<int> guess = read_guess(in, out, prompt, kLowest, kHighest);
        if (!guess) {
            round.ended = true;
            return round;
        }

        ++round.guesses;
        switch (judge(*guess, target)) {
            case Hint::Correct:
                if (round.guesses == 1) {
                    out << "Got it in 1 guess.\n";
                } else {
                    out << "Got it in " << round.guesses << " guesses.\n";
                }
                round.found = true;
                return round;
            case Hint::TooLow:
                if (*guess + 1 > low) {
                    low = std::min(high, *guess + 1);
                }
                out << "Too low: it is between " << low << " and " << high << ".\n";
                break;
            case Hint::TooHigh:
                if (*guess - 1 < high) {
                    high = std::max(low, *guess - 1);
                }
                out << "Too high: it is between " << low << " and " << high << ".\n";
                break;
        }
    }

    out << "Out of guesses. The number was " << target << ".\n";
    return round;
}

// TODO 5: the game.
int run(std::istream& in, std::ostream& out, unsigned seed) {
    std::srand(seed);
    out << WELCOME;

    int rounds = 0;
    int best = 0;
    int round_number = 0;
    bool again = true;

    while (again) {
        ++round_number;
        out << "\nRound " << round_number << "\n";
        int target = pick_number(kLowest, kHighest);
        Round round = play_round(in, out, target);

        if (round.ended) {
            break;
        }

        int round_score = score(round);
        ++rounds;
        if (round_score > best) {
            best = round_score;
        }
        out << "Score: " << round_score << " of 100.\n";

        while (true) {
            out << "\nPlay again? (y/n): ";
            std::string answer_line;
            if (!std::getline(in, answer_line)) {
                again = false;
                break;
            }
            std::string normalized = lower(trim(answer_line));
            if (normalized == "y" || normalized == "yes") {
                again = true;
                break;
            }
            if (normalized == "n" || normalized == "no") {
                again = false;
                break;
            }
            out << "Type y or n.\n";
        }
    }

    out << "\n";
    if (rounds > 0) {
        out << "Rounds played: " << rounds << ". Best score: " << best << " of 100.\n";
    }
    out << "Goodbye.\n";
    return 0;
}
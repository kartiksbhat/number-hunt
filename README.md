# Number Hunt

A number guessing game in C++ for the command line. It seeds the random numbers with the time, gives too-low and too-high hints with the range that is left, counts guesses, scores each round and plays again on request.

**Built for:** Workora C++ Programming, Task 2 (Number Guessing Game)

![The program running in a terminal](screenshot.png)

## What it does

- A secret number from 1 to 100, new every game: std::srand is seeded with the time
- A hint after every guess, with the range that is left: "Too low: it is between 51 and 100."
- Only whole numbers from 1 to 100 count: a typing mistake gets a message and costs no guess
- 10 guesses a round, a score out of 100, and the best score across rounds
- Plays again on y or yes, and ends on n, no or the end of the input

## Build and run it

You need a C++17 compiler: g++ 9 or newer, clang 10 or newer, or Visual Studio 2019 or newer.

1. Build it: `g++ -std=c++17 -Wall -o number-hunt main.cpp game.cpp`
2. Run it: `./number-hunt`. Type a guess and press Enter; the hint says if it was too low or too high, and which numbers are left.
3. After each round, y plays again and n shows the summary and ends the game.

## How I checked it

- `g++ -std=c++17 -Wall -o check check.cpp game.cpp`, then `./check`, runs the checks that came with the task (19 of 19 passed).
- I also played multiple rounds by hand—testing halving hints, typing mistakes (`fifty`, `4.5`, `150`, blank lines), replay prompts (`maybe`, `Y`, `n`), and `Ctrl+Z` EOF—to confirm scores and summaries matched.

![Check output](screenshot-checks.png)

## What this project taught me

Seeding `std::srand` once in `run()` while keeping `pick_number()` deterministic made it clear how repeatable testing and time-based seeds fit together. Using `std::getline` with `std::stoi` and range clamping kept invalid guesses from wasting attempts or widening the hint window. Next, I would add a difficulty selector and save the all-time best score to a file.

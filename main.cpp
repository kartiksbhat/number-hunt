// main.cpp: starts Number Hunt. The game itself is run() in game.cpp, which reads from the stream in and
// writes to the stream out: here the keyboard and the screen. The check program passes its own streams,
// so it can type into the game and read what it prints. You do not need to change this file.
#include <ctime>
#include <exception>
#include <iostream>

#include "game.hpp"

int main() {
    try {
        // The seed is the time now, in seconds, so every game has new numbers. run() hands it to
        // std::srand(): together that is the srand(time(0)) the task asks for.
        unsigned seed = static_cast<unsigned>(std::time(nullptr));
        return run(std::cin, std::cout, seed);
    } catch (const std::exception& e) {
        std::cerr << "Number Hunt stopped: " << e.what() << '\n';
        return 1;
    }
}

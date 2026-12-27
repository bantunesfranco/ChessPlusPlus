// The engine as a program that chess GUIs can run
#include <iostream>

#include "chess.hpp"

int main() {
    chess::run_uci(std::cin, std::cout);
}

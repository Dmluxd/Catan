#include <cstdlib>
#include <iostream>

int main(int argc, char* argv[]) {
    const auto port = argc > 1 ? std::strtoul(argv[1], nullptr, 10) : 45454UL;
    if (port == 0 || port > 65535) {
        std::cerr << "Invalid TCP port.\n";
        return 2;
    }
    std::cout << "Catan server bootstrap; configured port: " << port << '\n';
    std::cout << "Authoritative game loop and TCP transport are the next implementation stage.\n";
    return 0;
}

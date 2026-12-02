#include <exception>
#include <iostream>

#include "MarketManager.hpp"

#ifndef AGENTS_PY_DIR
#define AGENTS_PY_DIR "python"
#endif

int main() {
    try {
        MarketManager manager(std::cin, std::cout, AGENTS_PY_DIR);
        manager.run();
    } catch (const std::exception& error) {
        // Só chega aqui o que impede o programa de começar (ex.: import do Python).
        std::cerr << "Erro fatal: " << error.what() << '\n';
        return 1;
    }
    return 0;
}

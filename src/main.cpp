#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

#include "MarketManager.hpp"

#ifndef AGENTS_PY_DIR
#define AGENTS_PY_DIR "python"
#endif

int main() {
    // MARKETSIM_PYTHON_DIR permite apontar para outro módulo agents sem recompilar
    // (útil para demonstrar o tratamento de retornos inválidos do Python).
    const char* override = std::getenv("MARKETSIM_PYTHON_DIR");
    const std::string pythonDir = override != nullptr ? override : AGENTS_PY_DIR;
    try {
        MarketManager manager(std::cin, std::cout, pythonDir);
        manager.run();
    } catch (const std::exception& error) {
        // Só chega aqui o que impede o programa de começar (ex.: import do Python).
        std::cerr << "Erro fatal: " << error.what() << '\n';
        return 1;
    }
    return 0;
}

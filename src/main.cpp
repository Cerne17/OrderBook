/*
Ponto de entrada do simulador de mercado.

Cria o MarketManager com o diretório do módulo Python (AGENTS_PY_DIR, definido pelo
Makefile) e roda o menu. Um erro que impeça o programa de começar encerra com código 1.
*/

#include <exception>
#include <iostream>

#include "MarketManager.hpp"

#ifndef AGENTS_PY_DIR
#define AGENTS_PY_DIR "python"
#endif

int main()
{
    try
    {
        MarketManager manager(AGENTS_PY_DIR);
        manager.run();
    }
    catch (const std::exception &error)
    {
        // Só chega aqui o que impede o programa de começar (ex.: import do Python).
        std::cerr << "Erro fatal: " << error.what() << '\n';
        return 1;
    }
    return 0;
}

#pragma once

#include <stdexcept>

// Falha na ponte com o Python: import, chamada ou retorno fora do contrato.
class BridgeError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Fim da entrada do usuário (EOF) durante uma leitura.
class InputClosedError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

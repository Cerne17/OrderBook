/*
Leitura de dados do usuário pelo terminal.

Declara as funções que perguntam, validam e convertem a entrada, usadas pelo menu do
MarketManager.
*/

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "Types.hpp"

// Leitura robusta: cada função lê sempre a linha inteira e repete a pergunta até obter um
// valor válido. Fim da entrada lança InputClosedError (evita loop infinito).

std::int64_t readInt(const std::string &prompt, std::int64_t min, std::int64_t max);
// Linha vazia devolve std::nullopt.
std::optional<std::int64_t> readOptionalInt(const std::string &prompt, std::int64_t min,
                                            std::int64_t max);
// Aceita "30", "30,5" e "30.05" e devolve centavos.
Money readMoney(const std::string &prompt, Money min, Money max);
Side readSide(const std::string &prompt);
AgentStyle readStyle(const std::string &prompt);
std::string readNonEmpty(const std::string &prompt, std::size_t maxLength);
// Linha vazia devolve fallback.
std::string readWithDefault(const std::string &prompt, const std::string &fallback);

// Converte texto em inteiro inteiro-e-só (rejeita "12abc", "", "1e3").
std::optional<std::int64_t> parseInt(const std::string &text);
// Converte reais em texto ("30,05") em centavos.
std::optional<Money> parseMoney(const std::string &text);

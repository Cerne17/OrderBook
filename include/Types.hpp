/*
Tipos e utilitários básicos usados por todo o programa.

Define os apelidos numéricos (dinheiro sempre em centavos, inteiro), os limites de
entrada, os enums do domínio, as contas com checagem de overflow e as funções de texto.
*/

#pragma once

#include <cstdint>
#include <optional>
#include <string>

// Apelidos dos tipos numéricos do domínio.
using Money = std::int64_t;
using Quantity = std::int64_t;
using Id = std::int64_t;
using Bps = std::int64_t;
using Seed = std::int64_t;

// Limites de entrada. Atenção: kMaxMoney x kMaxQuantity (1e23) NÃO cabe em int64_t, então todo
// produto preço x quantidade deve passar por checkedMul.
inline constexpr Money kMaxMoney = 100'000'000'000'000; // R$ 1 trilhão
inline constexpr Quantity kMaxQuantity = 1'000'000'000;
inline constexpr Seed kMaxSeed = 2'147'483'647;

enum class Side
{
    Buy,
    Sell
}; // De que lado esta na operacao da bolsa
enum class AgentStyle
{
    Conservador,
    Moderado,
    Agressivo
}; // Perfil do investidor
enum class OrderStatus
{
    Open,
    PartiallyFilled,
    Filled,
    SelfTradeCancelled
}; // Status da ordem emitida na bolsa

// toString: valor do sistema -> texto de saída. parse: texto de entrada -> valor do sistema.

std::string toString(Side side);
// Aceita BUY/SELL, COMPRA/VENDA, C/V, sem diferenciar maiúsculas.
std::optional<Side> parseSide(const std::string &text);

// "conservador" / "moderado" / "agressivo".
std::string toString(AgentStyle style);
std::optional<AgentStyle> parseStyle(const std::string &text);

std::string toString(OrderStatus status);

// price * qty, lança std::invalid_argument se negativo e std::overflow_error se estourar int64_t.
Money checkedMul(Money price, Quantity qty);
// a + b, lança std::overflow_error se estourar int64_t.
Money checkedAdd(Money a, Money b);

// 123456 -> "R$ 1.234,56"; -5 -> "-R$ 0,05".
std::string formatMoney(Money minor);

// Cópias em maiúsculas/minúsculas e sem espaços nas pontas.
std::string toUpper(const std::string &text);
std::string toLower(const std::string &text);
std::string trim(const std::string &text);

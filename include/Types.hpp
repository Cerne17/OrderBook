#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace market {

// Definindo os apelidos para os tipos de variáveis 
using Money = std::int64_t;
using Quantity = std::int64_t;
using Id = std::int64_t;
using Bps = std::int64_t;
using Seed = std::int64_t;

// Definindo as constantes que serão utilizadas

inline constexpr Bps kBpsDenominator = 10000;
// Limites de entrada: mantêm preço x quantidade longe do estouro de int64_t.
inline constexpr Money kMaxMoney = 100'000'000'000'000;  // R$ 1 trilhão
inline constexpr Quantity kMaxQuantity = 1'000'000'000;
inline constexpr Seed kMaxSeed = 2'147'483'647;


enum class Side { Buy, Sell }; // De que lado esta na operacao da bolsa
enum class ParticipantType { Manual, Agent }; 
enum class AgentStyle { Conservador, Moderado, Agressivo }; // Perfil do investidor
enum class OrderStatus { Open, PartiallyFilled, Filled, SelfTradeCancelled, Rejected }; // Status da ordem emitida na bolsa

// To string -> tarnsforma variavel do sistema em output 
// parse -> transforma input em variavel do sistema

std::string toString(Side side);
// Aceita BUY/SELL, COMPRA/VENDA, C/V, sem diferenciar maiúsculas.
std::optional<Side> parseSide(const std::string& text);

// "conservador" / "moderado" / "agressivo".
std::string toString(AgentStyle style);
std::optional<AgentStyle> parseStyle(const std::string& text);

std::string toString(ParticipantType type);
std::string toString(OrderStatus status);

// price * qty, lançando ValidationError se negativo ou se estourar limite de int64_t.
Money checkedMul(Money price, Quantity qty);
// a + b, lançando ValidationError se estourar limite de int64_t.
Money checkedAdd(Money a, Money b);

// 123456 -> "R$ 1.234,56"; -5 -> "-R$ 0,05".
std::string formatMoney(Money minor);

// Cópias em maiúsculas/minúsculas e sem espaços nas pontas.
std::string toUpper(const std::string& text);
std::string toLower(const std::string& text);
std::string trim(const std::string& text);

}